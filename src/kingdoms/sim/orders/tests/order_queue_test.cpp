// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The order object and the queue on a unit, checked against reference
// cases.

#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include "oa/base/bytes.hpp"
#include "oa/data/save_bank/bank.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {

namespace orders = oa::kingdoms::sim::orders;
using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::features::FeatureAnimation;
using oa::kingdoms::sim::map::MapPlot;
using orders::GoalStore;
using orders::KingdomsOrder;
using orders::OrderQueueEnv;
using orders::OrderStore;
using orders::SavedOrder;
using orders::ScriptKind;
using oa::kingdoms::oa_ref32;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/order_queue_test.txt"};

enum FeatureLowByteMarkBuffer : int8_t { feature_low_byte_mark_plots, feature_low_byte_mark_feature_defs, feature_low_byte_mark_anims, feature_low_byte_mark_game };

struct FeatureLowByteMarkCase {
    const char* name{};
    oa::test::Ref plot{};
    uint16_t plots_p0_feature{};
    uint16_t plots_p0_back{};
    uint16_t plots_p0_marks{};
    uint16_t plots_p1_feature{};
    uint16_t plots_p1_back{};
    uint16_t plots_p1_marks{};
    uint16_t plots_p2_feature{};
    uint16_t plots_p2_back{};
    uint16_t plots_p2_marks{};
    uint16_t plots_p3_feature{};
    uint16_t plots_p3_back{};
    uint16_t plots_p3_marks{};
    uint16_t plots_p4_feature{};
    uint16_t plots_p4_back{};
    uint16_t plots_p4_marks{};
    uint16_t plots_p5_feature{};
    uint16_t plots_p5_back{};
    uint16_t plots_p5_marks{};
    uint16_t plots_p6_feature{};
    uint16_t plots_p6_back{};
    uint16_t plots_p6_marks{};
    uint16_t plots_p7_feature{};
    uint16_t plots_p7_back{};
    uint16_t plots_p7_marks{};
    uint16_t plots_p8_feature{};
    uint16_t plots_p8_back{};
    uint16_t plots_p8_marks{};
    uint16_t plots_p9_feature{};
    uint16_t plots_p9_back{};
    uint16_t plots_p9_marks{};
    uint16_t plots_p10_feature{};
    uint16_t plots_p10_back{};
    uint16_t plots_p10_marks{};
    uint16_t plots_p11_feature{};
    uint16_t plots_p11_back{};
    uint16_t plots_p11_marks{};
    uint16_t plots_p12_feature{};
    uint16_t plots_p12_back{};
    uint16_t plots_p12_marks{};
    uint32_t feature_defs_flags{};
    uint8_t anims_allow{};
    uint32_t game_tiles_x{};
    int32_t game_feature_count{};
    oa::test::Ref game_feature_defs{};
    oa::test::Ref game_anims{};
    oa::test::Ref game_pointer{};
    uint8_t result{};
};

inline const auto& feature_low_byte_mark_cases = reference_file.cases<FeatureLowByteMarkCase, 43>("feature_low_byte_mark");

// clang-format on

// clang-format off
enum FeatureWideMarkBuffer : int8_t { feature_wide_mark_plots, feature_wide_mark_feature_defs, feature_wide_mark_anims, feature_wide_mark_game };

struct FeatureWideMarkCase {
    const char* name{};
    oa::test::Ref plot{};
    uint16_t plots_p0_feature{};
    uint16_t plots_p0_back{};
    uint16_t plots_p0_marks{};
    uint16_t plots_p1_feature{};
    uint16_t plots_p1_back{};
    uint16_t plots_p1_marks{};
    uint16_t plots_p2_feature{};
    uint16_t plots_p2_back{};
    uint16_t plots_p2_marks{};
    uint16_t plots_p3_feature{};
    uint16_t plots_p3_back{};
    uint16_t plots_p3_marks{};
    uint16_t plots_p4_feature{};
    uint16_t plots_p4_back{};
    uint16_t plots_p4_marks{};
    uint16_t plots_p5_feature{};
    uint16_t plots_p5_back{};
    uint16_t plots_p5_marks{};
    uint16_t plots_p6_feature{};
    uint16_t plots_p6_back{};
    uint16_t plots_p6_marks{};
    uint16_t plots_p7_feature{};
    uint16_t plots_p7_back{};
    uint16_t plots_p7_marks{};
    uint16_t plots_p8_feature{};
    uint16_t plots_p8_back{};
    uint16_t plots_p8_marks{};
    uint16_t plots_p9_feature{};
    uint16_t plots_p9_back{};
    uint16_t plots_p9_marks{};
    uint16_t plots_p10_feature{};
    uint16_t plots_p10_back{};
    uint16_t plots_p10_marks{};
    uint16_t plots_p11_feature{};
    uint16_t plots_p11_back{};
    uint16_t plots_p11_marks{};
    uint16_t plots_p12_feature{};
    uint16_t plots_p12_back{};
    uint16_t plots_p12_marks{};
    uint32_t feature_defs_flags{};
    uint8_t anims_allow{};
    uint32_t game_tiles_x{};
    int32_t game_feature_count{};
    oa::test::Ref game_feature_defs{};
    oa::test::Ref game_anims{};
    oa::test::Ref game_pointer{};
    uint8_t result{};
};

inline const auto& feature_wide_mark_cases = reference_file.cases<FeatureWideMarkCase, 41>("feature_wide_mark");

// clang-format on

// clang-format off
enum FeatureFlightMarkBuffer : int8_t { feature_flight_mark_plots, feature_flight_mark_feature_defs, feature_flight_mark_anims, feature_flight_mark_game };

struct FeatureFlightMarkCase {
    const char* name{};
    oa::test::Ref plot{};
    uint16_t plots_p0_feature{};
    uint16_t plots_p0_back{};
    uint16_t plots_p0_marks{};
    uint16_t plots_p1_feature{};
    uint16_t plots_p1_back{};
    uint16_t plots_p1_marks{};
    uint16_t plots_p2_feature{};
    uint16_t plots_p2_back{};
    uint16_t plots_p2_marks{};
    uint16_t plots_p3_feature{};
    uint16_t plots_p3_back{};
    uint16_t plots_p3_marks{};
    uint16_t plots_p4_feature{};
    uint16_t plots_p4_back{};
    uint16_t plots_p4_marks{};
    uint16_t plots_p5_feature{};
    uint16_t plots_p5_back{};
    uint16_t plots_p5_marks{};
    uint16_t plots_p6_feature{};
    uint16_t plots_p6_back{};
    uint16_t plots_p6_marks{};
    uint16_t plots_p7_feature{};
    uint16_t plots_p7_back{};
    uint16_t plots_p7_marks{};
    uint16_t plots_p8_feature{};
    uint16_t plots_p8_back{};
    uint16_t plots_p8_marks{};
    uint16_t plots_p9_feature{};
    uint16_t plots_p9_back{};
    uint16_t plots_p9_marks{};
    uint16_t plots_p10_feature{};
    uint16_t plots_p10_back{};
    uint16_t plots_p10_marks{};
    uint16_t plots_p11_feature{};
    uint16_t plots_p11_back{};
    uint16_t plots_p11_marks{};
    uint16_t plots_p12_feature{};
    uint16_t plots_p12_back{};
    uint16_t plots_p12_marks{};
    uint32_t feature_defs_flags{};
    uint8_t anims_allow{};
    uint32_t game_tiles_x{};
    int32_t game_feature_count{};
    oa::test::Ref game_feature_defs{};
    oa::test::Ref game_anims{};
    oa::test::Ref game_pointer{};
    uint8_t result{};
};

inline const auto& feature_flight_mark_cases = reference_file.cases<FeatureFlightMarkCase, 47>("feature_flight_mark");

// clang-format on

// clang-format off
enum OrderSetKindBuffer : int8_t { order_set_kind_units, order_set_kind_orders, order_set_kind_game, order_set_kind_players, order_set_kind_defs, order_set_kind_kinds, order_set_kind_motion, order_set_kind_points, order_set_kind_goal_object, order_set_kind_goals, order_set_kind_scripts, order_set_kind_names, order_set_kind_choices };

struct OrderSetKindCase {
    const char* name{};
    oa::test::Ref order{};
    uint32_t kind{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_set_kind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& order_set_kind_cases = reference_file.cases<OrderSetKindCase, 2>("order_set_kind");
inline const auto& order_set_kind_changes = reference_file.changes<8>("order_set_kind");

// clang-format on

// clang-format off
enum OrderUnlinkAndDestroyBuffer : int8_t { order_unlink_and_destroy_units, order_unlink_and_destroy_orders, order_unlink_and_destroy_game, order_unlink_and_destroy_players, order_unlink_and_destroy_defs, order_unlink_and_destroy_kinds, order_unlink_and_destroy_motion, order_unlink_and_destroy_points, order_unlink_and_destroy_goal_object, order_unlink_and_destroy_goals, order_unlink_and_destroy_scripts, order_unlink_and_destroy_names, order_unlink_and_destroy_choices };

struct OrderUnlinkAndDestroyCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref order{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_unlink_and_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_unlink_and_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderUnlinkAndDestroyCalled : uint8_t { order_unlink_and_destroy_calls_alloc, order_unlink_and_destroy_calls_free, order_unlink_and_destroy_calls_signal, order_unlink_and_destroy_calls_drop, order_unlink_and_destroy_calls_choose, order_unlink_and_destroy_calls_weapon, order_unlink_and_destroy_calls_nearby, order_unlink_and_destroy_calls_circle, order_unlink_and_destroy_calls_ring, order_unlink_and_destroy_calls_rect, order_unlink_and_destroy_calls_replace, order_unlink_and_destroy_calls_piece, order_unlink_and_destroy_calls_handler, order_unlink_and_destroy_calls_release, order_unlink_and_destroy_calls_find, order_unlink_and_destroy_calls_start, order_unlink_and_destroy_calls_send, order_unlink_and_destroy_calls_activity_start, order_unlink_and_destroy_calls_activity_walk, order_unlink_and_destroy_calls_activity_send, order_unlink_and_destroy_calls_kind_name };

inline const auto& order_unlink_and_destroy_cases = reference_file.cases<OrderUnlinkAndDestroyCase, 4>("order_unlink_and_destroy");
inline const auto& order_unlink_and_destroy_changes = reference_file.changes<31>("order_unlink_and_destroy");
inline const auto& order_unlink_and_destroy_calls = reference_file.calls<OrderUnlinkAndDestroyCalled, 2, 5>("order_unlink_and_destroy");

// clang-format on

// clang-format off
enum OrderInsertInQueueBuffer : int8_t { order_insert_in_queue_units, order_insert_in_queue_orders, order_insert_in_queue_game, order_insert_in_queue_players, order_insert_in_queue_defs, order_insert_in_queue_kinds, order_insert_in_queue_motion, order_insert_in_queue_points, order_insert_in_queue_goal_object, order_insert_in_queue_goals, order_insert_in_queue_scripts, order_insert_in_queue_names, order_insert_in_queue_choices };

struct OrderInsertInQueueCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref order{};
    oa::test::Ref before{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_insert_in_queue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_insert_in_queue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderInsertInQueueCalled : uint8_t { order_insert_in_queue_calls_alloc, order_insert_in_queue_calls_free, order_insert_in_queue_calls_signal, order_insert_in_queue_calls_drop, order_insert_in_queue_calls_choose, order_insert_in_queue_calls_weapon, order_insert_in_queue_calls_nearby, order_insert_in_queue_calls_circle, order_insert_in_queue_calls_ring, order_insert_in_queue_calls_rect, order_insert_in_queue_calls_replace, order_insert_in_queue_calls_piece, order_insert_in_queue_calls_handler, order_insert_in_queue_calls_release, order_insert_in_queue_calls_find, order_insert_in_queue_calls_start, order_insert_in_queue_calls_send, order_insert_in_queue_calls_activity_start, order_insert_in_queue_calls_activity_walk, order_insert_in_queue_calls_activity_send, order_insert_in_queue_calls_kind_name };

inline const auto& order_insert_in_queue_cases = reference_file.cases<OrderInsertInQueueCase, 6>("order_insert_in_queue");
inline const auto& order_insert_in_queue_changes = reference_file.changes<27>("order_insert_in_queue");
inline const auto& order_insert_in_queue_calls = reference_file.calls<OrderInsertInQueueCalled, 1, 1>("order_insert_in_queue");

// clang-format on

// clang-format off
enum OrderQueueAtHeadBuffer : int8_t { order_queue_at_head_units, order_queue_at_head_orders, order_queue_at_head_game, order_queue_at_head_players, order_queue_at_head_defs, order_queue_at_head_kinds, order_queue_at_head_motion, order_queue_at_head_points, order_queue_at_head_goal_object, order_queue_at_head_goals, order_queue_at_head_scripts, order_queue_at_head_names, order_queue_at_head_choices };

struct OrderQueueAtHeadCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref order{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_queue_at_head_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_queue_at_head_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderQueueAtHeadCalled : uint8_t { order_queue_at_head_calls_alloc, order_queue_at_head_calls_free, order_queue_at_head_calls_signal, order_queue_at_head_calls_drop, order_queue_at_head_calls_choose, order_queue_at_head_calls_weapon, order_queue_at_head_calls_nearby, order_queue_at_head_calls_circle, order_queue_at_head_calls_ring, order_queue_at_head_calls_rect, order_queue_at_head_calls_replace, order_queue_at_head_calls_piece, order_queue_at_head_calls_handler, order_queue_at_head_calls_release, order_queue_at_head_calls_find, order_queue_at_head_calls_start, order_queue_at_head_calls_send, order_queue_at_head_calls_activity_start, order_queue_at_head_calls_activity_walk, order_queue_at_head_calls_activity_send, order_queue_at_head_calls_kind_name };

inline const auto& order_queue_at_head_cases = reference_file.cases<OrderQueueAtHeadCase, 5>("order_queue_at_head");
inline const auto& order_queue_at_head_changes = reference_file.changes<34>("order_queue_at_head");
inline const auto& order_queue_at_head_calls = reference_file.calls<OrderQueueAtHeadCalled, 1, 2>("order_queue_at_head");

// clang-format on

// clang-format off
enum OrderQueueFrontOrDropBuffer : int8_t { order_queue_front_or_drop_units, order_queue_front_or_drop_orders, order_queue_front_or_drop_game, order_queue_front_or_drop_players, order_queue_front_or_drop_defs, order_queue_front_or_drop_kinds, order_queue_front_or_drop_motion, order_queue_front_or_drop_points, order_queue_front_or_drop_goal_object, order_queue_front_or_drop_goals, order_queue_front_or_drop_scripts, order_queue_front_or_drop_names, order_queue_front_or_drop_choices };

struct OrderQueueFrontOrDropCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref order{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_queue_front_or_drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_queue_front_or_drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderQueueFrontOrDropCalled : uint8_t { order_queue_front_or_drop_calls_alloc, order_queue_front_or_drop_calls_free, order_queue_front_or_drop_calls_signal, order_queue_front_or_drop_calls_drop, order_queue_front_or_drop_calls_choose, order_queue_front_or_drop_calls_weapon, order_queue_front_or_drop_calls_nearby, order_queue_front_or_drop_calls_circle, order_queue_front_or_drop_calls_ring, order_queue_front_or_drop_calls_rect, order_queue_front_or_drop_calls_replace, order_queue_front_or_drop_calls_piece, order_queue_front_or_drop_calls_handler, order_queue_front_or_drop_calls_release, order_queue_front_or_drop_calls_find, order_queue_front_or_drop_calls_start, order_queue_front_or_drop_calls_send, order_queue_front_or_drop_calls_activity_start, order_queue_front_or_drop_calls_activity_walk, order_queue_front_or_drop_calls_activity_send, order_queue_front_or_drop_calls_kind_name };

inline const auto& order_queue_front_or_drop_cases = reference_file.cases<OrderQueueFrontOrDropCase, 4>("order_queue_front_or_drop");
inline const auto& order_queue_front_or_drop_changes = reference_file.changes<17>("order_queue_front_or_drop");
inline const auto& order_queue_front_or_drop_calls = reference_file.calls<OrderQueueFrontOrDropCalled, 1, 2>("order_queue_front_or_drop");

// clang-format on

// clang-format off
enum OrderQueueInterruptBuffer : int8_t { order_queue_interrupt_units, order_queue_interrupt_orders, order_queue_interrupt_game, order_queue_interrupt_players, order_queue_interrupt_defs, order_queue_interrupt_kinds, order_queue_interrupt_motion, order_queue_interrupt_points, order_queue_interrupt_goal_object, order_queue_interrupt_goals, order_queue_interrupt_scripts, order_queue_interrupt_names, order_queue_interrupt_choices };

struct OrderQueueInterruptCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref order{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_queue_interrupt_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_queue_interrupt_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderQueueInterruptCalled : uint8_t { order_queue_interrupt_calls_alloc, order_queue_interrupt_calls_free, order_queue_interrupt_calls_signal, order_queue_interrupt_calls_drop, order_queue_interrupt_calls_choose, order_queue_interrupt_calls_weapon, order_queue_interrupt_calls_nearby, order_queue_interrupt_calls_circle, order_queue_interrupt_calls_ring, order_queue_interrupt_calls_rect, order_queue_interrupt_calls_replace, order_queue_interrupt_calls_piece, order_queue_interrupt_calls_handler, order_queue_interrupt_calls_release, order_queue_interrupt_calls_find, order_queue_interrupt_calls_start, order_queue_interrupt_calls_send, order_queue_interrupt_calls_activity_start, order_queue_interrupt_calls_activity_walk, order_queue_interrupt_calls_activity_send, order_queue_interrupt_calls_kind_name };

inline const auto& order_queue_interrupt_cases = reference_file.cases<OrderQueueInterruptCase, 3>("order_queue_interrupt");
inline const auto& order_queue_interrupt_changes = reference_file.changes<19>("order_queue_interrupt");
inline const auto& order_queue_interrupt_calls = reference_file.calls<OrderQueueInterruptCalled, 1, 1>("order_queue_interrupt");

// clang-format on

// clang-format off
enum OrderConstructBuffer : int8_t { order_construct_units, order_construct_orders, order_construct_game, order_construct_players, order_construct_defs, order_construct_kinds, order_construct_motion, order_construct_points, order_construct_goal_object, order_construct_goals, order_construct_scripts, order_construct_names, order_construct_choices };

struct OrderConstructCase {
    const char* name{};
    oa::test::Ref order{};
    uint32_t kind{};
    oa::test::Ref link{};
    oa::test::Ref position{};
    uint32_t count{};
    uint32_t extra{};
    uint32_t limit{};
    int32_t span0{};
    int32_t span1{};
    int32_t span2{};
    int32_t span3{};
    int32_t span4{};
    int32_t span5{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& order_construct_cases = reference_file.cases<OrderConstructCase, 3>("order_construct");
inline const auto& order_construct_changes = reference_file.changes<279>("order_construct");

// clang-format on

// clang-format off
enum OrderEnsureParkedBuffer : int8_t { order_ensure_parked_units, order_ensure_parked_orders, order_ensure_parked_game, order_ensure_parked_players, order_ensure_parked_defs, order_ensure_parked_kinds, order_ensure_parked_motion, order_ensure_parked_points, order_ensure_parked_goal_object, order_ensure_parked_goals, order_ensure_parked_scripts, order_ensure_parked_names, order_ensure_parked_choices };

struct OrderEnsureParkedCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref order{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_ensure_parked_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_ensure_parked_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderEnsureParkedCalled : uint8_t { order_ensure_parked_calls_alloc, order_ensure_parked_calls_free, order_ensure_parked_calls_signal, order_ensure_parked_calls_drop, order_ensure_parked_calls_choose, order_ensure_parked_calls_weapon, order_ensure_parked_calls_nearby, order_ensure_parked_calls_circle, order_ensure_parked_calls_ring, order_ensure_parked_calls_rect, order_ensure_parked_calls_replace, order_ensure_parked_calls_piece, order_ensure_parked_calls_handler, order_ensure_parked_calls_release, order_ensure_parked_calls_find, order_ensure_parked_calls_start, order_ensure_parked_calls_send, order_ensure_parked_calls_activity_start, order_ensure_parked_calls_activity_walk, order_ensure_parked_calls_activity_send, order_ensure_parked_calls_kind_name };

inline const auto& order_ensure_parked_cases = reference_file.cases<OrderEnsureParkedCase, 6>("order_ensure_parked");
inline const auto& order_ensure_parked_changes = reference_file.changes<383>("order_ensure_parked");
inline const auto& order_ensure_parked_calls = reference_file.calls<OrderEnsureParkedCalled, 1, 5>("order_ensure_parked");

// clang-format on

// clang-format off
enum OrderIssueBuiltBuffer : int8_t { order_issue_built_units, order_issue_built_orders, order_issue_built_game, order_issue_built_players, order_issue_built_defs, order_issue_built_kinds, order_issue_built_motion, order_issue_built_points, order_issue_built_goal_object, order_issue_built_goals, order_issue_built_scripts, order_issue_built_names, order_issue_built_choices };

struct OrderIssueBuiltCase {
    const char* name{};
    uint32_t kind{};
    uint32_t drop_gate{};
    oa::test::Ref unit{};
    oa::test::Ref link{};
    oa::test::Ref position{};
    uint32_t count{};
    uint32_t extra{};
    uint32_t queue_mode{};
    uint32_t rectangle{};
    oa::test::Ref span_from{};
    oa::test::Ref span_to{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_issue_built_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_issue_built_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderIssueBuiltCalled : uint8_t { order_issue_built_calls_alloc, order_issue_built_calls_free, order_issue_built_calls_signal, order_issue_built_calls_drop, order_issue_built_calls_choose, order_issue_built_calls_weapon, order_issue_built_calls_nearby, order_issue_built_calls_circle, order_issue_built_calls_ring, order_issue_built_calls_rect, order_issue_built_calls_replace, order_issue_built_calls_piece, order_issue_built_calls_handler, order_issue_built_calls_release, order_issue_built_calls_find, order_issue_built_calls_start, order_issue_built_calls_send, order_issue_built_calls_activity_start, order_issue_built_calls_activity_walk, order_issue_built_calls_activity_send, order_issue_built_calls_kind_name };

inline const auto& order_issue_built_cases = reference_file.cases<OrderIssueBuiltCase, 5>("order_issue_built");
inline const auto& order_issue_built_changes = reference_file.changes<389>("order_issue_built");
inline const auto& order_issue_built_calls = reference_file.calls<OrderIssueBuiltCalled, 4, 8>("order_issue_built");

// clang-format on

// clang-format off
enum SimIssuePickupBuffer : int8_t { sim_issue_pickup_units, sim_issue_pickup_orders, sim_issue_pickup_game, sim_issue_pickup_players, sim_issue_pickup_defs, sim_issue_pickup_kinds, sim_issue_pickup_motion, sim_issue_pickup_points, sim_issue_pickup_goal_object, sim_issue_pickup_goals, sim_issue_pickup_scripts, sim_issue_pickup_names, sim_issue_pickup_choices };

struct SimIssuePickupCase {
    const char* name{};
    uint32_t kind{};
    uint32_t search{};
    uint32_t queue_mode{};
    oa::test::Ref unit{};
    oa::test::Ref target{};
    oa::test::Ref position{};
    uint32_t type_index{};
    uint32_t extra{};
    uint32_t keep{};
    uint32_t footprint{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    uint8_t result{};
    /// Index into sim_issue_pickup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_issue_pickup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SimIssuePickupCalled : uint8_t { sim_issue_pickup_calls_alloc, sim_issue_pickup_calls_free, sim_issue_pickup_calls_signal, sim_issue_pickup_calls_drop, sim_issue_pickup_calls_choose, sim_issue_pickup_calls_weapon, sim_issue_pickup_calls_nearby, sim_issue_pickup_calls_circle, sim_issue_pickup_calls_ring, sim_issue_pickup_calls_rect, sim_issue_pickup_calls_replace, sim_issue_pickup_calls_piece, sim_issue_pickup_calls_handler, sim_issue_pickup_calls_release, sim_issue_pickup_calls_find, sim_issue_pickup_calls_start, sim_issue_pickup_calls_send, sim_issue_pickup_calls_activity_start, sim_issue_pickup_calls_activity_walk, sim_issue_pickup_calls_activity_send, sim_issue_pickup_calls_kind_name };

inline const auto& sim_issue_pickup_cases = reference_file.cases<SimIssuePickupCase, 22>("sim_issue_pickup");
inline const auto& sim_issue_pickup_changes = reference_file.changes<1995>("sim_issue_pickup");
inline const auto& sim_issue_pickup_calls = reference_file.calls<SimIssuePickupCalled, 4, 77>("sim_issue_pickup");

// clang-format on

// clang-format off
enum SimQueueChosenOrderBuffer : int8_t { sim_queue_chosen_order_units, sim_queue_chosen_order_orders, sim_queue_chosen_order_game, sim_queue_chosen_order_players, sim_queue_chosen_order_defs, sim_queue_chosen_order_kinds, sim_queue_chosen_order_motion, sim_queue_chosen_order_points, sim_queue_chosen_order_goal_object, sim_queue_chosen_order_goals, sim_queue_chosen_order_scripts, sim_queue_chosen_order_names, sim_queue_chosen_order_choices };

struct SimQueueChosenOrderCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref other{};
    uint32_t engage{};
    oa::test::Ref position{};
    uint32_t counted{};
    uint32_t force{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    uint32_t result{};
    /// Index into sim_queue_chosen_order_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_queue_chosen_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SimQueueChosenOrderCalled : uint8_t { sim_queue_chosen_order_calls_alloc, sim_queue_chosen_order_calls_free, sim_queue_chosen_order_calls_signal, sim_queue_chosen_order_calls_drop, sim_queue_chosen_order_calls_choose, sim_queue_chosen_order_calls_weapon, sim_queue_chosen_order_calls_nearby, sim_queue_chosen_order_calls_circle, sim_queue_chosen_order_calls_ring, sim_queue_chosen_order_calls_rect, sim_queue_chosen_order_calls_replace, sim_queue_chosen_order_calls_piece, sim_queue_chosen_order_calls_handler, sim_queue_chosen_order_calls_release, sim_queue_chosen_order_calls_find, sim_queue_chosen_order_calls_start, sim_queue_chosen_order_calls_send, sim_queue_chosen_order_calls_activity_start, sim_queue_chosen_order_calls_activity_walk, sim_queue_chosen_order_calls_activity_send, sim_queue_chosen_order_calls_kind_name };

inline const auto& sim_queue_chosen_order_cases = reference_file.cases<SimQueueChosenOrderCase, 12>("sim_queue_chosen_order");
inline const auto& sim_queue_chosen_order_changes = reference_file.changes<1065>("sim_queue_chosen_order");
inline const auto& sim_queue_chosen_order_calls = reference_file.calls<SimQueueChosenOrderCalled, 6, 35>("sim_queue_chosen_order");

// clang-format on

// clang-format off
enum OrderPickNearbyBuilderBuffer : int8_t { order_pick_nearby_builder_units, order_pick_nearby_builder_orders, order_pick_nearby_builder_game, order_pick_nearby_builder_players, order_pick_nearby_builder_defs, order_pick_nearby_builder_kinds, order_pick_nearby_builder_motion, order_pick_nearby_builder_points, order_pick_nearby_builder_goal_object, order_pick_nearby_builder_goals, order_pick_nearby_builder_scripts, order_pick_nearby_builder_names, order_pick_nearby_builder_choices };

struct OrderPickNearbyBuilderCase {
    const char* name{};
    oa::test::Ref unit{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    uint32_t result{};
    /// Index into order_pick_nearby_builder_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderPickNearbyBuilderCalled : uint8_t { order_pick_nearby_builder_calls_alloc, order_pick_nearby_builder_calls_free, order_pick_nearby_builder_calls_signal, order_pick_nearby_builder_calls_drop, order_pick_nearby_builder_calls_choose, order_pick_nearby_builder_calls_weapon, order_pick_nearby_builder_calls_nearby, order_pick_nearby_builder_calls_circle, order_pick_nearby_builder_calls_ring, order_pick_nearby_builder_calls_rect, order_pick_nearby_builder_calls_replace, order_pick_nearby_builder_calls_piece, order_pick_nearby_builder_calls_handler, order_pick_nearby_builder_calls_release, order_pick_nearby_builder_calls_find, order_pick_nearby_builder_calls_start, order_pick_nearby_builder_calls_send, order_pick_nearby_builder_calls_activity_start, order_pick_nearby_builder_calls_activity_walk, order_pick_nearby_builder_calls_activity_send, order_pick_nearby_builder_calls_kind_name };

inline const auto& order_pick_nearby_builder_cases = reference_file.cases<OrderPickNearbyBuilderCase, 2>("order_pick_nearby_builder");
inline const auto& order_pick_nearby_builder_calls = reference_file.calls<OrderPickNearbyBuilderCalled, 3, 2>("order_pick_nearby_builder");

// clang-format on

// clang-format off
enum OrderAttachCircleBuffer : int8_t { order_attach_circle_units, order_attach_circle_orders, order_attach_circle_game, order_attach_circle_players, order_attach_circle_defs, order_attach_circle_kinds, order_attach_circle_motion, order_attach_circle_points, order_attach_circle_goal_object, order_attach_circle_goals, order_attach_circle_scripts, order_attach_circle_names, order_attach_circle_choices };

struct OrderAttachCircleCase {
    const char* name{};
    oa::test::Ref order{};
    oa::test::Ref position{};
    uint32_t extra{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_attach_circle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderAttachCircleCalled : uint8_t { order_attach_circle_calls_alloc, order_attach_circle_calls_free, order_attach_circle_calls_signal, order_attach_circle_calls_drop, order_attach_circle_calls_choose, order_attach_circle_calls_weapon, order_attach_circle_calls_nearby, order_attach_circle_calls_circle, order_attach_circle_calls_ring, order_attach_circle_calls_rect, order_attach_circle_calls_replace, order_attach_circle_calls_piece, order_attach_circle_calls_handler, order_attach_circle_calls_release, order_attach_circle_calls_find, order_attach_circle_calls_start, order_attach_circle_calls_send, order_attach_circle_calls_activity_start, order_attach_circle_calls_activity_walk, order_attach_circle_calls_activity_send, order_attach_circle_calls_kind_name };

inline const auto& order_attach_circle_cases = reference_file.cases<OrderAttachCircleCase, 2>("order_attach_circle");
inline const auto& order_attach_circle_calls = reference_file.calls<OrderAttachCircleCalled, 5, 4>("order_attach_circle");

// clang-format on

// clang-format off
enum OrderAttachRingBuffer : int8_t { order_attach_ring_units, order_attach_ring_orders, order_attach_ring_game, order_attach_ring_players, order_attach_ring_defs, order_attach_ring_kinds, order_attach_ring_motion, order_attach_ring_points, order_attach_ring_goal_object, order_attach_ring_goals, order_attach_ring_scripts, order_attach_ring_names, order_attach_ring_choices };

struct OrderAttachRingCase {
    const char* name{};
    oa::test::Ref order{};
    oa::test::Ref position{};
    uint32_t radius{};
    uint32_t extra{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_attach_ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderAttachRingCalled : uint8_t { order_attach_ring_calls_alloc, order_attach_ring_calls_free, order_attach_ring_calls_signal, order_attach_ring_calls_drop, order_attach_ring_calls_choose, order_attach_ring_calls_weapon, order_attach_ring_calls_nearby, order_attach_ring_calls_circle, order_attach_ring_calls_ring, order_attach_ring_calls_rect, order_attach_ring_calls_replace, order_attach_ring_calls_piece, order_attach_ring_calls_handler, order_attach_ring_calls_release, order_attach_ring_calls_find, order_attach_ring_calls_start, order_attach_ring_calls_send, order_attach_ring_calls_activity_start, order_attach_ring_calls_activity_walk, order_attach_ring_calls_activity_send, order_attach_ring_calls_kind_name };

inline const auto& order_attach_ring_cases = reference_file.cases<OrderAttachRingCase, 2>("order_attach_ring");
inline const auto& order_attach_ring_calls = reference_file.calls<OrderAttachRingCalled, 6, 4>("order_attach_ring");

// clang-format on

// clang-format off
enum OrderAttachRectBuffer : int8_t { order_attach_rect_units, order_attach_rect_orders, order_attach_rect_game, order_attach_rect_players, order_attach_rect_defs, order_attach_rect_kinds, order_attach_rect_motion, order_attach_rect_points, order_attach_rect_goal_object, order_attach_rect_goals, order_attach_rect_scripts, order_attach_rect_names, order_attach_rect_choices };

struct OrderAttachRectCase {
    const char* name{};
    oa::test::Ref order{};
    uint32_t first{};
    uint32_t second{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_attach_rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderAttachRectCalled : uint8_t { order_attach_rect_calls_alloc, order_attach_rect_calls_free, order_attach_rect_calls_signal, order_attach_rect_calls_drop, order_attach_rect_calls_choose, order_attach_rect_calls_weapon, order_attach_rect_calls_nearby, order_attach_rect_calls_circle, order_attach_rect_calls_ring, order_attach_rect_calls_rect, order_attach_rect_calls_replace, order_attach_rect_calls_piece, order_attach_rect_calls_handler, order_attach_rect_calls_release, order_attach_rect_calls_find, order_attach_rect_calls_start, order_attach_rect_calls_send, order_attach_rect_calls_activity_start, order_attach_rect_calls_activity_walk, order_attach_rect_calls_activity_send, order_attach_rect_calls_kind_name };

inline const auto& order_attach_rect_cases = reference_file.cases<OrderAttachRectCase, 2>("order_attach_rect");
inline const auto& order_attach_rect_calls = reference_file.calls<OrderAttachRectCalled, 4, 4>("order_attach_rect");

// clang-format on

// clang-format off
enum SimScriptStartBuildingBuffer : int8_t { sim_script_start_building_units, sim_script_start_building_orders, sim_script_start_building_game, sim_script_start_building_players, sim_script_start_building_defs, sim_script_start_building_kinds, sim_script_start_building_motion, sim_script_start_building_points, sim_script_start_building_goal_object, sim_script_start_building_goals, sim_script_start_building_scripts, sim_script_start_building_names, sim_script_start_building_choices };

struct SimScriptStartBuildingCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref order{};
    uint32_t word{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into sim_script_start_building_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_script_start_building_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SimScriptStartBuildingCalled : uint8_t { sim_script_start_building_calls_alloc, sim_script_start_building_calls_free, sim_script_start_building_calls_signal, sim_script_start_building_calls_drop, sim_script_start_building_calls_choose, sim_script_start_building_calls_weapon, sim_script_start_building_calls_nearby, sim_script_start_building_calls_circle, sim_script_start_building_calls_ring, sim_script_start_building_calls_rect, sim_script_start_building_calls_replace, sim_script_start_building_calls_piece, sim_script_start_building_calls_handler, sim_script_start_building_calls_release, sim_script_start_building_calls_find, sim_script_start_building_calls_start, sim_script_start_building_calls_send, sim_script_start_building_calls_activity_start, sim_script_start_building_calls_activity_walk, sim_script_start_building_calls_activity_send, sim_script_start_building_calls_kind_name };

inline const auto& sim_script_start_building_cases = reference_file.cases<SimScriptStartBuildingCase, 1>("sim_script_start_building");
inline const auto& sim_script_start_building_changes = reference_file.changes<1>("sim_script_start_building");
inline const auto& sim_script_start_building_calls = reference_file.calls<SimScriptStartBuildingCalled, 9, 3>("sim_script_start_building");

// clang-format on

// clang-format off
enum OrderDestroyBuffer : int8_t { order_destroy_units, order_destroy_orders, order_destroy_game, order_destroy_players, order_destroy_defs, order_destroy_kinds, order_destroy_motion, order_destroy_points, order_destroy_goal_object, order_destroy_goals, order_destroy_scripts, order_destroy_names, order_destroy_choices };

struct OrderDestroyCase {
    const char* name{};
    oa::test::Ref order{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_node{};
    oa::test::Ref units_u0_flagged{};
    int32_t units_u0_pos[3]{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_callbacks{};
    uint8_t units_u0_activity{};
    uint8_t units_u0_script_bits{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u1_flagged{};
    int32_t units_u1_pos[3]{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_callbacks{};
    uint8_t units_u1_activity{};
    uint8_t units_u1_script_bits{};
    uint32_t units_u1_flags{};
    uint8_t orders_o1_kind{};
    uint8_t orders_o1_state{};
    uint32_t orders_o1_pieces{};
    uint32_t orders_o1_wake{};
    oa::test::Ref orders_o1_bound{};
    oa::test::Ref orders_o1_target{};
    oa::test::Ref orders_o1_link_next{};
    oa::test::Ref orders_o1_self{};
    int32_t orders_o1_pos[3]{};
    uint32_t orders_o1_mark{};
    uint32_t orders_o1_carried{};
    int32_t orders_o1_spans[6]{};
    int32_t orders_o1_words[3]{};
    uint32_t orders_o1_marks{};
    uint32_t orders_o1_opened{};
    uint32_t orders_o1_link_pad{};
    oa::test::Ref orders_o1_next{};
    uint32_t orders_o1_tail_a{};
    oa::test::Ref orders_o1_tail_b{};
    uint8_t orders_o2_kind{};
    uint8_t orders_o2_state{};
    uint32_t orders_o2_pieces{};
    uint32_t orders_o2_wake{};
    oa::test::Ref orders_o2_bound{};
    oa::test::Ref orders_o2_target{};
    oa::test::Ref orders_o2_link_next{};
    oa::test::Ref orders_o2_self{};
    int32_t orders_o2_pos[3]{};
    uint32_t orders_o2_mark{};
    uint32_t orders_o2_carried{};
    int32_t orders_o2_spans[6]{};
    int32_t orders_o2_words[3]{};
    uint32_t orders_o2_marks{};
    uint32_t orders_o2_opened{};
    uint32_t orders_o2_link_pad{};
    oa::test::Ref orders_o2_next{};
    uint32_t orders_o2_tail_a{};
    oa::test::Ref orders_o2_tail_b{};
    uint8_t orders_o3_kind{};
    uint8_t orders_o3_state{};
    uint32_t orders_o3_pieces{};
    uint32_t orders_o3_wake{};
    oa::test::Ref orders_o3_bound{};
    oa::test::Ref orders_o3_target{};
    oa::test::Ref orders_o3_link_next{};
    oa::test::Ref orders_o3_self{};
    int32_t orders_o3_pos[3]{};
    uint32_t orders_o3_mark{};
    uint32_t orders_o3_carried{};
    int32_t orders_o3_spans[6]{};
    int32_t orders_o3_words[3]{};
    uint32_t orders_o3_marks{};
    uint32_t orders_o3_opened{};
    uint32_t orders_o3_link_pad{};
    oa::test::Ref orders_o3_next{};
    uint32_t orders_o3_tail_a{};
    oa::test::Ref orders_o3_tail_b{};
    uint8_t orders_o4_kind{};
    uint8_t orders_o4_state{};
    uint32_t orders_o4_pieces{};
    uint32_t orders_o4_wake{};
    oa::test::Ref orders_o4_bound{};
    oa::test::Ref orders_o4_target{};
    oa::test::Ref orders_o4_link_next{};
    oa::test::Ref orders_o4_self{};
    int32_t orders_o4_pos[3]{};
    uint32_t orders_o4_mark{};
    uint32_t orders_o4_carried{};
    int32_t orders_o4_spans[6]{};
    int32_t orders_o4_words[3]{};
    uint32_t orders_o4_marks{};
    uint32_t orders_o4_opened{};
    uint32_t orders_o4_link_pad{};
    oa::test::Ref orders_o4_next{};
    uint32_t orders_o4_tail_a{};
    oa::test::Ref orders_o4_tail_b{};
    uint8_t orders_o5_kind{};
    uint8_t orders_o5_state{};
    uint32_t orders_o5_pieces{};
    uint32_t orders_o5_wake{};
    oa::test::Ref orders_o5_bound{};
    oa::test::Ref orders_o5_target{};
    oa::test::Ref orders_o5_link_next{};
    oa::test::Ref orders_o5_self{};
    int32_t orders_o5_pos[3]{};
    uint32_t orders_o5_mark{};
    uint32_t orders_o5_carried{};
    int32_t orders_o5_spans[6]{};
    int32_t orders_o5_words[3]{};
    uint32_t orders_o5_marks{};
    uint32_t orders_o5_opened{};
    uint32_t orders_o5_link_pad{};
    oa::test::Ref orders_o5_next{};
    uint32_t orders_o5_tail_a{};
    oa::test::Ref orders_o5_tail_b{};
    uint8_t orders_o6_kind{};
    uint8_t orders_o6_state{};
    uint32_t orders_o6_pieces{};
    uint32_t orders_o6_wake{};
    oa::test::Ref orders_o6_bound{};
    oa::test::Ref orders_o6_target{};
    oa::test::Ref orders_o6_link_next{};
    oa::test::Ref orders_o6_self{};
    int32_t orders_o6_pos[3]{};
    uint32_t orders_o6_mark{};
    uint32_t orders_o6_carried{};
    int32_t orders_o6_spans[6]{};
    int32_t orders_o6_words[3]{};
    uint32_t orders_o6_marks{};
    uint32_t orders_o6_opened{};
    uint32_t orders_o6_link_pad{};
    oa::test::Ref orders_o6_next{};
    uint32_t orders_o6_tail_a{};
    oa::test::Ref orders_o6_tail_b{};
    uint8_t orders_o7_kind{};
    uint8_t orders_o7_state{};
    uint32_t orders_o7_pieces{};
    uint32_t orders_o7_wake{};
    oa::test::Ref orders_o7_bound{};
    oa::test::Ref orders_o7_target{};
    oa::test::Ref orders_o7_link_next{};
    oa::test::Ref orders_o7_self{};
    int32_t orders_o7_pos[3]{};
    uint32_t orders_o7_mark{};
    uint32_t orders_o7_carried{};
    int32_t orders_o7_spans[6]{};
    int32_t orders_o7_words[3]{};
    uint32_t orders_o7_marks{};
    uint32_t orders_o7_opened{};
    uint32_t orders_o7_link_pad{};
    oa::test::Ref orders_o7_next{};
    uint32_t orders_o7_tail_a{};
    oa::test::Ref orders_o7_tail_b{};
    uint8_t orders_o8_kind{};
    uint8_t orders_o8_state{};
    uint32_t orders_o8_pieces{};
    uint32_t orders_o8_wake{};
    oa::test::Ref orders_o8_bound{};
    oa::test::Ref orders_o8_target{};
    oa::test::Ref orders_o8_link_next{};
    oa::test::Ref orders_o8_self{};
    int32_t orders_o8_pos[3]{};
    uint32_t orders_o8_mark{};
    uint32_t orders_o8_carried{};
    int32_t orders_o8_spans[6]{};
    int32_t orders_o8_words[3]{};
    uint32_t orders_o8_marks{};
    uint32_t orders_o8_opened{};
    uint32_t orders_o8_link_pad{};
    oa::test::Ref orders_o8_next{};
    uint32_t orders_o8_tail_a{};
    oa::test::Ref orders_o8_tail_b{};
    uint8_t orders_o9_kind{};
    uint8_t orders_o9_state{};
    uint32_t orders_o9_pieces{};
    uint32_t orders_o9_wake{};
    oa::test::Ref orders_o9_bound{};
    oa::test::Ref orders_o9_target{};
    oa::test::Ref orders_o9_link_next{};
    oa::test::Ref orders_o9_self{};
    int32_t orders_o9_pos[3]{};
    uint32_t orders_o9_mark{};
    uint32_t orders_o9_carried{};
    int32_t orders_o9_spans[6]{};
    int32_t orders_o9_words[3]{};
    uint32_t orders_o9_marks{};
    uint32_t orders_o9_opened{};
    uint32_t orders_o9_link_pad{};
    oa::test::Ref orders_o9_next{};
    uint32_t orders_o9_tail_a{};
    oa::test::Ref orders_o9_tail_b{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    int32_t game_def_count{};
    oa::test::Ref game_defs{};
    uint32_t game_tick{};
    uint32_t players_p0_occupied{};
    uint32_t players_p0_id{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_id{};
    uint8_t players_p1_status{};
    int16_t defs_d0_footprint[2]{};
    uint16_t defs_d0_leash{};
    uint32_t defs_d0_trait{};
    int16_t defs_d1_footprint[2]{};
    uint16_t defs_d1_leash{};
    uint32_t defs_d1_trait{};
    int16_t defs_d2_footprint[2]{};
    uint16_t defs_d2_leash{};
    uint32_t defs_d2_trait{};
    int16_t defs_d3_footprint[2]{};
    uint16_t defs_d3_leash{};
    uint32_t defs_d3_trait{};
    int16_t defs_d4_footprint[2]{};
    uint16_t defs_d4_leash{};
    uint32_t defs_d4_trait{};
    int16_t defs_d5_footprint[2]{};
    uint16_t defs_d5_leash{};
    uint32_t defs_d5_trait{};
    uint32_t kinds_k0_handler{};
    uint32_t kinds_k0_marks{};
    uint32_t kinds_k1_handler{};
    uint32_t kinds_k1_marks{};
    uint32_t kinds_k2_handler{};
    uint32_t kinds_k2_marks{};
    uint32_t kinds_k3_handler{};
    uint32_t kinds_k3_marks{};
    uint32_t kinds_k4_handler{};
    uint32_t kinds_k4_marks{};
    uint32_t kinds_k5_handler{};
    uint32_t kinds_k5_marks{};
    uint32_t kinds_k6_handler{};
    uint32_t kinds_k6_marks{};
    uint32_t kinds_k7_handler{};
    uint32_t kinds_k7_marks{};
    oa::test::Ref motion_m0_object{};
    oa::test::Ref motion_m1_object{};
    oa::test::Ref motion_m0_goal{};
    oa::test::Ref motion_m1_goal{};
    int32_t points_at[3]{};
    int32_t points_from[3]{};
    int32_t points_to[3]{};
    oa::test::Ref goal_object_methods{};
    uint32_t goal_object_release{};
    uint8_t names_ground{};
    uint8_t names_vtol{};
    uint8_t names_seek{};
    uint8_t choices_attack{};
    uint8_t choices_move{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_table_end{};
    /// Index into order_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderDestroyCalled : uint8_t { order_destroy_calls_alloc, order_destroy_calls_free, order_destroy_calls_signal, order_destroy_calls_drop, order_destroy_calls_choose, order_destroy_calls_weapon, order_destroy_calls_nearby, order_destroy_calls_circle, order_destroy_calls_ring, order_destroy_calls_rect, order_destroy_calls_replace, order_destroy_calls_piece, order_destroy_calls_handler, order_destroy_calls_release, order_destroy_calls_find, order_destroy_calls_start, order_destroy_calls_send, order_destroy_calls_activity_start, order_destroy_calls_activity_walk, order_destroy_calls_activity_send, order_destroy_calls_kind_name };

inline const auto& order_destroy_cases = reference_file.cases<OrderDestroyCase, 3>("order_destroy");
inline const auto& order_destroy_changes = reference_file.changes<29>("order_destroy");
inline const auto& order_destroy_calls = reference_file.calls<OrderDestroyCalled, 3, 6>("order_destroy");

// clang-format on

// ---- Where the recorded cases kept their buffers ------------------------------------------
//
// The cases name memory as a buffer and an offset. A changed word that holds a pointer is
// recorded as its bytes, so the test places each buffer where the recording placed it: the
// first at the start below, each next one after the last, rounded up past a gap.

constexpr uint32_t recorded_first_buffer = 0x38001000u;

constexpr uint32_t recorded_step(uint32_t size) {
    return (size + 0x10fu) & ~0xffu;
}

/// The world's buffers, in the order the cases name them.
enum Buffer : int8_t {
    b_units,
    b_orders,
    b_game,
    b_players,
    b_defs,
    b_kinds,
    b_motion,
    b_position,
    b_goal_object,
    b_goals,
    b_scripts,
    b_names,
    b_choices,
    buffer_count
};

constexpr int unit_count = 2;
constexpr int slot_count = 10;
constexpr int def_count = 6;
constexpr int kind_count = 8;
constexpr uint32_t unit_bytes = 0x138u;
constexpr uint32_t def_bytes = 0x2a4u;
constexpr uint32_t player_bytes = 0x100u;

constexpr uint32_t buffer_sizes[buffer_count] = {
    unit_count * unit_bytes,
    slot_count * orders::order_bytes,
    0x1a000u,
    0x200u,
    def_count * def_bytes,
    kind_count * 0x19u,
    0x200u,
    0x30u,
    0x20u,
    0x40u,
    0x10u,
    4u,
    4u,
};

struct Places {
    uint32_t at[buffer_count]{};

    constexpr Places() {
        uint32_t next = recorded_first_buffer;
        for (int i = 0; i < buffer_count; ++i) {
            at[i] = next;
            next += recorded_step(buffer_sizes[i]);
        }
    }
};

constexpr Places places{};

/// The program's own image, where an argument is not read.
constexpr uint32_t image_start = 0x400000u;
constexpr uint32_t image_end = image_start + 2560000u;

struct Ref {
    int8_t buffer{};
    int64_t offset{};
};

bool operator==(const Ref& a, const Ref& b) {
    return a.buffer == b.buffer && a.offset == b.offset;
}

template <typename R>
Ref ref_of(const R& r) {
    return Ref{r.buffer, r.offset};
}

uint32_t address_of(const Ref& r) {
    if (r.buffer == -1) {
        return static_cast<uint32_t>(r.offset);
    }
    if (r.buffer < 0 || r.buffer >= buffer_count) {
        std::printf("unexpected reference buffer %d\n", r.buffer);
        OA_CHECK(false);
        return 0;
    }
    return places.at[r.buffer] + static_cast<uint32_t>(r.offset);
}

/// A plain value as the recording states it: a buffer and offset when it falls in one.
Ref value_ref(uint32_t value) {
    for (int i = 0; i < buffer_count; ++i) {
        if (value >= places.at[i] && value < places.at[i] + buffer_sizes[i]) {
            return Ref{static_cast<int8_t>(i), value - places.at[i]};
        }
    }
    if (value > 0xffffu && value >= image_start && value < image_end) {
        return Ref{-3, 0};
    }
    return Ref{-1, value};
}

uint32_t slot_from(const Ref& r, uint32_t link_offset = 0) {
    if (r.buffer == -1 && r.offset == 0) {
        return 0;
    }
    OA_CHECK(r.buffer == b_orders);
    return static_cast<uint32_t>((r.offset - link_offset) / orders::order_bytes);
}

uint32_t slot_address(uint32_t slot, uint32_t link_offset = 0) {
    return slot == 0 ? 0u : places.at[b_orders] + slot * orders::order_bytes + link_offset;
}

int unit_index(const Ref& r) {
    if (r.buffer == -1 && r.offset == 0) {
        return -1;
    }
    OA_CHECK(r.buffer == b_units);
    return static_cast<int>(r.offset / unit_bytes);
}

// ---- The engine's world, built from one case -----------------------------------------------

/// The goal token the world gives the goal object a case names.
constexpr uint32_t goal_object_token = 1u;

enum Called : int {
    c_alloc,
    c_free,
    c_signal,
    c_drop,
    c_choose,
    c_weapon,
    c_nearby,
    c_circle,
    c_ring,
    c_rect,
    c_replace,
    c_piece,
    c_handler,
    c_release,
    c_find,
    c_start,
    c_send,
    c_activity_start,
    c_activity_walk,
    c_activity_send,
    c_kind_name,
};

struct Logged {
    int called{};
    int count{};
    Ref arguments[10]{};
};

struct World {
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    KingdomsUnit units[unit_count]{};
    KingdomsPlayer players[unit_count]{};
    KingdomsUnitDef defs[def_count]{};
    ScriptKind kinds[kind_count]{};
    KingdomsOrder orders[slot_count]{};
    uint8_t in_use[slot_count]{};
    OrderStore store{};
    uint8_t goal_bytes[4 * orders::goal_slot_bytes]{};
    uint8_t goal_in_use[4]{};
    GoalStore goals{};
    oa::kingdoms::sim::orders::IssueOrderHooks activity{};
    oa::kingdoms::sim::orders::OrderChoiceHooks choice{};
    oa::kingdoms::sim::orders::OrderChoiceView view{};
    KingdomsUnitDef choice_def{};
    oa::kingdoms::sim::orders::NearbyHooks nearby{};
    KingdomsUnitDef nearby_def{};
    KingdomsWeapon weapon{};
    oa::kingdoms::sim::orders::NearbyUnitList gathered{};
    uint32_t random_state = 1;
    OrderQueueEnv env{};
    uint32_t motion_goal[unit_count]{};
    uint8_t names[3]{};
    uint8_t choices[2]{};
    uint32_t weapon_result{};
    int32_t find_result{};
    const KingdomsUnit* nearby_unit{};
    const KingdomsUnit* seen_target{};
    int weapon_range_calls{};
    Logged log[24]{};
    int log_count{};

    void add(int called, std::initializer_list<Ref> arguments) {
        if (log_count < 24) {
            Logged& entry = log[log_count];
            entry.called = called;
            entry.count = static_cast<int>(arguments.size());
            int i = 0;
            for (const Ref& r : arguments) {
                if (i < 10) {
                    entry.arguments[i++] = r;
                }
            }
        }
        ++log_count;
    }

    Ref unit_ref(const KingdomsUnit* unit) const {
        if (unit == nullptr) {
            return Ref{-1, 0};
        }
        return Ref{b_units, static_cast<int64_t>(unit - units) * unit_bytes};
    }

    Ref order_ref(const KingdomsOrder& order) const {
        return Ref{b_orders, static_cast<int64_t>(&order - orders) * orders::order_bytes};
    }

    int index_of(const KingdomsUnit& unit) const { return static_cast<int>(&unit - units); }
};

World* g_world = nullptr;

Ref num(int64_t value) {
    return value_ref(static_cast<uint32_t>(value));
}

void bind_hooks(World& w) {
    auto& h = w.env.hooks;
    h.context = &w;
    h.player_from_ref = [](void*, oa_ref32 seat) -> KingdomsPlayer* {
        return &g_world->players[(seat - places.at[b_players]) / player_bytes];
    };
    h.unit_definition = [](void*, oa_ref32 def) -> const KingdomsUnitDef* {
        return &g_world->defs[(def - places.at[b_defs]) / def_bytes];
    };
    h.script_at = [](void*, uint8_t kind) -> const ScriptKind* {
        OA_CHECK(kind < kind_count);
        return &g_world->kinds[kind % kind_count];
    };
    h.kind_for_name = [](void*, const char* name) -> uint8_t {
        g_world->add(c_kind_name, {Ref{-2, 0}, Ref{-3, 0}});
        if (std::strcmp(name, "GROUND_PICKUP") == 0) {
            return g_world->names[0];
        }
        if (std::strcmp(name, "VTOL_PICKUP") == 0) {
            return g_world->names[1];
        }
        OA_CHECK(std::strcmp(name, "Move_Seek_Pickup") == 0);
        return g_world->names[2];
    };
    h.replace_goal = [](void*, KingdomsOrder& order, uint32_t goal) {
        const Ref given =
            goal == 0 ? Ref{-1, 0} : Ref{b_goals, (goal - 1) * orders::goal_slot_bytes};
        g_world->add(c_replace, {g_world->order_ref(order), given});
    };
    h.motion_goal = [](void*, const KingdomsUnit& unit) -> uint32_t {
        return g_world->motion_goal[g_world->index_of(unit)];
    };
    h.release_goal = [](void*, uint32_t goal, int32_t flag) {
        const Ref given = goal == goal_object_token ? Ref{b_goal_object, 0} : value_ref(goal);
        g_world->add(c_release, {given, num(flag)});
    };
    h.release_piece = [](void*, uint32_t piece) { g_world->add(c_piece, {num(piece)}); };
    h.script_piece = [](void*, uint32_t, KingdomsUnit* bound, KingdomsOrder& order, int32_t code) {
        g_world->add(c_handler, {g_world->unit_ref(bound), g_world->order_ref(order), num(code)});
    };
    h.signal_effect = [](void*, KingdomsUnit& unit, int32_t code) {
        g_world->add(c_signal, {g_world->unit_ref(&unit), num(code)});
    };
    h.drop_marked_orders = [](void*, KingdomsUnit& unit, int32_t flag) {
        g_world->add(c_drop, {g_world->unit_ref(&unit), num(flag)});
    };
    h.make_circle =
        [](void*, uint32_t storage, KingdomsOrder& order, int32_t x, int32_t z, uint32_t extra) {
            g_world->add(
                c_circle,
                {Ref{b_goals, (storage - 1) * orders::goal_slot_bytes},
                 g_world->order_ref(order),
                 num(x),
                 num(z),
                 num(extra)}
            );
            return storage;
        };
    h.make_ring = [](void*,
                     uint32_t storage,
                     KingdomsOrder& order,
                     int32_t x,
                     int32_t z,
                     uint32_t radius,
                     uint32_t extra) {
        g_world->add(
            c_ring,
            {Ref{b_goals, (storage - 1) * orders::goal_slot_bytes},
             g_world->order_ref(order),
             num(x),
             num(z),
             num(radius),
             num(extra)}
        );
        return storage;
    };
    h.make_rect =
        [](void*, uint32_t storage, KingdomsOrder& order, uint32_t first, uint32_t second) {
            g_world->add(
                c_rect,
                {Ref{b_goals, (storage - 1) * orders::goal_slot_bytes},
                 g_world->order_ref(order),
                 num(first),
                 num(second)}
            );
            return storage;
        };
    h.find_script = [](void*, KingdomsUnit& unit, const char* name) -> int32_t {
        OA_CHECK(std::strcmp(name, "StartBuilding") == 0);
        g_world->add(c_find, {value_ref(unit.script), Ref{-3, 0}});
        return g_world->find_result;
    };
    h.start_script = [](void*,
                        KingdomsUnit& unit,
                        int32_t index,
                        int32_t a,
                        int32_t b,
                        int32_t c,
                        int32_t d,
                        int32_t e,
                        int32_t f,
                        int32_t g) {
        g_world->add(
            c_start,
            {value_ref(unit.script),
             num(index),
             num(a),
             num(b),
             num(c),
             num(d),
             num(e),
             num(f),
             num(g)}
        );
    };
    h.send_script_call = [](void*,
                            uint32_t unit,
                            int32_t index,
                            int32_t a,
                            int32_t b,
                            int32_t c,
                            int32_t d,
                            int32_t e) {
        g_world->add(c_send, {value_ref(unit), num(index), num(a), num(b), num(c), num(d), num(e)});
    };
    h.weapon_slot = [](void*, KingdomsUnit& unit) -> uint32_t {
        g_world->add(c_weapon, {g_world->unit_ref(&unit)});
        return g_world->weapon_result;
    };

    // The activity change runs in the engine; the calls it makes are the program's.
    auto& a = w.activity;
    a.context = &w;
    a.start_script = [](void*, oa_ref32 script, const char*, int32_t zero, int32_t one) {
        g_world->add(c_activity_start, {value_ref(script), Ref{-3, 0}, num(zero), num(one)});
    };
    a.walk_callbacks = [](void*, KingdomsUnit& unit, int32_t code) {
        g_world->add(c_activity_walk, {g_world->unit_ref(&unit), num(code)});
    };
    a.send_notice = [](void*, uint32_t destination, const orders::ActivityNotice&) {
        g_world->add(c_activity_send, {num(destination), Ref{-2, 0}, num(4)});
    };
    a.player_from_ref = h.player_from_ref;

    // The order choice runs in the engine. Its definition makes the attack choice
    // the unarmed kamikaze and the maneuver the ground move, so each reaches its
    // script lookup, which answers what the case's program call answered.
    auto& c = w.choice;
    c.context = &w;
    w.choice_def.capability_flags = OA_KINGDOMS_CAP_WEAPON1 | OA_KINGDOMS_CAP_CAN_MOVE;
    w.choice_def.trait_flags = OA_KINGDOMS_TRAIT_KAMIKAZE;
    c.definition_of = [](void*, const KingdomsUnit&) -> const KingdomsUnitDef* {
        return &g_world->choice_def;
    };
    c.seat_of = [](void*, const KingdomsUnit& unit) -> KingdomsPlayer* {
        g_world->seen_target = &unit;
        return &g_world->players[g_world->index_of(unit)];
    };
    c.script_index = [](void*, const char* name) -> uint8_t {
        if (std::strcmp(name, "ATTACK_KAMIKAZE") == 0) {
            g_world->add(
                c_choose,
                {Ref{-2, 0},
                 num(3),
                 g_world->unit_ref(&g_world->units[0]),
                 g_world->unit_ref(g_world->seen_target),
                 num(0),
                 num(0)}
            );
            return g_world->choices[0];
        }
        OA_CHECK(std::strcmp(name, "MOVE_GROUND") == 0);
        g_world->add(
            c_choose,
            {Ref{-2, 0},
             num(2),
             g_world->unit_ref(&g_world->units[0]),
             num(0),
             Ref{b_units, 0x68},
             num(0)}
        );
        return g_world->choices[1];
    };

    // The nearby pick runs in the engine. With no seat pictures it gathers no
    // unit and picks none, as the case's program call answered; the weapon range
    // is asked twice when the pick does not use it.
    auto& n = w.nearby;
    n.context = &w;
    n.unit_definition = [](void*, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
        g_world->nearby_unit = &unit;
        return &g_world->nearby_def;
    };
    n.defined_weapon = [](void*, const KingdomsUnitDef&, int32_t slot) -> const KingdomsWeapon* {
        g_world->add(c_nearby, {g_world->unit_ref(g_world->nearby_unit), num(slot), num(0)});
        return &g_world->weapon;
    };
    n.behavior_extra = [](void*, const KingdomsWeapon&) -> uint8_t { return 0; };
    n.unit_owner = [](void*, const KingdomsUnit& unit) -> KingdomsPlayer* {
        return &g_world->players[g_world->index_of(unit)];
    };
    n.weapon_range = [](void*, const KingdomsUnit&, uint32_t) -> int32_t {
        ++g_world->weapon_range_calls;
        return 5;
    };

    auto& e = w.env;
    e.game = w.game.get();
    e.units = w.units;
    e.unit_count = unit_count;
    e.unit_defs = w.defs;
    e.orders = &w.store;
    e.goals = &w.goals;
    e.activity_hooks = &w.activity;
    e.choice_hooks = &w.choice;
    e.choice_view = &w.view;
    e.nearby_hooks = &w.nearby;
    e.gathered = &w.gathered;
    e.random_state = &w.random_state;
}

/// The bytes of the units and orders buffers as the case gave them to the program.
struct Image {
    uint8_t units[unit_count * unit_bytes]{};
    uint8_t orders[slot_count * orders::order_bytes]{};
};

template <typename T>
void put(uint8_t* bytes, uint32_t offset, T value) {
    std::memcpy(bytes + offset, &value, sizeof value);
}

uint32_t engine_goal(const Ref& r) {
    if (r.buffer == b_goal_object && r.offset == 0) {
        return goal_object_token;
    }
    return address_of(r);
}

/// Builds the engine world and the program's starting image from one case.
template <typename C>
void load(World& w, const C& c, Image& image, uint32_t used) {
    bind_hooks(w);
    KingdomsGame& game = *w.game;
    game.unit_array_begin = places.at[b_units];
    game.unit_array_end = places.at[b_units] + unit_count * unit_bytes;
    game.unit_def_count = c.game_def_count;
    game.sim_tick = c.game_tick;
    const auto unit_fields = [&](int i,
                                 uint16_t slot,
                                 const auto& motion,
                                 const auto& node,
                                 const auto& flagged,
                                 const int32_t* pos,
                                 const auto& def,
                                 const auto& seat,
                                 const auto& script,
                                 const auto& callbacks,
                                 uint8_t activity,
                                 uint8_t script_bits,
                                 uint32_t flags) {
        KingdomsUnit& u = w.units[i];
        u.slot_index = slot;
        u.motion = address_of(ref_of(motion));
        u.node_list = slot_from(ref_of(node));
        u.flagged_node_list = slot_from(ref_of(flagged));
        u.pos_x = pos[0];
        u.pos_y = pos[1];
        u.pos_z = pos[2];
        u.def = address_of(ref_of(def));
        u.seat = address_of(ref_of(seat));
        u.script = address_of(ref_of(script));
        u.callback_list = slot_from(ref_of(callbacks), 0x12);
        u.activity = activity;
        u.script_bits = script_bits;
        u.flags = flags;
        uint8_t* b = image.units + i * unit_bytes;
        put(b, 2, slot);
        put(b, 8, address_of(ref_of(motion)));
        put(b, 0x60, address_of(ref_of(node)));
        put(b, 0x64, address_of(ref_of(flagged)));
        std::memcpy(b + 0x68, pos, 12);
        put(b, 0xb4, address_of(ref_of(def)));
        put(b, 0xb8, address_of(ref_of(seat)));
        put(b, 0xbc, address_of(ref_of(script)));
        put(b, 0xc4, address_of(ref_of(callbacks)));
        b[0x114] = activity;
        b[0x12f] = script_bits;
        put(b, 0x130, flags);
    };
    unit_fields(
        0,
        c.units_u0_slot,
        c.units_u0_motion,
        c.units_u0_node,
        c.units_u0_flagged,
        c.units_u0_pos,
        c.units_u0_def,
        c.units_u0_seat,
        c.units_u0_script,
        c.units_u0_callbacks,
        c.units_u0_activity,
        c.units_u0_script_bits,
        c.units_u0_flags
    );
    unit_fields(
        1,
        c.units_u1_slot,
        c.units_u1_motion,
        c.units_u1_node,
        c.units_u1_flagged,
        c.units_u1_pos,
        c.units_u1_def,
        c.units_u1_seat,
        c.units_u1_script,
        c.units_u1_callbacks,
        c.units_u1_activity,
        c.units_u1_script_bits,
        c.units_u1_flags
    );
    w.players[0].occupied = c.players_p0_occupied;
    w.players[0].directplay_id = c.players_p0_id;
    w.players[0].status = c.players_p0_status;
    w.players[1].occupied = c.players_p1_occupied;
    w.players[1].directplay_id = c.players_p1_id;
    w.players[1].status = c.players_p1_status;
    const auto def_fields = [&](int i, const int16_t* footprint, uint16_t leash, uint32_t trait) {
        w.defs[i].footprint_x = footprint[0];
        w.defs[i].footprint_z = footprint[1];
        w.defs[i].maneuver_leash = leash;
        w.defs[i].trait_flags = trait;
    };
    def_fields(0, c.defs_d0_footprint, c.defs_d0_leash, c.defs_d0_trait);
    def_fields(1, c.defs_d1_footprint, c.defs_d1_leash, c.defs_d1_trait);
    def_fields(2, c.defs_d2_footprint, c.defs_d2_leash, c.defs_d2_trait);
    def_fields(3, c.defs_d3_footprint, c.defs_d3_leash, c.defs_d3_trait);
    def_fields(4, c.defs_d4_footprint, c.defs_d4_leash, c.defs_d4_trait);
    def_fields(5, c.defs_d5_footprint, c.defs_d5_leash, c.defs_d5_trait);
    const uint32_t handlers[kind_count] = {
        c.kinds_k0_handler,
        c.kinds_k1_handler,
        c.kinds_k2_handler,
        c.kinds_k3_handler,
        c.kinds_k4_handler,
        c.kinds_k5_handler,
        c.kinds_k6_handler,
        c.kinds_k7_handler
    };
    const uint32_t marks[kind_count] = {
        c.kinds_k0_marks,
        c.kinds_k1_marks,
        c.kinds_k2_marks,
        c.kinds_k3_marks,
        c.kinds_k4_marks,
        c.kinds_k5_marks,
        c.kinds_k6_marks,
        c.kinds_k7_marks
    };
    for (int k = 0; k < kind_count; ++k) {
        w.kinds[k].handler = handlers[k];
        w.kinds[k].marks = marks[k];
    }
    const auto order_fields = [&](int s,
                                  uint8_t kind,
                                  uint8_t state,
                                  uint32_t pieces,
                                  uint32_t wake,
                                  const auto& bound,
                                  const auto& target,
                                  const auto& link_next,
                                  const auto& self,
                                  const int32_t* pos,
                                  uint32_t mark,
                                  uint32_t carried,
                                  const int32_t* spans,
                                  const int32_t* words,
                                  uint32_t order_marks,
                                  uint32_t opened,
                                  uint32_t link_pad,
                                  const auto& next,
                                  uint32_t tail_a,
                                  const auto& tail_b) {
        KingdomsOrder& o = w.orders[s];
        o = KingdomsOrder{};
        o.kind = kind;
        o.state = state;
        o.pieces = pieces;
        o.wake_tick = wake;
        o.bound = address_of(ref_of(bound));
        o.target = address_of(ref_of(target));
        o.link_next = slot_from(ref_of(link_next), 0x12);
        o.self = slot_from(ref_of(self));
        o.pos_x = pos[0];
        o.pos_y = pos[1];
        o.pos_z = pos[2];
        o.mark_x = static_cast<int16_t>(mark);
        o.mark_z = static_cast<int16_t>(mark >> 16);
        o.carried_pair = carried;
        o.span_a = spans[0];
        o.span_b = spans[1];
        o.span_c = spans[2];
        o.span_d = spans[3];
        o.span_e = spans[4];
        o.span_f = spans[5];
        o.count = words[0];
        o.extra = words[1];
        o.limit = words[2];
        o.marks = order_marks;
        o.opened_tick = opened;
        o.link_pad = link_pad;
        o.next = slot_from(ref_of(next));
        o.tail_a = tail_a;
        o.tail_b = engine_goal(ref_of(tail_b));
        uint8_t* b = image.orders + s * orders::order_bytes;
        b[4] = kind;
        b[5] = state;
        put(b, 6, pieces);
        put(b, 0xa, wake);
        put(b, 0xe, address_of(ref_of(bound)));
        put(b, 0x16, address_of(ref_of(target)));
        put(b, 0x1a, address_of(ref_of(link_next)));
        put(b, 0x1e, address_of(ref_of(self)));
        std::memcpy(b + 0x22, pos, 12);
        put(b, 0x2e, mark);
        put(b, 0x32, carried);
        std::memcpy(b + 0x36, spans, 24);
        std::memcpy(b + 0x4e, words, 12);
        put(b, 0x5a, order_marks);
        put(b, 0x5e, opened);
        put(b, 0x62, link_pad);
        put(b, 0x66, address_of(ref_of(next)));
        put(b, 0x6a, tail_a);
        put(b, 0x6e, address_of(ref_of(tail_b)));
    };
#define OA_ORDER_FIELDS(n)                                                                         \
    order_fields(                                                                                  \
        n,                                                                                         \
        c.orders_o##n##_kind,                                                                      \
        c.orders_o##n##_state,                                                                     \
        c.orders_o##n##_pieces,                                                                    \
        c.orders_o##n##_wake,                                                                      \
        c.orders_o##n##_bound,                                                                     \
        c.orders_o##n##_target,                                                                    \
        c.orders_o##n##_link_next,                                                                 \
        c.orders_o##n##_self,                                                                      \
        c.orders_o##n##_pos,                                                                       \
        c.orders_o##n##_mark,                                                                      \
        c.orders_o##n##_carried,                                                                   \
        c.orders_o##n##_spans,                                                                     \
        c.orders_o##n##_words,                                                                     \
        c.orders_o##n##_marks,                                                                     \
        c.orders_o##n##_opened,                                                                    \
        c.orders_o##n##_link_pad,                                                                  \
        c.orders_o##n##_next,                                                                      \
        c.orders_o##n##_tail_a,                                                                    \
        c.orders_o##n##_tail_b                                                                     \
    )
    OA_ORDER_FIELDS(1);
    OA_ORDER_FIELDS(2);
    OA_ORDER_FIELDS(3);
    OA_ORDER_FIELDS(4);
    OA_ORDER_FIELDS(5);
    OA_ORDER_FIELDS(6);
    OA_ORDER_FIELDS(7);
    OA_ORDER_FIELDS(8);
    OA_ORDER_FIELDS(9);
#undef OA_ORDER_FIELDS
    for (int s = 0; s < slot_count; ++s) {
        w.in_use[s] = (s >= 1 && static_cast<uint32_t>(s) < used) ? 1 : 0;
    }
    w.store = OrderStore{w.orders, w.in_use, slot_count, used - 1};
    w.goals = GoalStore{w.goal_bytes, w.goal_in_use, 4, 3};
    std::memset(w.goal_bytes, 0xee, sizeof w.goal_bytes);
    for (int i = 0; i < unit_count; ++i) {
        w.motion_goal[i] = 0;
    }
    w.motion_goal[0] = engine_goal(ref_of(c.motion_m0_goal));
    w.motion_goal[1] = engine_goal(ref_of(c.motion_m1_goal));
    for (int s = 1; s < slot_count; ++s) {
        if (w.orders[s].tail_b == goal_object_token) {
            w.goal_in_use[0] = 1;
        }
    }
    w.names[0] = c.names_ground;
    w.names[1] = c.names_vtol;
    w.names[2] = c.names_seek;
    w.choices[0] = c.choices_attack;
    w.choices[1] = c.choices_move;
}

/// The units and orders buffers as the engine left them, in the program's form.
void engine_image(const World& w, const Image& before, Image& out) {
    out = before;
    for (int i = 0; i < unit_count; ++i) {
        const KingdomsUnit& u = w.units[i];
        uint8_t* b = out.units + i * unit_bytes;
        put(b, 2, u.slot_index);
        put(b, 8, u.motion);
        put(b, 0x60, slot_address(u.node_list));
        put(b, 0x64, slot_address(u.flagged_node_list));
        put(b, 0x68, u.pos_x);
        put(b, 0x6c, u.pos_y);
        put(b, 0x70, u.pos_z);
        put(b, 0xb4, u.def);
        put(b, 0xb8, u.seat);
        put(b, 0xbc, u.script);
        put(b, 0xc4, slot_address(u.callback_list, 0x12));
        b[0x114] = u.activity;
        b[0x12f] = u.script_bits;
        put(b, 0x130, u.flags);
    }
    for (int s = 1; s < slot_count; ++s) {
        const KingdomsOrder& o = w.orders[s];
        uint8_t* b = out.orders + s * orders::order_bytes;
        b[4] = o.kind;
        b[5] = o.state;
        put(b, 6, o.pieces);
        put(b, 0xa, o.wake_tick);
        put(b, 0xe, o.bound);
        put(b, 0x16, o.target);
        put(b, 0x1a, slot_address(o.link_next, 0x12));
        put(b, 0x1e, slot_address(o.self));
        put(b, 0x22, o.pos_x);
        put(b, 0x26, o.pos_y);
        put(b, 0x2a, o.pos_z);
        put(b, 0x2e, o.mark_x);
        put(b, 0x30, o.mark_z);
        put(b, 0x32, o.carried_pair);
        put(b, 0x36, o.span_a);
        put(b, 0x3a, o.span_b);
        put(b, 0x3e, o.span_c);
        put(b, 0x42, o.span_d);
        put(b, 0x46, o.span_e);
        put(b, 0x4a, o.span_f);
        put(b, 0x4e, o.count);
        put(b, 0x52, o.extra);
        put(b, 0x56, o.limit);
        put(b, 0x5a, o.marks);
        put(b, 0x5e, o.opened_tick);
        put(b, 0x62, o.link_pad);
        put(b, 0x66, slot_address(o.next));
        put(b, 0x6a, o.tail_a);
        put(b, 0x6e, o.tail_b == goal_object_token ? places.at[b_goal_object] : o.tail_b);
    }
}

/// Words of an order that name the program's own code (its method table and its
/// callback method); the engine's order does not keep them.
bool code_word(uint32_t offset) {
    const uint32_t within = offset % orders::order_bytes;
    return within < 4 || (within >= 0x12 && within < 0x16);
}

struct Outcome {
    const char* routine{};
    const char* name{};
    bool failed{};
};

void note(Outcome& outcome, bool ok, const char* what) {
    if (!ok && !outcome.failed) {
        std::printf("%s, %s: %s differs from the program\n", outcome.routine, outcome.name, what);
        outcome.failed = true;
    }
    OA_CHECK(ok);
}

/// Checks the buffers, the stores and the calls against one recorded case.
template <typename Change, typename Call>
void check_case(
    Outcome& outcome,
    const World& w,
    const Image& before,
    uint32_t used,
    const Change* changes,
    uint32_t first_change,
    uint32_t change_count,
    const Call* calls,
    uint32_t first_call,
    uint32_t call_count,
    const uint8_t* goal_before
) {
    Image expected = before;
    bool other_buffer = false;
    for (uint32_t i = first_change; i < first_change + change_count; ++i) {
        const Change& row = changes[i];
        if (row.buffer == b_units) {
            expected.units[row.offset] = row.value;
        } else if (row.buffer == b_orders) {
            expected.orders[row.offset] = row.value;
        } else {
            other_buffer = true;
        }
    }
    note(outcome, !other_buffer, "a buffer besides the units and orders");
    Image engine{};
    engine_image(w, before, engine);
    for (uint32_t offset = 0; offset < sizeof engine.orders; ++offset) {
        if (code_word(offset)) {
            engine.orders[offset] = expected.orders[offset];
        }
    }
    note(
        outcome, std::memcmp(engine.units, expected.units, sizeof engine.units) == 0, "a unit byte"
    );
    note(
        outcome,
        std::memcmp(engine.orders, expected.orders, sizeof engine.orders) == 0,
        "an order byte"
    );
    // Order and goal slots: what the program took and freed.
    uint8_t live[slot_count]{};
    for (uint32_t s = 1; s < used && s < slot_count; ++s) {
        live[s] = 1;
    }
    uint8_t goal_live[4]{};
    std::memcpy(goal_live, goal_before, sizeof goal_live);
    int logged = 0;
    bool calls_match = true;
    for (uint32_t i = first_call; i < first_call + call_count; ++i) {
        const Call& call = calls[i];
        const int called = static_cast<int>(call.called);
        if (called == c_alloc) {
            const Ref result = ref_of(call.result);
            if (result.buffer == b_orders) {
                live[result.offset / orders::order_bytes] = 1;
            } else if (result.buffer == b_goals) {
                const auto slot = static_cast<uint32_t>(result.offset / orders::goal_slot_bytes);
                goal_live[slot] = 1;
                // The goal store clears as many bytes as the program asked for.
                const auto size = static_cast<uint32_t>(call.arguments[0].offset);
                const uint8_t* bytes = w.goal_bytes + slot * orders::goal_slot_bytes;
                bool cleared = size <= orders::goal_slot_bytes;
                for (uint32_t k = 0; cleared && k < orders::goal_slot_bytes; ++k) {
                    cleared = bytes[k] == (k < size ? 0 : 0xee);
                }
                note(outcome, cleared, "the goal's size");
            }
            continue;
        }
        if (called == c_free) {
            const Ref freed = ref_of(call.arguments[0]);
            OA_CHECK(freed.buffer == b_orders);
            live[freed.offset / orders::order_bytes] = 0;
            continue;
        }
        if (called == c_release) {
            goal_live[0] = 0;
        }
        if (logged >= w.log_count || logged >= 24) {
            calls_match = false;
            break;
        }
        const Logged& mine = w.log[logged++];
        if (mine.called != called || mine.count != call.argument_count) {
            std::printf(
                "call %d: engine %d with %d, program %d with %d\n",
                logged - 1,
                mine.called,
                mine.count,
                called,
                call.argument_count
            );
            calls_match = false;
            break;
        }
        for (int a = 0; a < mine.count; ++a) {
            if (!(mine.arguments[a] == ref_of(call.arguments[a]))) {
                std::printf(
                    "call %d argument %d: engine %d:%lld, program %d:%lld\n",
                    logged - 1,
                    a,
                    mine.arguments[a].buffer,
                    static_cast<long long>(mine.arguments[a].offset),
                    call.arguments[a].buffer,
                    static_cast<long long>(call.arguments[a].offset)
                );
                calls_match = false;
            }
        }
    }
    note(outcome, calls_match && logged == w.log_count, "the calls");
    note(outcome, std::memcmp(live, w.in_use, sizeof live) == 0, "the order slots in use");
    note(
        outcome,
        std::memcmp(goal_live, w.goal_in_use, sizeof goal_live) == 0,
        "the goal slots in use"
    );
}

/// No calls recorded for a routine: an empty list.
struct NoCall {
    int called{};
    uint8_t argument_count{};
    Ref arguments[1]{};
    Ref result{};
};

/// No byte changes recorded for a routine: an empty list.
struct NoChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

/// Slots 1 up to the last one that names itself hold live orders.
template <typename C>
uint32_t used_of(const C& c) {
    const bool named[slot_count] = {
        false,
        c.orders_o1_self.buffer != -1,
        c.orders_o2_self.buffer != -1,
        c.orders_o3_self.buffer != -1,
        c.orders_o4_self.buffer != -1,
        c.orders_o5_self.buffer != -1,
        c.orders_o6_self.buffer != -1,
        c.orders_o7_self.buffer != -1,
        c.orders_o8_self.buffer != -1,
        c.orders_o9_self.buffer != -1
    };
    uint32_t used = 1;
    for (uint32_t s = 1; s < slot_count; ++s) {
        if (named[s]) {
            used = s + 1;
        }
    }
    return used;
}

KingdomsOrder* order_or_null(World& w, const Ref& r) {
    const uint32_t slot = slot_from(r);
    return slot == 0 ? nullptr : &w.orders[slot];
}

KingdomsUnit* unit_or_null(World& w, const Ref& r) {
    const int index = unit_index(r);
    return index < 0 ? nullptr : &w.units[index];
}

/// The case's three points buffer words a reference names, or null.
template <typename C>
const int32_t* point_or_null(const Ref& r, const C& c) {
    if (r.buffer == -1 && r.offset == 0) {
        return nullptr;
    }
    OA_CHECK(r.buffer == b_position);
    if (r.offset == 0x10) {
        return c.points_from;
    }
    if (r.offset == 0x20) {
        return c.points_to;
    }
    return c.points_at;
}

/// What the case's stubbed calls answered, for the engine's fakes to answer.
template <typename Call>
void answers(World& w, const Call* calls, uint32_t first, uint32_t count) {
    for (uint32_t i = first; i < first + count; ++i) {
        const int called = static_cast<int>(calls[i].called);
        if (called == c_find) {
            w.find_result = static_cast<int32_t>(address_of(ref_of(calls[i].result)));
        } else if (called == c_weapon) {
            w.weapon_result = address_of(ref_of(calls[i].result));
        }
    }
}

void check_order_set_kind() {
    int differing = 0;
    for (const auto& c : order_set_kind_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_set_kind", c.name};
        orders::order_set_kind(
            w.orders[slot_from(ref_of(c.order))], static_cast<uint8_t>(c.kind), w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_set_kind_changes,
            c.first_change,
            c.change_count,
            static_cast<const NoCall*>(nullptr),
            0u,
            0u,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_set_kind: %d case(s) differ\n", differing);
}

void check_order_unlink_and_destroy() {
    int differing = 0;
    for (const auto& c : order_unlink_and_destroy_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_unlink_and_destroy_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_unlink_and_destroy", c.name};
        orders::order_unlink_and_destroy(
            w.units[unit_index(ref_of(c.unit))], w.orders[slot_from(ref_of(c.order))], w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_unlink_and_destroy_changes,
            c.first_change,
            c.change_count,
            order_unlink_and_destroy_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_unlink_and_destroy: %d case(s) differ\n", differing);
}

void check_order_insert_in_queue() {
    int differing = 0;
    for (const auto& c : order_insert_in_queue_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_insert_in_queue_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_insert_in_queue", c.name};
        orders::order_insert_in_queue(
            w.units[unit_index(ref_of(c.unit))],
            order_or_null(w, ref_of(c.order)),
            order_or_null(w, ref_of(c.before)),
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_insert_in_queue_changes,
            c.first_change,
            c.change_count,
            order_insert_in_queue_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_insert_in_queue: %d case(s) differ\n", differing);
}

void check_order_queue_at_head() {
    int differing = 0;
    for (const auto& c : order_queue_at_head_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_queue_at_head_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_queue_at_head", c.name};
        orders::order_queue_at_head(
            w.units[unit_index(ref_of(c.unit))], order_or_null(w, ref_of(c.order)), w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_queue_at_head_changes,
            c.first_change,
            c.change_count,
            order_queue_at_head_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_queue_at_head: %d case(s) differ\n", differing);
}

void check_order_queue_front_or_drop() {
    int differing = 0;
    for (const auto& c : order_queue_front_or_drop_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_queue_front_or_drop_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_queue_front_or_drop", c.name};
        orders::order_queue_front_or_drop(
            w.units[unit_index(ref_of(c.unit))], order_or_null(w, ref_of(c.order)), w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_queue_front_or_drop_changes,
            c.first_change,
            c.change_count,
            order_queue_front_or_drop_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_queue_front_or_drop: %d case(s) differ\n", differing);
}

void check_order_queue_interrupt() {
    int differing = 0;
    for (const auto& c : order_queue_interrupt_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_queue_interrupt_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_queue_interrupt", c.name};
        orders::order_queue_interrupt(
            w.units[unit_index(ref_of(c.unit))], order_or_null(w, ref_of(c.order)), w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_queue_interrupt_changes,
            c.first_change,
            c.change_count,
            order_queue_interrupt_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_queue_interrupt: %d case(s) differ\n", differing);
}

// clang-format off
enum MakeUnitLinkBuffer : int8_t { make_unit_link_link, make_unit_link_unit };

struct MakeUnitLinkCase {
    oa::test::Ref self{};
    oa::test::Ref actor{};
    uint32_t extra{};
    oa::test::Ref link_target{};
    oa::test::Ref link_next{};
    uint32_t link_object{};
    oa::test::Ref unit_list{};
    uint32_t unit_flags{};
    oa::test::Ref result{};
    /// Index into make_unit_link_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& make_unit_link_cases = reference_file.cases<MakeUnitLinkCase, 11>("make_unit_link");
inline const auto& make_unit_link_changes = reference_file.changes<90>("make_unit_link");

enum AttachUnitLinkBuffer : int8_t { attach_unit_link_link, attach_unit_link_unit };

struct AttachUnitLinkCase {
    oa::test::Ref self{};
    oa::test::Ref actor{};
    oa::test::Ref link_target{};
    oa::test::Ref link_next{};
    uint32_t link_object{};
    oa::test::Ref unit_list{};
    uint32_t unit_flags{};
    /// Index into attach_unit_link_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& attach_unit_link_cases = reference_file.cases<AttachUnitLinkCase, 11>("attach_unit_link");
inline const auto& attach_unit_link_changes = reference_file.changes<36>("attach_unit_link");

// clang-format on

template <class Case, class Change>
void check_unit_link(const Case& item, const Change* changes) {
    using oa::kingdoms::sim::movement::AirborneLink;
    constexpr auto self = recorded_first_buffer;
    constexpr auto target = self + recorded_step(sizeof(AirborneLink));
    KingdomsUnit unit{};
    unit.flags = item.unit_flags;
    unit.callback_list = static_cast<uint32_t>(item.unit_list.offset);
    AirborneLink link{
        0,
        static_cast<uint32_t>(item.link_target.offset),
        static_cast<uint32_t>(item.link_next.offset),
        item.link_object
    };
    auto after_link = link;
    auto after_unit = unit;
    for (auto i = item.first_change; i != item.first_change + item.change_count; ++i) {
        const auto& change = changes[i];
        if (change.buffer == item.self.buffer) {
            OA_CHECK(change.offset < sizeof link);
            if (change.offset < sizeof link)
                reinterpret_cast<unsigned char*>(&after_link)[change.offset] = change.value;
        } else {
            OA_CHECK(change.buffer == item.actor.buffer && change.offset < sizeof unit);
            if (change.offset < sizeof unit)
                reinterpret_cast<unsigned char*>(&after_unit)[change.offset] = change.value;
        }
    }
    auto* actor = item.actor.buffer < 0 ? nullptr : &unit;
    if constexpr (requires { item.extra; }) {
        OA_CHECK(item.result.buffer == item.self.buffer && item.result.offset == 0);
        OA_CHECK(&orders::make_unit_link(link, self, actor, target, item.extra) == &link);
        // The reference method table corresponds to the base callback.
        after_link.head = 0;
    } else {
        orders::boneyards_link_object_by_flags(link, self, actor, target);
    }
    OA_CHECK(std::memcmp(&link, &after_link, sizeof link) == 0);
    OA_CHECK(std::memcmp(&unit, &after_unit, sizeof unit) == 0);
}

void check_order_construct() {
    for (const auto& item : make_unit_link_cases)
        check_unit_link(item, make_unit_link_changes);
    for (const auto& item : attach_unit_link_cases)
        check_unit_link(item, attach_unit_link_changes);

    int differing = 0;
    for (const auto& c : order_construct_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_construct", c.name};
        const uint32_t slot = slot_from(ref_of(c.order));
        w.in_use[slot] = 1;
        ++used;
        orders::order_construct(
            w.orders[slot],
            static_cast<uint8_t>(c.kind),
            unit_or_null(w, ref_of(c.link)),
            point_or_null(ref_of(c.position), c),
            static_cast<int32_t>(c.count),
            static_cast<int32_t>(c.extra),
            static_cast<int32_t>(c.limit),
            c.span0,
            c.span1,
            c.span2,
            c.span3,
            c.span4,
            c.span5,
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_construct_changes,
            c.first_change,
            c.change_count,
            static_cast<const NoCall*>(nullptr),
            0u,
            0u,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_construct: %d case(s) differ\n", differing);
}

void check_order_ensure_parked() {
    int differing = 0;
    for (const auto& c : order_ensure_parked_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_ensure_parked_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_ensure_parked", c.name};
        orders::order_ensure_parked(
            w.units[unit_index(ref_of(c.unit))], w.orders[slot_from(ref_of(c.order))], w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_ensure_parked_changes,
            c.first_change,
            c.change_count,
            order_ensure_parked_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_ensure_parked: %d case(s) differ\n", differing);
}

void check_order_issue_built() {
    int differing = 0;
    for (const auto& c : order_issue_built_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_issue_built_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_issue_built", c.name};
        orders::order_issue_built(
            static_cast<uint8_t>(c.kind),
            static_cast<int32_t>(c.drop_gate),
            w.units[unit_index(ref_of(c.unit))],
            unit_or_null(w, ref_of(c.link)),
            point_or_null(ref_of(c.position), c),
            static_cast<int32_t>(c.count),
            static_cast<int32_t>(c.extra),
            static_cast<int32_t>(c.queue_mode),
            static_cast<int32_t>(c.rectangle),
            point_or_null(ref_of(c.span_from), c),
            point_or_null(ref_of(c.span_to), c),
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            order_issue_built_changes,
            c.first_change,
            c.change_count,
            order_issue_built_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_issue_built: %d case(s) differ\n", differing);
}

void check_sim_issue_pickup() {
    int differing = 0;
    for (const auto& c : sim_issue_pickup_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, sim_issue_pickup_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"sim_issue_pickup", c.name};
        const int32_t got = orders::sim_issue_pickup(
            static_cast<uint8_t>(c.kind),
            static_cast<int32_t>(c.search),
            static_cast<int32_t>(c.queue_mode),
            w.units[unit_index(ref_of(c.unit))],
            unit_or_null(w, ref_of(c.target)),
            point_or_null(ref_of(c.position), c),
            static_cast<int32_t>(c.type_index),
            static_cast<int32_t>(c.extra),
            static_cast<int32_t>(c.keep),
            static_cast<int32_t>(c.footprint),
            w.env
        );
        note(outcome, static_cast<uint8_t>(got) == c.result, "the result");
        check_case(
            outcome,
            w,
            before,
            used,
            sim_issue_pickup_changes,
            c.first_change,
            c.change_count,
            sim_issue_pickup_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("sim_issue_pickup: %d case(s) differ\n", differing);
}

void check_sim_queue_chosen_order() {
    int differing = 0;
    for (const auto& c : sim_queue_chosen_order_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, sim_queue_chosen_order_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"sim_queue_chosen_order", c.name};
        const int32_t got = orders::sim_queue_chosen_order(
            w.units[unit_index(ref_of(c.unit))],
            w.units[unit_index(ref_of(c.other))],
            static_cast<int32_t>(c.engage),
            point_or_null(ref_of(c.position), c),
            static_cast<int32_t>(c.counted),
            static_cast<int32_t>(c.force),
            w.env
        );
        note(outcome, static_cast<uint32_t>(got) == c.result, "the result");
        check_case(
            outcome,
            w,
            before,
            used,
            sim_queue_chosen_order_changes,
            c.first_change,
            c.change_count,
            sim_queue_chosen_order_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("sim_queue_chosen_order: %d case(s) differ\n", differing);
}

void check_order_pick_nearby_builder() {
    int differing = 0;
    for (const auto& c : order_pick_nearby_builder_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_pick_nearby_builder_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_pick_nearby_builder", c.name};
        const uint32_t got =
            orders::order_pick_nearby_builder(w.units[unit_index(ref_of(c.unit))], w.env);
        note(outcome, got == c.result, "the result");
        int picks = 0;
        for (int i = 0; i < w.log_count && i < 24; ++i) {
            picks += w.log[i].called == c_nearby ? 1 : 0;
        }
        note(outcome, w.weapon_range_calls == 2 * picks, "the weapon range asked");
        check_case(
            outcome,
            w,
            before,
            used,
            static_cast<const NoChange*>(nullptr),
            0u,
            0u,
            order_pick_nearby_builder_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_pick_nearby_builder: %d case(s) differ\n", differing);
}

void check_order_attach_circle() {
    int differing = 0;
    for (const auto& c : order_attach_circle_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_attach_circle_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_attach_circle", c.name};
        orders::order_attach_circle(
            w.orders[slot_from(ref_of(c.order))],
            point_or_null(ref_of(c.position), c),
            c.extra,
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            static_cast<const NoChange*>(nullptr),
            0u,
            0u,
            order_attach_circle_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_attach_circle: %d case(s) differ\n", differing);
}

void check_order_attach_ring() {
    int differing = 0;
    for (const auto& c : order_attach_ring_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_attach_ring_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_attach_ring", c.name};
        orders::order_attach_ring(
            w.orders[slot_from(ref_of(c.order))],
            point_or_null(ref_of(c.position), c),
            c.radius,
            c.extra,
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            static_cast<const NoChange*>(nullptr),
            0u,
            0u,
            order_attach_ring_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_attach_ring: %d case(s) differ\n", differing);
}

void check_order_attach_rect() {
    int differing = 0;
    for (const auto& c : order_attach_rect_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_attach_rect_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_attach_rect", c.name};
        orders::order_attach_rect(w.orders[slot_from(ref_of(c.order))], c.first, c.second, w.env);
        check_case(
            outcome,
            w,
            before,
            used,
            static_cast<const NoChange*>(nullptr),
            0u,
            0u,
            order_attach_rect_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_attach_rect: %d case(s) differ\n", differing);
}

void check_sim_script_start_building() {
    int differing = 0;
    for (const auto& c : sim_script_start_building_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, sim_script_start_building_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"sim_script_start_building", c.name};
        orders::sim_script_start_building(
            w.units[unit_index(ref_of(c.unit))],
            w.orders[slot_from(ref_of(c.order))],
            static_cast<uint16_t>(c.word),
            w.env
        );
        check_case(
            outcome,
            w,
            before,
            used,
            sim_script_start_building_changes,
            c.first_change,
            c.change_count,
            sim_script_start_building_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("sim_script_start_building: %d case(s) differ\n", differing);
}

void check_order_destroy() {
    int differing = 0;
    for (const auto& c : order_destroy_cases) {
        auto world = std::make_unique<World>();
        World& w = *world;
        g_world = &w;
        Image before{};
        uint32_t used = used_of(c);
        load(w, c, before, used);
        answers(w, order_destroy_calls, c.first_call, c.call_count);
        uint8_t goal_before[4]{};
        std::memcpy(goal_before, w.goal_in_use, sizeof goal_before);
        Outcome outcome{"order_destroy", c.name};
        orders::order_destroy(w.orders[slot_from(ref_of(c.order))], w.env);
        check_case(
            outcome,
            w,
            before,
            used,
            order_destroy_changes,
            c.first_change,
            c.change_count,
            order_destroy_calls,
            c.first_call,
            c.call_count,
            goal_before
        );
        differing += outcome.failed ? 1 : 0;
    }
    std::printf("order_destroy: %d case(s) differ\n", differing);
}

// ---- The three feature tests ------------------------------------------------------------

constexpr uint32_t feature_buffer_sizes[4] = {13u * 14u, 0x140u, 0x60u, 0x1a000u};

constexpr uint32_t feature_place(int index) {
    uint32_t at = recorded_first_buffer;
    for (int i = 0; i < index; ++i) {
        at += recorded_step(feature_buffer_sizes[i]);
    }
    return at;
}

struct FeatureWorld {
    std::unique_ptr<KingdomsFeature[]> defs{std::make_unique<KingdomsFeature[]>(0x10000)};
    std::unique_ptr<FeatureAnimation[]> anims{std::make_unique<FeatureAnimation[]>(0x400)};
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    MapPlot plots[13]{};
};

template <typename C, typename R>
int32_t run_feature(
    FeatureWorld& w,
    const C& c,
    int32_t (*routine)(
        const MapPlot*, const KingdomsGame&, const KingdomsFeature*, const FeatureAnimation*
    ),
    R
) {
    const uint16_t features[13] = {
        c.plots_p0_feature,
        c.plots_p1_feature,
        c.plots_p2_feature,
        c.plots_p3_feature,
        c.plots_p4_feature,
        c.plots_p5_feature,
        c.plots_p6_feature,
        c.plots_p7_feature,
        c.plots_p8_feature,
        c.plots_p9_feature,
        c.plots_p10_feature,
        c.plots_p11_feature,
        c.plots_p12_feature
    };
    const uint16_t backs[13] = {
        c.plots_p0_back,
        c.plots_p1_back,
        c.plots_p2_back,
        c.plots_p3_back,
        c.plots_p4_back,
        c.plots_p5_back,
        c.plots_p6_back,
        c.plots_p7_back,
        c.plots_p8_back,
        c.plots_p9_back,
        c.plots_p10_back,
        c.plots_p11_back,
        c.plots_p12_back
    };
    const uint16_t marks[13] = {
        c.plots_p0_marks,
        c.plots_p1_marks,
        c.plots_p2_marks,
        c.plots_p3_marks,
        c.plots_p4_marks,
        c.plots_p5_marks,
        c.plots_p6_marks,
        c.plots_p7_marks,
        c.plots_p8_marks,
        c.plots_p9_marks,
        c.plots_p10_marks,
        c.plots_p11_marks,
        c.plots_p12_marks
    };
    for (int i = 0; i < 13; ++i) {
        w.plots[i] = MapPlot{};
        w.plots[i].feature = features[i];
        w.plots[i].back_z = static_cast<uint8_t>(backs[i]);
        w.plots[i].back_x = static_cast<uint8_t>(backs[i] >> 8);
        w.plots[i].marks = marks[i];
    }
    // The case placed the one definition and the one animation the routine reads
    // at the start of their buffers; the tables' bases say which index each is.
    const auto table_base = [](const R& r) {
        return r.buffer == -1 ? static_cast<uint32_t>(r.offset)
                              : feature_place(r.buffer) + static_cast<uint32_t>(r.offset);
    };
    const uint32_t def_index = (feature_place(1) - table_base(c.game_feature_defs)) / 0x140u;
    const uint32_t anim_index = (feature_place(2) - table_base(c.game_anims)) / 0x60u;
    OA_CHECK(def_index < 0x10000u && anim_index < 0x400u);
    w.defs[def_index % 0x10000u].flags = c.feature_defs_flags;
    w.anims[anim_index % 0x400u].allow = c.anims_allow;
    w.game->map_tiles_x = static_cast<decltype(w.game->map_tiles_x)>(c.game_tiles_x);
    w.game->feature_def_count = c.game_feature_count;
    const MapPlot* plot = c.plot.buffer == -1 ? nullptr : &w.plots[12];
    const int32_t got = routine(plot, *w.game, w.defs.get(), w.anims.get());
    w.defs[def_index % 0x10000u].flags = 0;
    w.anims[anim_index % 0x400u].allow = 0;
    return got;
}

void check_features() {
    FeatureWorld w;
    int failed = 0;
    for (const auto& c : feature_low_byte_mark_cases) {
        const int32_t got = run_feature(w, c, orders::feature_low_byte_mark, c.plot);
        failed += got != c.result ? 1 : 0;
        OA_CHECK(got == c.result);
    }
    for (const auto& c : feature_wide_mark_cases) {
        const int32_t got = run_feature(w, c, orders::feature_wide_mark, c.plot);
        failed += got != c.result ? 1 : 0;
        OA_CHECK(got == c.result);
    }
    for (const auto& c : feature_flight_mark_cases) {
        const int32_t got = run_feature(w, c, orders::feature_flight_mark, c.plot);
        failed += got != c.result ? 1 : 0;
        OA_CHECK(got == c.result);
    }
    std::printf("feature cases differing: %d\n", failed);
}

// clang-format on

namespace bank = oa::data::save_bank;

// clang-format off
enum StoreOrderBuffer : int8_t { store_order_order, store_order_units, store_order_bank, store_order_key, store_order_script_text, store_order_type, store_order_goal };

struct StoreOrderCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref actor{};
    oa::test::Ref account{};
    oa::test::Ref blob{};
    uint8_t order_kind{};
    oa::test::Ref order_owner{};
    oa::test::Ref order_target{};
    uint32_t order_type{};
    uint32_t order_flags{};
    oa::test::Ref order_goal{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_tick{};
    uint32_t order_tail{};
    uint32_t order_pos_x{};
    uint32_t order_pos_y{};
    uint32_t order_pos_z{};
    uint32_t order_mark{};
    uint32_t order_carried_pair{};
    uint32_t order_span_a{};
    uint32_t order_span_b{};
    uint32_t order_span_c{};
    uint32_t order_span_d{};
    uint32_t order_span_e{};
    uint32_t order_span_f{};
    uint32_t order_extra{};
    uint32_t order_limit{};
    uint16_t units_slot{};
    uint32_t units_flags{};
    uint16_t units_other{};
    uint32_t units_second{};
    oa::test::Ref type_text{};
    uint32_t result{};
    /// Index into store_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StoreOrderCalled : uint8_t { store_order_calls_open, store_order_calls_seek, store_order_calls_format, store_order_calls_script, store_order_calls_append, store_order_calls_set, store_order_calls_unit_type, store_order_calls_save_goal, store_order_calls_save_circle, store_order_calls_save_ring, store_order_calls_save_rect, store_order_calls_save_flight };

inline const auto& store_order_cases = reference_file.cases<StoreOrderCase, 20>("store_order");
inline const auto& store_order_calls = reference_file.calls<StoreOrderCalled, 4, 156>("store_order");

// Keys and script labels supplied to the saved order cases, and the bytes written.
struct OrderImage {
    const char* key{};
    const char* label{};
    uint8_t bytes[82]{};
};
constexpr OrderImage order_images[] = {
    {"u0001m0000", "Move", {1, 0, 2, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "BuildingBuild", {1, 0, 2, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "VTOL_MobileBuild", {1, 0, 2, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "MobileBuild", {1, 0, 2, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "mobilebuild", {1, 0, 2, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk", "Move", {1, 0, 2, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk", "Move", {}},
    {"u0001m0000", "Move", {}},
    {"u0001m0000", "Move", {}},
    {"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "Move", {}},
    {"u0001m0000", "Move", {1, 0, 1, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "Move", {1, 0, 2, 0, 3, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "Move", {0, 0, 2, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk", "Move", {1, 0, 2, 0, 3, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "Move", {1, 0, 2, 0, 4, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "Move", {1, 0, 2, 0, 5, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "Move", {1, 0, 2, 0, 6, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
    {"u0001m0000", "Move", {1, 0, 2, 0, 2, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}},
};

// clang-format on

void check_saved_orders() {
    static_assert(std::size(order_images) == oa::test::row_count<decltype(store_order_cases)>);
    for (std::size_t i = 0; i < std::size(order_images); ++i) {
        const auto& sample = store_order_cases[i];
        const auto& image = order_images[i];
        auto game = std::make_unique<KingdomsGame>();
        game->unit_array_begin = 1;
        game->unit_def_count = 4;
        KingdomsUnit units[3]{};
        units[1].slot_index = sample.units_slot;
        units[1].flags = sample.units_flags;
        units[2].slot_index = sample.units_other;
        units[2].flags = sample.units_second;
        KingdomsUnitDef defs[4]{};
        std::memcpy(defs[3].unitname, "Scout", 6);
        uint8_t storage[56]{};
        uint8_t used = 1;
        orders::GoalStore goals{storage, &used, 1};
        orders::OrderQueueEnv env{};
        env.game = game.get();
        env.units = units;
        env.unit_count = 3;
        env.unit_defs = defs;
        env.goals = &goals;
        const char* label = image.label;
        env.hooks.context = &label;
        env.hooks.script_name = [](void* context, uint8_t kind) {
            OA_CHECK(kind == 4);
            return *static_cast<const char**>(context);
        };
        KingdomsOrder order{};
        order.bound = static_cast<uint32_t>(sample.order_owner.offset + 1);
        if (sample.order_target.buffer >= 0)
            order.target = static_cast<uint32_t>(sample.order_target.offset + 1);
        order.kind = sample.order_kind;
        order.state = sample.order_state;
        order.pieces = sample.order_pieces;
        order.wake_tick = sample.order_tick;
        order.pos_x = static_cast<int32_t>(sample.order_pos_x);
        order.pos_y = static_cast<int32_t>(sample.order_pos_y);
        order.pos_z = static_cast<int32_t>(sample.order_pos_z);
        order.mark_x = static_cast<int16_t>(sample.order_mark);
        order.mark_z = static_cast<int16_t>(sample.order_mark >> 16);
        order.carried_pair = sample.order_carried_pair;
        order.span_a = static_cast<int32_t>(sample.order_span_a);
        order.span_b = static_cast<int32_t>(sample.order_span_b);
        order.span_c = static_cast<int32_t>(sample.order_span_c);
        order.span_d = static_cast<int32_t>(sample.order_span_d);
        order.span_e = static_cast<int32_t>(sample.order_span_e);
        order.span_f = static_cast<int32_t>(sample.order_span_f);
        order.count = static_cast<int32_t>(sample.order_type);
        order.extra = static_cast<int32_t>(sample.order_extra);
        order.limit = static_cast<int32_t>(sample.order_limit);
        order.marks = sample.order_flags;
        order.tail_a = sample.order_tail;
        bool build = false;
        int32_t goal_bytes = 0;
        for (uint32_t j = 0; j < sample.call_count; ++j) {
            const auto& call = store_order_calls[sample.first_call + j];
            if (call.called == store_order_calls_unit_type) {
                build = true;
                OA_CHECK(call.arguments[1].offset == 3);
            }
        }
        if (sample.order_goal.buffer >= 0) {
            order.tail_b = 1;
            const auto last = store_order_calls[sample.first_call + sample.call_count - 1].called;
            orders::OrderTarget::Owner owner{};
            switch (last) {
            case store_order_calls_save_goal:
                owner.kind = 3;
                goal_bytes = 42;
                break;
            case store_order_calls_save_circle:
                owner.kind = 5;
                goal_bytes = 16;
                break;
            case store_order_calls_save_ring:
                owner.kind = 6;
                goal_bytes = 20;
                break;
            case store_order_calls_save_rect:
                owner.kind = 4;
                goal_bytes = 20;
                break;
            case store_order_calls_save_flight:
                owner.kind = 2;
                goal_bytes = 54;
                break;
            default:
                OA_CHECK(false);
                break;
            }
            std::memcpy(storage, &owner, sizeof owner);
        }
        bank::Bank account{};
        OA_CHECK(bank::bank_reset(&account));
        bank::bank_open_account(&account, "Units");
        auto& actor = units[sample.actor.offset / 312];
        const auto written = orders::sim_lookup_build_script(
            order,
            actor,
            sample.account.buffer < 0 ? nullptr : &account,
            sample.blob.buffer < 0 ? nullptr : image.key,
            env
        );
        OA_CHECK(written == static_cast<int32_t>(sample.result));
        const auto& section = account.accounts->items[0];
        if (sample.result) {
            OA_CHECK(section.blob_count == (goal_bytes ? 2 : 1));
            OA_CHECK(section.field_count == (build ? 2 : 1));
            OA_CHECK(bank::bank_open_blob_name(&account, image.key));
            OA_CHECK(bank::bank_blob_size(&account) == 82);
            bank::bank_blob_seek(&account, 0);
            uint8_t payload[82]{};
            OA_CHECK(bank::bank_blob_read(&account, payload, 82) == 82);
            OA_CHECK(std::memcmp(payload, image.bytes, 82) == 0);
            char key[64]{};
            std::snprintf(key, sizeof key, "%s_name", image.key);
            OA_CHECK(std::strcmp(bank::bank_get_text(&account, key, ""), label) == 0);
            if (build)
                OA_CHECK(
                    std::strcmp(bank::bank_get_text(&account, "UTYPENAME   3", ""), "Scout") == 0
                );
            if (goal_bytes) {
                std::snprintf(key, sizeof key, "%sg", image.key);
                OA_CHECK(bank::bank_open_blob_name(&account, key));
                OA_CHECK(bank::bank_blob_size(&account) == goal_bytes);
            }
        } else {
            OA_CHECK(section.blob_count == 0 && section.field_count == 0);
        }
        bank::bank_destroy(&account);
    }
}

// clang-format off
enum RestoreOrderBuffer : int8_t { restore_order_order, restore_order_units, restore_order_bank, restore_order_key, restore_order_script_text, restore_order_type, restore_order_game, restore_order_goal };

struct RestoreOrderCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref actor{};
    oa::test::Ref account{};
    oa::test::Ref blob{};
    uint8_t order_kind{};
    oa::test::Ref order_owner{};
    oa::test::Ref order_target{};
    uint32_t order_type{};
    uint32_t order_flags{};
    oa::test::Ref order_goal{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_tick{};
    uint32_t order_tail{};
    uint32_t order_pos_x{};
    uint32_t order_pos_y{};
    uint32_t order_pos_z{};
    uint32_t order_mark{};
    uint32_t order_carried_pair{};
    uint32_t order_span_a{};
    uint32_t order_span_b{};
    uint32_t order_span_c{};
    uint32_t order_span_d{};
    uint32_t order_span_e{};
    uint32_t order_span_f{};
    uint32_t order_extra{};
    uint32_t order_limit{};
    uint32_t order_opened{};
    uint16_t units_slot{};
    uint32_t units_flags{};
    uint16_t units_other{};
    uint32_t units_second{};
    oa::test::Ref type_text{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    oa::test::Ref result{};
    /// Index into restore_order_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into restore_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RestoreOrderCalled : uint8_t { restore_order_calls_open, restore_order_calls_seek, restore_order_calls_format, restore_order_calls_script, restore_order_calls_read, restore_order_calls_name_text, restore_order_calls_identify, restore_order_calls_resolve, restore_order_calls_lookup, restore_order_calls_allocate, restore_order_calls_goal2, restore_order_calls_goal3, restore_order_calls_goal4, restore_order_calls_goal5, restore_order_calls_goal6 };
using RestoreOrderCall = oa::test::Call<RestoreOrderCalled, 4>;

inline const auto& restore_order_cases = reference_file.cases<RestoreOrderCase, 28>("restore_order");
inline const auto& restore_order_changes = reference_file.changes<1643>("restore_order");
inline const auto& restore_order_calls = reference_file.calls<RestoreOrderCalled, 4, 251>("restore_order");

// Recorded inputs and resulting fields. Match unit tokens start at one.
struct LoadImage {
    OrderImage input{};
    uint8_t script{};
    uint32_t owner{};
    uint32_t target{};
    uint32_t goal{};
    uint32_t goal_tag{};
};
constexpr LoadImage load_images[]{
    {{"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 0, 0},
    {{"u0001m0000", "MobileBuild", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 0, 0},
    {{"u0001m0000", "BuildingBuild", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 0, 0},
    {{"u0001m0000", "VTOL_MobileBuild", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 0, 0},
    {{"u0001m0000", "mobilebuild", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 0, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 0, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 0, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 2, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 2, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 625, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 1, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 2, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 1, 2},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 3, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 1, 3},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 4, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 1, 5},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 5, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 1, 6},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 6, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 1, 4},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 7, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 0, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 0, 0, 0, 0},
    {{"kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 0, 0},
    {{"kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 0, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 0, 0, 0, 0},
    {{"u0001m0000", "Move", {0, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 0, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 0, 0, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 2, 0, 4, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 625, 1, 5},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 0, 0, 0, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 0, 0, 0, 0},
    {{"u0001m0000", "Move", {1, 0, 2, 0, 2, 0, 0, 0, 4, 69, 18, 34, 68, 136, 19, 34, 68, 136, 21, 34, 68, 136, 22, 34, 68, 136, 23, 34, 68, 136, 24, 34, 68, 136, 25, 34, 68, 136, 26, 34, 68, 136, 27, 34, 68, 136, 28, 34, 68, 136, 29, 34, 68, 136, 30, 34, 68, 136, 31, 34, 68, 136, 3, 0, 84, 118, 32, 34, 68, 136, 33, 34, 68, 136, 0, 4, 2, 0, 20, 34, 68, 136}}, 10, 313, 625, 1, 2},
};
// clang-format on

void check_restored_orders() {
    static_assert(oa::test::row_count<decltype(restore_order_cases)> == std::size(load_images));
    for (std::size_t i = 0; i < std::size(load_images); ++i) {
        const auto& sample = restore_order_cases[i];
        const auto& saved = load_images[i];
        auto game = std::make_unique<KingdomsGame>();
        game->unit_array_begin = 1;
        game->unit_array_end = static_cast<uint32_t>(sample.game_last.offset + 1);
        game->sim_tick = sample.game_tick;
        game->unit_def_count = 3;
        KingdomsUnit units[3]{};
        units[1].slot_index = sample.units_slot;
        units[1].flags = sample.units_flags;
        units[2].slot_index = sample.units_other;
        units[2].flags = sample.units_second;
        KingdomsUnitDef defs[3]{};
        defs[2].id = 2;
        std::memcpy(defs[2].unitname, "Scout", 6);
        KingdomsOrder nodes[2]{};
        uint8_t occupied[]{0, 1};
        orders::OrderStore pool{nodes, occupied, 2};
        uint8_t storage[56]{};
        uint8_t used{};
        orders::GoalStore goals{storage, &used, 1};
        orders::OrderQueueEnv env{};
        env.game = game.get();
        env.units = units;
        env.unit_count = 3;
        env.orders = &pool;
        env.goals = &goals;
        env.unit_defs = defs;

        // A flying goal and its order can watch the same unit. The goal links
        // ahead of the order and must leave it in place when detached.
        const bool follow = saved.goal_tag == 2 && saved.target != 0;

        struct Binding {
            KingdomsUnit* units{};
            const LoadImage& saved;
            const RestoreOrderCall* lookup{};
            bool follow{};
            int calls{};
        } binding{units, saved, nullptr, follow};

        uint32_t size = 82;
        bool named = true;
        for (uint32_t j = 0; j < sample.call_count; ++j) {
            const auto& call = restore_order_calls[sample.first_call + j];
            if (call.called == restore_order_calls_resolve)
                binding.lookup = &call;
            if (call.called == restore_order_calls_read)
                size = static_cast<uint32_t>(call.result.offset);
            if (call.called == restore_order_calls_name_text)
                named = call.result.buffer >= 0;
        }
        env.hooks.context = &binding;
        env.hooks.saved_unit = [](void* context, uint32_t word, bank::Bank&) -> KingdomsUnit* {
            auto& active = *static_cast<Binding*>(context);
            ++active.calls;
            if (active.follow && active.calls > 1) {
                if (active.calls == 2) {
                    OA_CHECK(word == 1);
                    return &active.units[1];
                }
                OA_CHECK(active.calls == 3);
                OA_CHECK(word == 0x00cd0002u);
                return &active.units[2];
            }
            OA_CHECK(active.lookup != nullptr);
            if (!active.lookup)
                return nullptr;
            OA_CHECK(word == active.lookup->arguments[0].offset);
            auto ref = active.lookup->result;
            return ref.buffer < 0 ? nullptr : &active.units[ref.offset / 312];
        };
        env.hooks.kind_for_name = [](void* context, const char* label) {
            const auto& value = static_cast<Binding*>(context)->saved;
            OA_CHECK(std::strcmp(label, value.input.label) == 0);
            return value.script;
        };
        env.hooks.script_name = [](void* context, uint8_t kind) {
            OA_CHECK(kind == 10);
            return static_cast<Binding*>(context)->saved.input.label;
        };
        bank::Bank account{};
        OA_CHECK(bank::bank_reset(&account));
        bank::bank_open_account(&account, "Units");
        const auto& input = saved.input;
        (void)bank::bank_open_blob_name(&account, input.key);
        OA_CHECK(bank::bank_blob_write(&account, input.bytes, size) == size);
        if (named) {
            char key[64]{};
            std::snprintf(key, sizeof key, "%s_name", input.key);
            OA_CHECK(bank::bank_set_text(&account, key, input.label));
        }
        OA_CHECK(bank::bank_set_text(&account, "UTYPENAME   3", "sCoUt"));
        if (follow) {
            oa::kingdoms::sim::movement::AirborneGoalRecord flight{};
            flight.held_slot = 1;
            flight.bound_slot = 2;
            flight.flags = 0x00cd;
            (void)bank::bank_open_blob_name(&account, "u0001m0000g");
            OA_CHECK(bank::bank_blob_write(&account, &flight, sizeof flight) == sizeof flight);
        }
        auto* actor = sample.actor.buffer < 0 ? nullptr : &units[sample.actor.offset / 312];
        const auto& node = orders::sim_parse_build_script(
            nodes[1],
            actor,
            sample.account.buffer < 0 ? nullptr : &account,
            sample.blob.buffer < 0 ? nullptr : input.key,
            env
        );
        OA_CHECK(&node == &nodes[1]);
        OA_CHECK(binding.calls == (follow ? 3 : binding.lookup ? 1 : 0));
        OA_CHECK(node.self == 1);
        OA_CHECK(node.bound == saved.owner);
        OA_CHECK(node.target == saved.target);
        OA_CHECK(node.tail_b == saved.goal);
        OA_CHECK(used == saved.goal);
        if (node.tail_b) {
            const auto owner = goals.read<orders::OrderTarget::Owner>(node.tail_b);
            OA_CHECK(owner.order == 1);
            OA_CHECK(owner.kind == saved.goal_tag);
            if (follow) {
                const auto goal = goals.read<oa::kingdoms::sim::movement::VtolGoal>(node.tail_b);
                OA_CHECK(goal.unit == saved.owner);
                OA_CHECK(goal.target == saved.target);
                OA_CHECK(goal.flags == 0x00cd);
                OA_CHECK(units[2].callback_list == 0x80000001u);
                orders::unlink_flying_goal(env, node.tail_b);
                OA_CHECK(units[2].callback_list == 1);
                OA_CHECK(node.target == saved.target);
            }
        }
        // The order starts empty in these cases. Reassemble its recorded changes,
        // checking scalar fields separately from the live reference tokens above.
        uint8_t bytes[sizeof(KingdomsOrder)]{};
        for (uint32_t j = 0; j < sample.change_count; ++j) {
            const auto& change = restore_order_changes[sample.first_change + j];
            if (change.buffer == restore_order_order) {
                OA_CHECK(change.offset < sizeof bytes);
                if (change.offset < sizeof bytes)
                    bytes[change.offset] = change.value;
            }
        }
        using oa::base::bytes::load_le16;
        using oa::base::bytes::load_le32;
        OA_CHECK(static_cast<uint8_t>(node.kind) == bytes[offsetof(KingdomsOrder, kind)]);
        OA_CHECK(static_cast<uint8_t>(node.state) == bytes[offsetof(KingdomsOrder, state)]);
        OA_CHECK(
            static_cast<uint32_t>(node.pieces) == load_le32(bytes + offsetof(KingdomsOrder, pieces))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.wake_tick) ==
            load_le32(bytes + offsetof(KingdomsOrder, wake_tick))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.pos_x) == load_le32(bytes + offsetof(KingdomsOrder, pos_x))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.pos_y) == load_le32(bytes + offsetof(KingdomsOrder, pos_y))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.pos_z) == load_le32(bytes + offsetof(KingdomsOrder, pos_z))
        );
        OA_CHECK(
            static_cast<uint16_t>(node.mark_x) == load_le16(bytes + offsetof(KingdomsOrder, mark_x))
        );
        OA_CHECK(
            static_cast<uint16_t>(node.mark_z) == load_le16(bytes + offsetof(KingdomsOrder, mark_z))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.carried_pair) ==
            load_le32(bytes + offsetof(KingdomsOrder, carried_pair))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.span_a) == load_le32(bytes + offsetof(KingdomsOrder, span_a))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.span_b) == load_le32(bytes + offsetof(KingdomsOrder, span_b))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.span_c) == load_le32(bytes + offsetof(KingdomsOrder, span_c))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.span_d) == load_le32(bytes + offsetof(KingdomsOrder, span_d))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.span_e) == load_le32(bytes + offsetof(KingdomsOrder, span_e))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.span_f) == load_le32(bytes + offsetof(KingdomsOrder, span_f))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.count) == load_le32(bytes + offsetof(KingdomsOrder, count))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.extra) == load_le32(bytes + offsetof(KingdomsOrder, extra))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.limit) == load_le32(bytes + offsetof(KingdomsOrder, limit))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.marks) == load_le32(bytes + offsetof(KingdomsOrder, marks))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.opened_tick) ==
            load_le32(bytes + offsetof(KingdomsOrder, opened_tick))
        );
        OA_CHECK(
            static_cast<uint32_t>(node.tail_a) == load_le32(bytes + offsetof(KingdomsOrder, tail_a))
        );
        bank::bank_destroy(&account);
    }
}

void check_layout() {
    OA_CHECK(sizeof(KingdomsOrder) == 0x72);
    OA_CHECK(offsetof(KingdomsOrder, kind) == 0x4);
    OA_CHECK(offsetof(KingdomsOrder, wake_tick) == 0xa);
    OA_CHECK(offsetof(KingdomsOrder, bound) == 0xe);
    OA_CHECK(offsetof(KingdomsOrder, target) == 0x16);
    OA_CHECK(offsetof(KingdomsOrder, link_next) == 0x1a);
    OA_CHECK(offsetof(KingdomsOrder, self) == 0x1e);
    OA_CHECK(offsetof(KingdomsOrder, pos_x) == 0x22);
    OA_CHECK(offsetof(KingdomsOrder, mark_x) == 0x2e);
    OA_CHECK(offsetof(KingdomsOrder, span_a) == 0x36);
    OA_CHECK(offsetof(KingdomsOrder, count) == 0x4e);
    OA_CHECK(offsetof(KingdomsOrder, marks) == 0x5a);
    OA_CHECK(offsetof(KingdomsOrder, next) == 0x66);
    OA_CHECK(offsetof(KingdomsOrder, tail_b) == 0x6e);
    OA_CHECK(sizeof(ScriptKind) == 0x19);
    OA_CHECK(offsetof(ScriptKind, handler) == 0x4);
    OA_CHECK(offsetof(ScriptKind, marks) == 0x11);
    OA_CHECK(sizeof(SavedOrder) == 0x52);
    OA_CHECK(offsetof(SavedOrder, kind) == 0x8);
    OA_CHECK(offsetof(SavedOrder, tail_a) == 0x4e);
    OA_CHECK(orders::goal_slot_bytes == 0x38);
}

/// Orders made and destroyed, many more than the store holds, reuse its slots.
void check_store_reuse() {
    World w;
    g_world = &w;
    Image image{};
    load(w, order_queue_at_head_cases[0], image, 2);
    w.players[0].occupied = 1;
    w.players[0].status = 1;
    w.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    w.units[0].node_list = 0;
    w.units[0].flagged_node_list = 0;
    w.units[0].activity = 0;
    w.units[0].script_bits = 0;
    w.kinds[1].marks = 0;
    for (int s = 1; s < slot_count; ++s) {
        w.in_use[s] = 0;
    }
    w.store.capacity = 4;
    w.store.cursor = 0;
    const int32_t at[3] = {1, 2, 3};
    for (int round = 0; round < 40; ++round) {
        orders::order_issue_built(
            1, 1, w.units[0], nullptr, at, 0, 0, 1, 0, nullptr, nullptr, w.env
        );
        OA_CHECK(w.units[0].node_list != 0);
        KingdomsOrder& queued = w.orders[w.units[0].node_list];
        orders::order_unlink_and_destroy(w.units[0], queued, w.env);
        w.log_count = 0;
    }
    int live = 0;
    for (int s = 0; s < slot_count; ++s) {
        live += w.in_use[s];
    }
    OA_CHECK(live == 0);
    OA_CHECK(w.units[0].node_list == 0);
}

World& fresh_world() {
    static World w;
    g_world = &w;
    Image image{};
    load(w, order_queue_at_head_cases[0], image, 2);
    return w;
}

/// A player who queues without end fills the store. The newest order is refused, the queue keeps
/// what it has, and an order a unit gives itself still finds a slot.
void check_full_store() {
    constexpr uint32_t ordinary = 100, spare = 4000, kept = 50;
    constexpr uint32_t capacity = ordinary + spare;
    static KingdomsOrder rows[capacity]{};
    static uint8_t used[capacity]{};
    orders::OrderStore store{rows, used, capacity, 0, spare, kept};
    // Slot zero is never handed out. The ordinary slots go first, in order.
    uint32_t queued = 0;
    for (; orders::order_store_has_room(store); ++queued)
        OA_CHECK(&orders::order_store_take(&store) == &rows[queued + 1]);
    OA_CHECK(queued == capacity - 1 - kept);
    for (uint32_t own = 0; own < kept; ++own)
        OA_CHECK(used[&orders::order_store_take(&store) - rows] == 1);
    OA_CHECK(!orders::order_store_has_room(store));
    // A finished order gives its slot back, and a freed ordinary slot goes before a spare one.
    for (uint32_t slot = 5; slot < 5 + kept + 1; ++slot)
        used[slot] = 0;
    OA_CHECK(orders::order_store_has_room(store));
    OA_CHECK(&orders::order_store_take(&store) - rows < ordinary);

    World& w = fresh_world();
    w.store.capacity = 2;
    w.in_use[1] = 1;
    const auto head = w.units[0].node_list;
    for (int32_t queue_mode : {0, 1})
        orders::order_issue_built(
            1, 1, w.units[0], nullptr, nullptr, 0, 0, queue_mode, 0, nullptr, nullptr, w.env
        );
    OA_CHECK(w.units[0].node_list == head && w.in_use[1] == 1);
}

void end_unset_script() {
    World& w = fresh_world();
    w.env.hooks.script_at = nullptr;
    w.in_use[3] = 1;
    orders::order_construct(w.orders[3], 1, nullptr, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, w.env);
}

void end_full_orders() {
    World& w = fresh_world();
    w.store.capacity = 2;
    w.in_use[1] = 1;
    (void)orders::order_store_take(w.env);
}

void end_full_goals() {
    World& w = fresh_world();
    w.goals.slot_count = 1;
    w.goal_in_use[0] = 1;
    w.orders[1].bound = places.at[b_units];
    w.defs[(w.units[0].def - places.at[b_defs]) / def_bytes].trait_flags = 0;
    const int32_t at[3] = {1, 2, 3};
    orders::order_attach_circle(w.orders[1], at, 1, w.env);
}

void end_bad_goal_token() {
    World& w = fresh_world();
    orders::goal_store_release(w.goals, 3);
}

void end_missing_seat() {
    World& w = fresh_world();
    w.env.hooks.player_from_ref = [](void*, oa_ref32) -> KingdomsPlayer* { return nullptr; };
    orders::order_insert_in_queue(w.units[0], &w.orders[1], nullptr, w.env);
}

void end_pickup_target() {
    World& w = fresh_world();
    w.names[0] = 5;
    w.units[0].node_list = 0;
    orders::sim_issue_pickup(5, 0, 1, w.units[0], nullptr, nullptr, 0, 0, 0, 0, w.env);
}

/// A queue owner that accepts orders: its seat is taken and in play, and it is
/// alive and not held.
World& accepting_world() {
    World& w = fresh_world();
    w.players[0].occupied = 1;
    w.players[0].status = 1;
    w.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    w.units[0].node_list = 0;
    w.units[0].flagged_node_list = 0;
    for (int s = 0; s < slot_count; ++s) {
        w.orders[s] = KingdomsOrder{};
    }
    return w;
}

void end_no_activity_table() {
    World& w = accepting_world();
    w.env.activity_hooks = nullptr;
    w.units[0].node_list = 2;
    w.units[0].activity = 8;
    w.orders[2].kind = 1;
    w.orders[1].kind = 1;
    orders::order_insert_in_queue(w.units[0], &w.orders[1], &w.orders[2], w.env);
}

void end_list_past_store() {
    World& w = accepting_world();
    w.store.capacity = 5;
    w.units[0].node_list = 5;
    w.orders[1].kind = 1;
    orders::order_insert_in_queue(w.units[0], &w.orders[1], nullptr, w.env);
}

void end_store_without_orders() {
    World& w = accepting_world();
    w.store.orders = nullptr;
    orders::order_issue_built(
        1, 1, w.units[0], nullptr, nullptr, 0, 0, 1, 0, nullptr, nullptr, w.env
    );
}

void end_free_slot_zero() {
    World& w = accepting_world();
    w.in_use[0] = 1;
    orders::order_queue_at_head(w.units[0], &w.orders[0], w.env);
}

void end_free_past_capacity() {
    World& w = accepting_world();
    w.store.capacity = 5;
    w.in_use[5] = 1;
    orders::order_queue_at_head(w.units[0], &w.orders[5], w.env);
}

void end_goal_store_without_bytes() {
    World& w = fresh_world();
    w.goals.bytes = nullptr;
    w.orders[1].bound = places.at[b_units];
    w.defs[(w.units[0].def - places.at[b_defs]) / def_bytes].trait_flags = 0;
    const int32_t at[3] = {1, 2, 3};
    orders::order_attach_circle(w.orders[1], at, 1, w.env);
}

void end_goal_token_zero() {
    World& w = fresh_world();
    orders::goal_store_release(w.goals, 0);
}

/// A store whose only free slot is the one it handed out last gives that slot.
void check_last_free_slot() {
    World w;
    g_world = &w;
    Image image{};
    load(w, order_queue_at_head_cases[0], image, 2);
    w.players[0].occupied = 1;
    w.players[0].status = 1;
    w.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    w.units[0].node_list = 0;
    w.units[0].flagged_node_list = 0;
    w.kinds[1].marks = 0;
    w.store.capacity = 4;
    w.store.cursor = 2;
    w.in_use[1] = 1;
    w.in_use[2] = 0;
    w.in_use[3] = 1;
    orders::order_issue_built(
        1, 1, w.units[0], nullptr, nullptr, 0, 0, 1, 0, nullptr, nullptr, w.env
    );
    OA_CHECK(w.in_use[2] == 1);
    OA_CHECK(w.units[0].node_list == 2);
    w.goals.cursor = 1;
    w.goal_in_use[0] = 1;
    w.goal_in_use[1] = 0;
    w.goal_in_use[2] = 1;
    w.goal_in_use[3] = 1;
    w.orders[2].bound = places.at[b_units];
    w.defs[(w.units[0].def - places.at[b_defs]) / def_bytes].trait_flags = 0;
    const int32_t at[3] = {1, 2, 3};
    w.log_count = 0;
    orders::order_attach_circle(w.orders[2], at, 1, w.env);
    OA_CHECK(w.goal_in_use[1] == 1);
    OA_CHECK(w.log_count == 2 && w.log[1].called == c_replace);
    OA_CHECK(w.log[1].arguments[1] == (Ref{b_goals, orders::goal_slot_bytes}));
}

/// The last goal slot is given back like any other.
void check_goal_release() {
    World w;
    g_world = &w;
    Image image{};
    load(w, order_queue_at_head_cases[0], image, 2);
    w.goal_in_use[3] = 1;
    orders::goal_store_release(w.goals, 4);
    OA_CHECK(w.goal_in_use[3] == 0);
}

// clang-format off
enum ClearCallbacksBuffer : int8_t { clear_callbacks_actor, clear_callbacks_node };

struct ClearCallbacksCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref actor_head{};
    /// Index into clear_callbacks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into clear_callbacks_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClearCallbacksCalled : uint8_t { clear_callbacks_calls_notify };

inline const auto& clear_callbacks_cases = reference_file.cases<ClearCallbacksCase, 2>("clear_callbacks");
inline const auto& clear_callbacks_changes = reference_file.changes<2>("clear_callbacks");
inline const auto& clear_callbacks_calls = reference_file.calls<ClearCallbacksCalled, 1, 1>("clear_callbacks");

// clang-format on

// clang-format off
enum WorkerTargetBuffer : int8_t { worker_target_builder, worker_target_head, worker_target_extra, worker_target_other };

struct WorkerTargetCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref builder_first{};
    oa::test::Ref head_target{};
    oa::test::Ref head_next{};
    oa::test::Ref extra_target{};
    oa::test::Ref result{};
};

inline const auto& worker_target_cases = reference_file.cases<WorkerTargetCase, 7>("worker_target");

enum OrderEventBuffer : int8_t { order_event_order };

struct OrderEventCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t event{};
    uint32_t order_marks{};
    /// Index into order_event_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& order_event_cases = reference_file.cases<OrderEventCase, 7>("order_event");
inline const auto& order_event_changes = reference_file.changes<6>("order_event");

// clang-format on

// clang-format off
enum ClearBuildingBuffer : int8_t { clear_building_builder, clear_building_order };

struct ClearBuildingCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref piece{};
    uint32_t order_marks{};
    /// Index into clear_building_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_building_cases = reference_file.cases<ClearBuildingCase, 8>("clear_building");
inline const auto& clear_building_changes = reference_file.changes<4>("clear_building");

// clang-format on

void check_building_marks() {
    for (const auto& row : clear_building_cases) {
        KingdomsOrder order{};
        order.marks = row.order_marks;
        auto expected = order;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = clear_building_changes[row.first_change + i];
            OA_CHECK(change.buffer == clear_building_order);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        orders::sim_clear_building(order);
        OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
    }
}

void check_worker_targets() {
    static KingdomsGame game{};
    game.unit_array_begin = 1;
    for (const auto& row : worker_target_cases) {
        KingdomsUnit units[2]{};
        orders::KingdomsOrder nodes[3]{};
        uint8_t usage[3]{};
        orders::OrderStore store{nodes, usage, 3};
        OrderQueueEnv queue{};
        queue.game = &game;
        queue.units = units;
        queue.unit_count = 2;
        queue.orders = &store;
        const auto target = [&](oa::test::Ref ref) -> uint32_t {
            if (ref.buffer == worker_target_builder)
                return game.unit_array_begin;
            if (ref.buffer == worker_target_other)
                return game.unit_array_begin + sizeof(KingdomsUnit);
            return 0;
        };
        units[0].node_list = row.builder_first.buffer == worker_target_head ? 1u : 0u;
        nodes[1].target = target(row.head_target);
        nodes[1].next = row.head_next.buffer == worker_target_extra ? 2u : 0u;
        nodes[2].target = target(row.extra_target);
        const auto* worker = row.unit.buffer == worker_target_builder ? units : nullptr;
        const auto* expected = row.result.buffer == worker_target_other     ? &units[1]
                               : row.result.buffer == worker_target_builder ? &units[0]
                                                                            : nullptr;
        OA_CHECK(orders::sim_worker_target(queue, worker) == expected);
    }
}

void check_order_events() {
    for (const auto& row : order_event_cases) {
        orders::KingdomsOrder order{};
        order.tail_a = row.order_marks;
        auto expected = order;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = order_event_changes[row.first_change + i];
            OA_CHECK(change.buffer == order_event_order);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        orders::sim_or_child_flag(&order, row.event);
        OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
    }
}

void check_departure(const ClearCallbacksCase& row, oa_ref32 slot) {
    static KingdomsGame game{};
    game.unit_array_begin = 1;
    KingdomsUnit unit{};
    // The target word alternates between aligned and unaligned slots.
    alignas(uint32_t) orders::KingdomsOrder nodes[3]{};
    uint8_t usage[3]{};
    orders::OrderStore store{nodes, usage, 3};
    orders::OrderQueueEnv queue{};
    queue.game = &game;
    queue.units = &unit;
    queue.unit_count = 1;
    queue.orders = &store;
    if (row.actor_head.buffer == clear_callbacks_node) {
        unit.callback_list = slot;
        nodes[slot].target = game.unit_array_begin;
        nodes[slot].self = 1;
    }
    uint32_t notified{};
    queue.hooks.context = &notified;
    orders::sim_clear_unit_callbacks(queue, unit, [](void* data, oa_ref32 order, int32_t code) {
        OA_CHECK(code == 8 && order == 1);
        ++*static_cast<uint32_t*>(data);
    });
    OA_CHECK(notified == row.call_count);
    if (row.call_count)
        OA_CHECK(clear_callbacks_calls[row.first_call].arguments[0].buffer == clear_callbacks_node);
    OA_CHECK(!unit.callback_list && !nodes[slot].target);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& c = clear_callbacks_changes[row.first_change + i];
        OA_CHECK(c.buffer == clear_callbacks_actor);
        OA_CHECK(reinterpret_cast<const uint8_t*>(&unit)[c.offset] == c.value);
    }
}

// clang-format off
enum ReplaceGoalBuffer : int8_t { replace_goal_order, replace_goal_builder, replace_goal_block, replace_goal_path, replace_goal_previous, replace_goal_table };

struct ReplaceGoalCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t goal{};
    oa::test::Ref order_unit{};
    uint32_t order_flags{};
    oa::test::Ref order_prior{};
    oa::test::Ref builder_motion{};
    oa::test::Ref block_navigator{};
    oa::test::Ref path_methods{};
    oa::test::Ref previous_functions{};
    /// Index into replace_goal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into replace_goal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReplaceGoalCalled : uint8_t { replace_goal_calls_release, replace_goal_calls_set_goal };

inline const auto& replace_goal_cases = reference_file.cases<ReplaceGoalCase, 7>("replace_goal");
inline const auto& replace_goal_changes = reference_file.changes<11>("replace_goal");
inline const auto& replace_goal_calls = reference_file.calls<ReplaceGoalCalled, 2, 9>("replace_goal");

// clang-format on

// clang-format off
enum SimNotifyBoundObjectBuffer : int8_t { sim_notify_bound_object_order, sim_notify_bound_object_unit, sim_notify_bound_object_motion, sim_notify_bound_object_navigator, sim_notify_bound_object_goal };

struct SimNotifyBoundObjectCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref order_owner{};
    oa::test::Ref order_goal{};
    oa::test::Ref unit_motion{};
    oa::test::Ref motion_navigator{};
    /// Index into sim_notify_bound_object_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SimNotifyBoundObjectCalled : uint8_t { sim_notify_bound_object_calls_set_goal, sim_notify_bound_object_calls_bind_goal, sim_notify_bound_object_calls_set_flight };

inline const auto& sim_notify_bound_object_cases = reference_file.cases<SimNotifyBoundObjectCase, 6>("sim_notify_bound_object");
inline const auto& sim_notify_bound_object_calls = reference_file.calls<SimNotifyBoundObjectCalled, 2, 5>("sim_notify_bound_object");

// clang-format on

void check_saved_goal_activation() {
    for (const auto& row : sim_notify_bound_object_cases) {
        KingdomsGame game{};
        game.unit_array_begin = 37;
        KingdomsUnit unit{};
        unit.motion = row.unit_motion.buffer == sim_notify_bound_object_motion ? 5u : 0u;
        KingdomsOrder order{};
        if (row.order_owner.buffer == sim_notify_bound_object_unit)
            order.bound = game.unit_array_begin;
        if (row.order_goal.buffer == sim_notify_bound_object_goal)
            order.tail_b = 17;
        order.tail_a = 0xffffffffu;
        const auto before = order;

        struct Binding {
            uint32_t count{};
            oa_ref32 navigator{};
            uint32_t goal{};
        } observed;

        OrderQueueEnv env{};
        env.game = &game;
        env.units = &unit;
        env.unit_count = 1;
        env.hooks.context = &observed;
        env.hooks.navigator_of = [](void*, oa_ref32 motion) {
            OA_CHECK(motion == 5);
            return 11u;
        };
        env.hooks.bind_goal = [](void* context, oa_ref32 path, uint32_t goal) {
            auto& binding = *static_cast<Binding*>(context);
            ++binding.count;
            binding.navigator = path;
            binding.goal = goal;
        };
        orders::sim_notify_bound_object(order, env);
        OA_CHECK(std::memcmp(&order, &before, sizeof order) == 0);
        OA_CHECK(observed.count == row.call_count);
        if (row.call_count) {
            const auto& call = sim_notify_bound_object_calls[row.first_call];
            OA_CHECK(call.arguments[0].buffer == row.motion_navigator.buffer);
            OA_CHECK(call.arguments[1].buffer == row.order_goal.buffer);
            OA_CHECK(observed.navigator == 11);
            OA_CHECK(observed.goal == 17);
        }
    }
}

struct GoalEvents {
    uint32_t next{};
    uint32_t end{};
    oa_ref32 navigator{};

    void check(ReplaceGoalCalled call, int8_t object, uint32_t word) {
        OA_CHECK(next < end);
        if (next >= end)
            return;
        const auto& expected = replace_goal_calls[next++];
        OA_CHECK(expected.called == call);
        OA_CHECK(expected.arguments[0].buffer == object);
        OA_CHECK(expected.arguments[1].offset == word);
    }
};

void check_goal_changes() {
    for (const auto& row : replace_goal_cases) {
        KingdomsGame game{};
        game.unit_array_begin = 1;
        KingdomsUnit unit{};
        unit.motion = row.builder_motion.buffer == replace_goal_block ? 1u : 0u;
        KingdomsOrder order{};
        order.bound = game.unit_array_begin;
        order.tail_a = row.order_flags;
        const bool prior = row.order_prior.buffer == replace_goal_previous;
        order.tail_b = prior ? 1u : 0u;
        uint8_t used = static_cast<uint8_t>(order.tail_b);
        GoalStore store{nullptr, &used, 1};
        GoalEvents events{
            row.first_call,
            row.first_call + row.call_count,
            row.block_navigator.buffer == replace_goal_path ? 1u : 0u
        };
        OrderQueueEnv env{};
        env.game = &game;
        env.units = &unit;
        env.unit_count = 1;
        env.goals = &store;
        env.hooks.context = &events;
        env.hooks.navigator_of = [](void* context, oa_ref32 motion) {
            OA_CHECK(motion == 1);
            return static_cast<GoalEvents*>(context)->navigator;
        };
        env.hooks.bind_goal = [](void* context, oa_ref32 path, uint32_t goal) {
            OA_CHECK(path == 1);
            static_cast<GoalEvents*>(context)->check(
                replace_goal_calls_set_goal, replace_goal_path, goal
            );
        };
        env.hooks.release_goal = [](void* context, uint32_t goal, int32_t flag) {
            OA_CHECK(goal == 1);
            static_cast<GoalEvents*>(context)->check(
                replace_goal_calls_release, replace_goal_previous, static_cast<uint32_t>(flag)
            );
        };
        auto expected = order;
        // Normalize the previous object's pointer to its slot when retained.
        if (prior && row.call_count)
            expected.tail_b = 0;
        auto* bytes = reinterpret_cast<uint8_t*>(&expected);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& delta = replace_goal_changes[row.first_change + i];
            OA_CHECK(delta.buffer == replace_goal_order);
            bytes[delta.offset] = delta.value;
        }
        orders::sim_replace_bound_object(order, row.goal, env);
        OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
        OA_CHECK(events.next == events.end);
        OA_CHECK(used == (prior && !row.call_count));
    }
}

// clang-format off
enum MarkPathBuffer : int8_t { mark_path_goal, mark_path_order };

struct MarkPathCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t bits{};
    oa::test::Ref goal_child{};
    uint32_t order_marks{};
    /// Index into mark_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& mark_path_cases = reference_file.cases<MarkPathCase, 5>("mark_path");
inline const auto& mark_path_changes = reference_file.changes<6>("mark_path");

// clang-format on

void check_goal_marks() {
    for (const auto& row : mark_path_cases) {
        KingdomsOrder order{};
        order.tail_a = row.order_marks;
        auto expected = order;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& delta = mark_path_changes[row.first_change + i];
            OA_CHECK(delta.buffer == mark_path_order);
            reinterpret_cast<uint8_t*>(&expected)[delta.offset] = delta.value;
        }
        orders::sim_or_child_flag(
            row.goal_child.buffer == mark_path_order ? &order : nullptr, row.bits
        );
        OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
    }
}

} // namespace

int main() {
    check_full_store();
    check_saved_orders();
    check_restored_orders();
    check_building_marks();
    check_worker_targets();
    check_order_events();
    check_goal_marks();
    check_saved_goal_activation();
    check_goal_changes();
    for (const auto& row : clear_callbacks_cases) {
        check_departure(row, 1);
        check_departure(row, 2);
    }
    check_layout();
    check_features();
    check_order_set_kind();
    check_order_unlink_and_destroy();
    check_order_insert_in_queue();
    check_order_queue_at_head();
    check_order_queue_front_or_drop();
    check_order_queue_interrupt();
    check_order_construct();
    check_order_ensure_parked();
    check_order_issue_built();
    check_sim_issue_pickup();
    check_sim_queue_chosen_order();
    check_order_pick_nearby_builder();
    check_order_attach_circle();
    check_order_attach_ring();
    check_order_attach_rect();
    check_sim_script_start_building();
    check_order_destroy();
    check_store_reuse();
    check_goal_release();
    check_last_free_slot();
    oa::test::expect_not_implemented("script_at", end_unset_script);
    oa::test::expect_abort("list full: order\n", end_full_orders);
    oa::test::expect_abort("list full: goal\n", end_full_goals);
    oa::test::expect_abort("order queue: bad goal token\n", end_bad_goal_token);
    oa::test::expect_not_implemented("unit seat", end_missing_seat);
    oa::test::expect_not_implemented("pickup target", end_pickup_target);
    oa::test::expect_not_implemented("activity_hooks", end_no_activity_table);
    oa::test::expect_not_implemented("order link", end_list_past_store);
    oa::test::expect_abort("list full: order\n", end_store_without_orders);
    oa::test::expect_abort("order queue: bad order slot\n", end_free_slot_zero);
    oa::test::expect_abort("order queue: bad order slot\n", end_free_past_capacity);
    oa::test::expect_abort("list full: goal\n", end_goal_store_without_bytes);
    oa::test::expect_abort("order queue: bad goal token\n", end_goal_token_zero);
    return oa::test::check_exit_status();
}

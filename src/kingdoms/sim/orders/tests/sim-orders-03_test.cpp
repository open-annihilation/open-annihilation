// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reclaim one feature, reclaim inside a rectangle, stand by, wander, park,
// and guard a unit on the ground.
//
// Every case states what one routine did for one set of inputs: the result,
// the bytes of the order it changed, the generator state it left, and each
// call it made, with the arguments and the answer. The test builds the same
// inputs and checks all of it. Orders are taken from the module's store, and
// the queue, the choice, and the activity change run as the engine declares
// them. A call that stays outside this module is answered as the case says.

#include "oa/kingdoms/sim/orders/reclaim_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace orders = oa::kingdoms::sim::orders;

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::KingdomsWeaponSlot;
using oa::kingdoms::oa_ref32;
using orders::KingdomsOrder;

namespace {

// clang-format off
// Reference cases, generated: set vyyzrgwhhp, 19 cases. Do not edit by hand.
enum FeatureReclaimBuffer : int8_t { feature_reclaim_unit, feature_reclaim_target, feature_reclaim_credit, feature_reclaim_subject, feature_reclaim_carrier, feature_reclaim_assisted, feature_reclaim_defn, feature_reclaim_tdef, feature_reclaim_motion, feature_reclaim_weapon, feature_reclaim_players, feature_reclaim_words, feature_reclaim_feature, feature_reclaim_anim, feature_reclaim_plot, feature_reclaim_scratch, feature_reclaim_queued, feature_reclaim_answers, feature_reclaim_order, feature_reclaim_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureReclaimRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FeatureReclaimCase {
    const char* name{};
    FeatureReclaimRef unit_ref{};
    FeatureReclaimRef order_ref{};
    uint32_t command{};
    FeatureReclaimRef unit_motion{};
    FeatureReclaimRef unit_w0{};
    uint16_t unit_w0f{};
    FeatureReclaimRef unit_w1{};
    uint16_t unit_w1f{};
    FeatureReclaimRef unit_w2{};
    uint16_t unit_w2f{};
    FeatureReclaimRef unit_node{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_foot_x{};
    int16_t unit_foot_z{};
    uint16_t unit_heading{};
    FeatureReclaimRef unit_carrier{};
    FeatureReclaimRef unit_def{};
    FeatureReclaimRef unit_seat{};
    uint32_t unit_script{};
    uint32_t unit_machine{};
    uint32_t unit_cleared{};
    FeatureReclaimRef unit_credit{};
    uint32_t unit_occupy{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t unit_activity{};
    uint8_t unit_script_bits{};
    uint32_t unit_flags{};
    uint16_t unit_type{};
    FeatureReclaimRef target_motion{};
    FeatureReclaimRef target_w0{};
    uint16_t target_w0f{};
    FeatureReclaimRef target_w1{};
    uint16_t target_w1f{};
    FeatureReclaimRef target_w2{};
    uint16_t target_w2f{};
    FeatureReclaimRef target_node{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    int16_t target_foot_x{};
    int16_t target_foot_z{};
    uint16_t target_heading{};
    FeatureReclaimRef target_carrier{};
    FeatureReclaimRef target_def{};
    FeatureReclaimRef target_seat{};
    uint32_t target_script{};
    uint32_t target_machine{};
    uint32_t target_cleared{};
    FeatureReclaimRef target_credit{};
    uint32_t target_occupy{};
    /// Bit pattern.
    uint32_t target_build{};
    uint8_t target_activity{};
    uint8_t target_script_bits{};
    uint32_t target_flags{};
    uint16_t target_type{};
    FeatureReclaimRef credit_motion{};
    FeatureReclaimRef credit_w0{};
    uint16_t credit_w0f{};
    FeatureReclaimRef credit_w1{};
    uint16_t credit_w1f{};
    FeatureReclaimRef credit_w2{};
    uint16_t credit_w2f{};
    FeatureReclaimRef credit_node{};
    int32_t credit_pos_x{};
    int32_t credit_pos_y{};
    int32_t credit_pos_z{};
    int16_t credit_foot_x{};
    int16_t credit_foot_z{};
    uint16_t credit_heading{};
    FeatureReclaimRef credit_carrier{};
    FeatureReclaimRef credit_def{};
    FeatureReclaimRef credit_seat{};
    uint32_t credit_script{};
    uint32_t credit_machine{};
    uint32_t credit_cleared{};
    FeatureReclaimRef credit_credit{};
    uint32_t credit_occupy{};
    /// Bit pattern.
    uint32_t credit_build{};
    uint8_t credit_activity{};
    uint8_t credit_script_bits{};
    uint32_t credit_flags{};
    uint16_t credit_type{};
    FeatureReclaimRef subject_motion{};
    FeatureReclaimRef subject_w0{};
    uint16_t subject_w0f{};
    FeatureReclaimRef subject_w1{};
    uint16_t subject_w1f{};
    FeatureReclaimRef subject_w2{};
    uint16_t subject_w2f{};
    FeatureReclaimRef subject_node{};
    int32_t subject_pos_x{};
    int32_t subject_pos_y{};
    int32_t subject_pos_z{};
    int16_t subject_foot_x{};
    int16_t subject_foot_z{};
    uint16_t subject_heading{};
    FeatureReclaimRef subject_carrier{};
    FeatureReclaimRef subject_def{};
    FeatureReclaimRef subject_seat{};
    uint32_t subject_script{};
    uint32_t subject_machine{};
    uint32_t subject_cleared{};
    FeatureReclaimRef subject_credit{};
    uint32_t subject_occupy{};
    /// Bit pattern.
    uint32_t subject_build{};
    uint8_t subject_activity{};
    uint8_t subject_script_bits{};
    uint32_t subject_flags{};
    uint16_t subject_type{};
    FeatureReclaimRef carrier_motion{};
    FeatureReclaimRef carrier_w0{};
    uint16_t carrier_w0f{};
    FeatureReclaimRef carrier_w1{};
    uint16_t carrier_w1f{};
    FeatureReclaimRef carrier_w2{};
    uint16_t carrier_w2f{};
    FeatureReclaimRef carrier_node{};
    int32_t carrier_pos_x{};
    int32_t carrier_pos_y{};
    int32_t carrier_pos_z{};
    int16_t carrier_foot_x{};
    int16_t carrier_foot_z{};
    uint16_t carrier_heading{};
    FeatureReclaimRef carrier_carrier{};
    FeatureReclaimRef carrier_def{};
    FeatureReclaimRef carrier_seat{};
    uint32_t carrier_script{};
    uint32_t carrier_machine{};
    uint32_t carrier_cleared{};
    FeatureReclaimRef carrier_credit{};
    uint32_t carrier_occupy{};
    /// Bit pattern.
    uint32_t carrier_build{};
    uint8_t carrier_activity{};
    uint8_t carrier_script_bits{};
    uint32_t carrier_flags{};
    uint16_t carrier_type{};
    FeatureReclaimRef assisted_motion{};
    FeatureReclaimRef assisted_w0{};
    uint16_t assisted_w0f{};
    FeatureReclaimRef assisted_w1{};
    uint16_t assisted_w1f{};
    FeatureReclaimRef assisted_w2{};
    uint16_t assisted_w2f{};
    FeatureReclaimRef assisted_node{};
    int32_t assisted_pos_x{};
    int32_t assisted_pos_y{};
    int32_t assisted_pos_z{};
    int16_t assisted_foot_x{};
    int16_t assisted_foot_z{};
    uint16_t assisted_heading{};
    FeatureReclaimRef assisted_carrier{};
    FeatureReclaimRef assisted_def{};
    FeatureReclaimRef assisted_seat{};
    uint32_t assisted_script{};
    uint32_t assisted_machine{};
    uint32_t assisted_cleared{};
    FeatureReclaimRef assisted_credit{};
    uint32_t assisted_occupy{};
    /// Bit pattern.
    uint32_t assisted_build{};
    uint8_t assisted_activity{};
    uint8_t assisted_script_bits{};
    uint32_t assisted_flags{};
    uint16_t assisted_type{};
    FeatureReclaimRef defn_primary{};
    FeatureReclaimRef defn_secondary{};
    FeatureReclaimRef defn_special{};
    FeatureReclaimRef defn_none{};
    int16_t defn_foot_x{};
    int16_t defn_foot_z{};
    int32_t defn_water{};
    int32_t defn_road{};
    uint16_t defn_turn{};
    uint16_t defn_leash{};
    uint32_t defn_traits{};
    uint32_t defn_caps{};
    FeatureReclaimRef tdef_primary{};
    FeatureReclaimRef tdef_secondary{};
    FeatureReclaimRef tdef_special{};
    FeatureReclaimRef tdef_none{};
    int16_t tdef_foot_x{};
    int16_t tdef_foot_z{};
    int32_t tdef_water{};
    int32_t tdef_road{};
    uint16_t tdef_turn{};
    uint16_t tdef_leash{};
    uint32_t tdef_traits{};
    uint32_t tdef_caps{};
    uint16_t motion_word{};
    uint32_t weapon_flags{};
    uint8_t players_occupied{};
    uint32_t players_pitch{};
    uint32_t players_rows{};
    uint8_t players_allied0{};
    uint8_t players_allied1{};
    uint8_t players_live{};
    uint8_t players_status{};
    uint8_t players_index{};
    uint8_t players_occupied_b{};
    uint32_t players_pitch_b{};
    uint32_t players_rows_b{};
    uint8_t players_allied0_b{};
    uint8_t players_allied1_b{};
    uint8_t players_live_b{};
    uint8_t players_status_b{};
    uint8_t players_index_b{};
    uint32_t words_w0{};
    uint32_t words_w1{};
    uint32_t words_w2{};
    /// Bit pattern.
    uint32_t feature_energy{};
    uint32_t feature_decompose{};
    uint8_t feature_height{};
    uint16_t plot_feature{};
    uint8_t plot_back_z{};
    uint8_t plot_back_x{};
    uint16_t plot_marks{};
    uint16_t plot_feature_b{};
    uint8_t plot_back_z_b{};
    uint8_t plot_back_x_b{};
    uint16_t plot_marks_b{};
    uint8_t queued_kind{};
    uint8_t queued_state{};
    uint32_t queued_pieces{};
    uint32_t queued_wake{};
    uint32_t queued_bound{};
    FeatureReclaimRef queued_target{};
    uint32_t queued_link{};
    int32_t queued_pos_x{};
    int32_t queued_pos_y{};
    int32_t queued_pos_z{};
    int16_t queued_mark_x{};
    int16_t queued_mark_z{};
    int32_t queued_span_a{};
    int32_t queued_span_b{};
    int32_t queued_span_c{};
    int32_t queued_span_d{};
    int32_t queued_span_e{};
    int32_t queued_span_f{};
    int32_t queued_count{};
    int32_t queued_extra{};
    int32_t queued_limit{};
    uint32_t queued_marks{};
    uint32_t queued_next{};
    uint32_t answers_cell{};
    uint32_t answers_foot{};
    int32_t answers_fx{};
    int32_t answers_fy{};
    int32_t answers_fz{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_wake{};
    uint32_t order_bound{};
    FeatureReclaimRef order_target{};
    uint32_t order_link{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_span_a{};
    int32_t order_span_b{};
    int32_t order_span_c{};
    int32_t order_span_d{};
    int32_t order_span_e{};
    int32_t order_span_f{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_next{};
    int32_t game_tiles{};
    FeatureReclaimRef game_anims{};
    int32_t game_count{};
    FeatureReclaimRef game_features{};
    uint32_t game_tick{};
    FeatureReclaimRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into feature_reclaim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_reclaim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FeatureReclaimCase feature_reclaim_cases[] = {
    {"command hold returns 5", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 2u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 5, false, 0, 0, 0, 0, 1},
    {"empty point returns 8", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 8, false, 0, 0, 0, 1, 1},
    {"no feature returns 8", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 4, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 8, false, 0, 0, 0, 2, 3},
    {"feature not ready returns 8", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 8, false, 0, 0, 0, 5, 4},
    {"state 6 returns 7", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 6u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 7, false, 0, 0, 0, 9, 3},
    {"state 0 without motion returns 7", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 7, false, 0, 0, 0, 12, 3},
    {"state 0 without the reclaim cap returns 7", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 7, false, 0, 0, 0, 15, 3},
    {"state 0 reclaims the feature", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 8u, 9u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 1, false, 0, 0, 1, 18, 5},
    {"approach command 0x200 returns 8", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 512u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 8, false, 0, 1, 0, 23, 3},
    {"approach command 1 sets the count", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 1u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 16, 0, 16, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 16, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 1, false, 0, 1, 1, 26, 6},
    {"turn step of zero does not face", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 16, 0, 16, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 32768, 1u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 2048u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 16, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 1, false, 0, 2, 1, 32, 6},
    {"approach queues a facing order", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 1000u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 32, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 1, false, 0, 3, 1, 38, 10},
    {"a turned unit queues the facing count", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 16, 0, 16, 0, 0, 1000u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 1000u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 32, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 1, false, 0, 4, 1, 48, 10},
    {"gate with the script bit returns 1", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 8u, 1u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 2u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 1, false, 0, 5, 0, 58, 5},
    {"gate without the script bit returns 2", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 2u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 2, false, 0, 5, 1, 63, 4},
    {"hold count of 1 returns 1", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 4u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 1, false, 0, 6, 7, 67, 3},
    {"hold wait raises the cleared tick", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 3u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 2, false, 0, 13, 4, 70, 5},
    {"hold feature index equal to the count returns 2", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 4u, 0u, 0u, 2048u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 4u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 4, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 2, false, 0, 17, 4, 75, 4},
    {"state 5 sends the feature", {feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, 0u, {feature_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {feature_reclaim_defn, 0}, {feature_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 5u, 0u, 0u, 0u, {-1, 0}, 0u, 3, 4, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {feature_reclaim_anim, 0}, 1, {feature_reclaim_feature, 0}, 1000u, {feature_reclaim_game, 0}, 1u, 5, false, 0, 21, 0, 79, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FeatureReclaimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FeatureReclaimChange feature_reclaim_changes[] = {
    {feature_reclaim_order, 7, 0x07},
    {feature_reclaim_order, 78, 0x0f},
    {feature_reclaim_order, 78, 0x0f},
    {feature_reclaim_order, 78, 0x0f},
    {feature_reclaim_order, 78, 0x0f},
    {feature_reclaim_order, 6, 0x06},
    {feature_reclaim_order, 6, 0x03},
    {feature_reclaim_order, 10, 0xea},
    {feature_reclaim_order, 11, 0x03},
    {feature_reclaim_order, 78, 0xff},
    {feature_reclaim_order, 79, 0xff},
    {feature_reclaim_order, 80, 0xff},
    {feature_reclaim_order, 81, 0xff},
    {feature_reclaim_order, 6, 0x03},
    {feature_reclaim_order, 10, 0xea},
    {feature_reclaim_order, 11, 0x03},
    {feature_reclaim_order, 78, 0x12},
    {feature_reclaim_order, 6, 0x03},
    {feature_reclaim_order, 10, 0xea},
    {feature_reclaim_order, 11, 0x03},
    {feature_reclaim_order, 78, 0x02},
};
enum FeatureReclaimCalled : uint8_t { feature_reclaim_calls_activity, feature_reclaim_calls_feature_at, feature_reclaim_calls_chatter, feature_reclaim_calls_plot_at, feature_reclaim_calls_ready, feature_reclaim_calls_start_script, feature_reclaim_calls_bind_rect, feature_reclaim_calls_clear_busy, feature_reclaim_calls_set_busy, feature_reclaim_calls_ground, feature_reclaim_calls_heading, feature_reclaim_calls_alloc, feature_reclaim_calls_kind_name, feature_reclaim_calls_construct, feature_reclaim_calls_queue, feature_reclaim_calls_gate, feature_reclaim_calls_burst, feature_reclaim_calls_send_feature, feature_reclaim_calls_nearest, feature_reclaim_calls_choose, feature_reclaim_calls_aim, feature_reclaim_calls_within, feature_reclaim_calls_destroy, feature_reclaim_calls_release, feature_reclaim_calls_reach, feature_reclaim_calls_step_motion, feature_reclaim_calls_prepare, feature_reclaim_calls_detach, feature_reclaim_calls_place, feature_reclaim_calls_bind_script, feature_reclaim_calls_rewrite, feature_reclaim_calls_delay_pair, feature_reclaim_calls_weapon_unit, feature_reclaim_calls_blocked, feature_reclaim_calls_clear, feature_reclaim_calls_note, feature_reclaim_calls_link_a, feature_reclaim_calls_link_b, feature_reclaim_calls_find };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FeatureReclaimCall {
    FeatureReclaimCalled called{};
    uint8_t argument_count{};
    FeatureReclaimRef arguments[13]{};
    FeatureReclaimRef result{};
};
inline constexpr FeatureReclaimCall feature_reclaim_calls[] = {
    {feature_reclaim_calls_activity, 3, {{feature_reclaim_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {feature_reclaim_calls_activity, 3, {{feature_reclaim_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65535}},
    {feature_reclaim_calls_chatter, 2, {{feature_reclaim_unit, 0}, {-3, 0}}, {-1, 0}},
    {feature_reclaim_calls_activity, 3, {{feature_reclaim_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 0}},
    {feature_reclaim_calls_activity, 3, {{feature_reclaim_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_start_script, 4, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {feature_reclaim_calls_bind_rect, 3, {{feature_reclaim_order, 0}, {-1, 8}, {-1, 9}}, {-1, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_clear_busy, 2, {{feature_reclaim_unit, 0}, {-1, 3}}, {-1, 0}},
    {feature_reclaim_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_heading, 3, {{feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, {-1, 8192}}, {-1, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_clear_busy, 2, {{feature_reclaim_unit, 0}, {-1, 3}}, {-1, 0}},
    {feature_reclaim_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_heading, 3, {{feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, {-1, 8192}}, {-1, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_clear_busy, 2, {{feature_reclaim_unit, 0}, {-1, 3}}, {-1, 0}},
    {feature_reclaim_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_heading, 3, {{feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, {-1, 0}}, {-1, 0}},
    {feature_reclaim_calls_alloc, 1, {{-1, 114}}, {feature_reclaim_scratch, 0}},
    {feature_reclaim_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141536}},
    {feature_reclaim_calls_construct, 13, {{feature_reclaim_scratch, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {feature_reclaim_scratch, 0}},
    {feature_reclaim_calls_queue, 2, {{feature_reclaim_unit, 0}, {feature_reclaim_scratch, 0}}, {-1, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_clear_busy, 2, {{feature_reclaim_unit, 0}, {-1, 3}}, {-1, 0}},
    {feature_reclaim_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_heading, 3, {{feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, {-1, 7192}}, {-1, 0}},
    {feature_reclaim_calls_alloc, 1, {{-1, 114}}, {feature_reclaim_scratch, 0}},
    {feature_reclaim_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141536}},
    {feature_reclaim_calls_construct, 13, {{feature_reclaim_scratch, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 8192}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {feature_reclaim_scratch, 0}},
    {feature_reclaim_calls_queue, 2, {{feature_reclaim_unit, 0}, {feature_reclaim_scratch, 0}}, {-1, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_gate, 3, {{feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, {-1, 2}}, {-1, 1}},
    {feature_reclaim_calls_activity, 3, {{feature_reclaim_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_gate, 3, {{feature_reclaim_unit, 0}, {feature_reclaim_order, 0}, {-1, 2}}, {-1, 2}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {-1, 0}},
    {feature_reclaim_calls_ready, 1, {{-1, 0}}, {-1, 1}},
    {feature_reclaim_calls_burst, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {-1, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_feature_at, 3, {{feature_reclaim_order, 34}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {feature_reclaim_calls_plot_at, 1, {{feature_reclaim_order, 34}}, {feature_reclaim_plot, 0}},
    {feature_reclaim_calls_ready, 1, {{feature_reclaim_plot, 0}}, {-1, 1}},
    {feature_reclaim_calls_send_feature, 2, {{feature_reclaim_unit, 0}, {feature_reclaim_order, 34}}, {-1, 0}},
    {feature_reclaim_calls_activity, 3, {{feature_reclaim_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
};
// End of reference cases vyyzrgwhhp.
// clang-format on

// clang-format off
// Reference cases, generated: set jmxxvyvqms, 14 cases. Do not edit by hand.
enum AreaReclaimBuffer : int8_t { area_reclaim_unit, area_reclaim_target, area_reclaim_credit, area_reclaim_subject, area_reclaim_carrier, area_reclaim_assisted, area_reclaim_defn, area_reclaim_tdef, area_reclaim_motion, area_reclaim_weapon, area_reclaim_players, area_reclaim_words, area_reclaim_feature, area_reclaim_anim, area_reclaim_plot, area_reclaim_scratch, area_reclaim_queued, area_reclaim_answers, area_reclaim_order, area_reclaim_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AreaReclaimRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AreaReclaimCase {
    const char* name{};
    AreaReclaimRef unit_ref{};
    AreaReclaimRef order_ref{};
    uint32_t command{};
    AreaReclaimRef unit_motion{};
    AreaReclaimRef unit_w0{};
    uint16_t unit_w0f{};
    AreaReclaimRef unit_w1{};
    uint16_t unit_w1f{};
    AreaReclaimRef unit_w2{};
    uint16_t unit_w2f{};
    AreaReclaimRef unit_node{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_foot_x{};
    int16_t unit_foot_z{};
    uint16_t unit_heading{};
    AreaReclaimRef unit_carrier{};
    AreaReclaimRef unit_def{};
    AreaReclaimRef unit_seat{};
    uint32_t unit_script{};
    uint32_t unit_machine{};
    uint32_t unit_cleared{};
    AreaReclaimRef unit_credit{};
    uint32_t unit_occupy{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t unit_activity{};
    uint8_t unit_script_bits{};
    uint32_t unit_flags{};
    uint16_t unit_type{};
    AreaReclaimRef target_motion{};
    AreaReclaimRef target_w0{};
    uint16_t target_w0f{};
    AreaReclaimRef target_w1{};
    uint16_t target_w1f{};
    AreaReclaimRef target_w2{};
    uint16_t target_w2f{};
    AreaReclaimRef target_node{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    int16_t target_foot_x{};
    int16_t target_foot_z{};
    uint16_t target_heading{};
    AreaReclaimRef target_carrier{};
    AreaReclaimRef target_def{};
    AreaReclaimRef target_seat{};
    uint32_t target_script{};
    uint32_t target_machine{};
    uint32_t target_cleared{};
    AreaReclaimRef target_credit{};
    uint32_t target_occupy{};
    /// Bit pattern.
    uint32_t target_build{};
    uint8_t target_activity{};
    uint8_t target_script_bits{};
    uint32_t target_flags{};
    uint16_t target_type{};
    AreaReclaimRef credit_motion{};
    AreaReclaimRef credit_w0{};
    uint16_t credit_w0f{};
    AreaReclaimRef credit_w1{};
    uint16_t credit_w1f{};
    AreaReclaimRef credit_w2{};
    uint16_t credit_w2f{};
    AreaReclaimRef credit_node{};
    int32_t credit_pos_x{};
    int32_t credit_pos_y{};
    int32_t credit_pos_z{};
    int16_t credit_foot_x{};
    int16_t credit_foot_z{};
    uint16_t credit_heading{};
    AreaReclaimRef credit_carrier{};
    AreaReclaimRef credit_def{};
    AreaReclaimRef credit_seat{};
    uint32_t credit_script{};
    uint32_t credit_machine{};
    uint32_t credit_cleared{};
    AreaReclaimRef credit_credit{};
    uint32_t credit_occupy{};
    /// Bit pattern.
    uint32_t credit_build{};
    uint8_t credit_activity{};
    uint8_t credit_script_bits{};
    uint32_t credit_flags{};
    uint16_t credit_type{};
    AreaReclaimRef subject_motion{};
    AreaReclaimRef subject_w0{};
    uint16_t subject_w0f{};
    AreaReclaimRef subject_w1{};
    uint16_t subject_w1f{};
    AreaReclaimRef subject_w2{};
    uint16_t subject_w2f{};
    AreaReclaimRef subject_node{};
    int32_t subject_pos_x{};
    int32_t subject_pos_y{};
    int32_t subject_pos_z{};
    int16_t subject_foot_x{};
    int16_t subject_foot_z{};
    uint16_t subject_heading{};
    AreaReclaimRef subject_carrier{};
    AreaReclaimRef subject_def{};
    AreaReclaimRef subject_seat{};
    uint32_t subject_script{};
    uint32_t subject_machine{};
    uint32_t subject_cleared{};
    AreaReclaimRef subject_credit{};
    uint32_t subject_occupy{};
    /// Bit pattern.
    uint32_t subject_build{};
    uint8_t subject_activity{};
    uint8_t subject_script_bits{};
    uint32_t subject_flags{};
    uint16_t subject_type{};
    AreaReclaimRef carrier_motion{};
    AreaReclaimRef carrier_w0{};
    uint16_t carrier_w0f{};
    AreaReclaimRef carrier_w1{};
    uint16_t carrier_w1f{};
    AreaReclaimRef carrier_w2{};
    uint16_t carrier_w2f{};
    AreaReclaimRef carrier_node{};
    int32_t carrier_pos_x{};
    int32_t carrier_pos_y{};
    int32_t carrier_pos_z{};
    int16_t carrier_foot_x{};
    int16_t carrier_foot_z{};
    uint16_t carrier_heading{};
    AreaReclaimRef carrier_carrier{};
    AreaReclaimRef carrier_def{};
    AreaReclaimRef carrier_seat{};
    uint32_t carrier_script{};
    uint32_t carrier_machine{};
    uint32_t carrier_cleared{};
    AreaReclaimRef carrier_credit{};
    uint32_t carrier_occupy{};
    /// Bit pattern.
    uint32_t carrier_build{};
    uint8_t carrier_activity{};
    uint8_t carrier_script_bits{};
    uint32_t carrier_flags{};
    uint16_t carrier_type{};
    AreaReclaimRef assisted_motion{};
    AreaReclaimRef assisted_w0{};
    uint16_t assisted_w0f{};
    AreaReclaimRef assisted_w1{};
    uint16_t assisted_w1f{};
    AreaReclaimRef assisted_w2{};
    uint16_t assisted_w2f{};
    AreaReclaimRef assisted_node{};
    int32_t assisted_pos_x{};
    int32_t assisted_pos_y{};
    int32_t assisted_pos_z{};
    int16_t assisted_foot_x{};
    int16_t assisted_foot_z{};
    uint16_t assisted_heading{};
    AreaReclaimRef assisted_carrier{};
    AreaReclaimRef assisted_def{};
    AreaReclaimRef assisted_seat{};
    uint32_t assisted_script{};
    uint32_t assisted_machine{};
    uint32_t assisted_cleared{};
    AreaReclaimRef assisted_credit{};
    uint32_t assisted_occupy{};
    /// Bit pattern.
    uint32_t assisted_build{};
    uint8_t assisted_activity{};
    uint8_t assisted_script_bits{};
    uint32_t assisted_flags{};
    uint16_t assisted_type{};
    AreaReclaimRef defn_primary{};
    AreaReclaimRef defn_secondary{};
    AreaReclaimRef defn_special{};
    AreaReclaimRef defn_none{};
    int16_t defn_foot_x{};
    int16_t defn_foot_z{};
    int32_t defn_water{};
    int32_t defn_road{};
    uint16_t defn_turn{};
    uint16_t defn_leash{};
    uint32_t defn_traits{};
    uint32_t defn_caps{};
    AreaReclaimRef tdef_primary{};
    AreaReclaimRef tdef_secondary{};
    AreaReclaimRef tdef_special{};
    AreaReclaimRef tdef_none{};
    int16_t tdef_foot_x{};
    int16_t tdef_foot_z{};
    int32_t tdef_water{};
    int32_t tdef_road{};
    uint16_t tdef_turn{};
    uint16_t tdef_leash{};
    uint32_t tdef_traits{};
    uint32_t tdef_caps{};
    uint16_t motion_word{};
    uint32_t weapon_flags{};
    uint8_t players_occupied{};
    uint32_t players_pitch{};
    uint32_t players_rows{};
    uint8_t players_allied0{};
    uint8_t players_allied1{};
    uint8_t players_live{};
    uint8_t players_status{};
    uint8_t players_index{};
    uint8_t players_occupied_b{};
    uint32_t players_pitch_b{};
    uint32_t players_rows_b{};
    uint8_t players_allied0_b{};
    uint8_t players_allied1_b{};
    uint8_t players_live_b{};
    uint8_t players_status_b{};
    uint8_t players_index_b{};
    uint32_t words_w0{};
    uint32_t words_w1{};
    uint32_t words_w2{};
    /// Bit pattern.
    uint32_t feature_energy{};
    uint32_t feature_decompose{};
    uint8_t feature_height{};
    uint16_t plot_feature{};
    uint8_t plot_back_z{};
    uint8_t plot_back_x{};
    uint16_t plot_marks{};
    uint16_t plot_feature_b{};
    uint8_t plot_back_z_b{};
    uint8_t plot_back_x_b{};
    uint16_t plot_marks_b{};
    uint8_t queued_kind{};
    uint8_t queued_state{};
    uint32_t queued_pieces{};
    uint32_t queued_wake{};
    uint32_t queued_bound{};
    AreaReclaimRef queued_target{};
    uint32_t queued_link{};
    int32_t queued_pos_x{};
    int32_t queued_pos_y{};
    int32_t queued_pos_z{};
    int16_t queued_mark_x{};
    int16_t queued_mark_z{};
    int32_t queued_span_a{};
    int32_t queued_span_b{};
    int32_t queued_span_c{};
    int32_t queued_span_d{};
    int32_t queued_span_e{};
    int32_t queued_span_f{};
    int32_t queued_count{};
    int32_t queued_extra{};
    int32_t queued_limit{};
    uint32_t queued_marks{};
    uint32_t queued_next{};
    uint32_t answers_cell{};
    uint32_t answers_foot{};
    int32_t answers_fx{};
    int32_t answers_fy{};
    int32_t answers_fz{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_wake{};
    uint32_t order_bound{};
    AreaReclaimRef order_target{};
    uint32_t order_link{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_span_a{};
    int32_t order_span_b{};
    int32_t order_span_c{};
    int32_t order_span_d{};
    int32_t order_span_e{};
    int32_t order_span_f{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_next{};
    int32_t game_tiles{};
    AreaReclaimRef game_anims{};
    int32_t game_count{};
    AreaReclaimRef game_features{};
    uint32_t game_tick{};
    AreaReclaimRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into area_reclaim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into area_reclaim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AreaReclaimCase area_reclaim_cases[] = {
    {"target set returns 7", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {area_reclaim_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 7, false, 0, 0, 0, 0, 0},
    {"state 0 missing a corner returns 7", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 4, 5, 6, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 7, false, 0, 0, 0, 0, 0},
    {"equal corners are reclaimed", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 9, 8, 7, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 4, 1, 3, 4, 1, 6, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 1, false, 0, 0, 6, 0, 0},
    {"reversed corners return 7", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 8, 2, 3, 1, 5, 6, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 7, false, 0, 6, 0, 0, 0},
    {"state 0 without motion returns 7", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 7, false, 0, 6, 0, 0, 0},
    {"state 0 without the reclaim cap returns 7", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 7, false, 0, 6, 0, 0, 0},
    {"state 3 returns 7", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 3u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 7, false, 0, 6, 0, 0, 0},
    {"state 1 clamps z to its own corner", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 200, 0, 50, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 100, 2, 10, 500, 5, 20, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 1, false, 0, 6, 1, 0, 1},
    {"state 1 keeps a point inside the rectangle", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 200, 0, 40, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 100, 2, 10, 500, 5, 80, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 1, false, 0, 7, 1, 1, 1},
    {"state 1 clamps z up to the low corner", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 200, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 100, 2, 30, 500, 5, 80, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 1, false, 0, 8, 1, 2, 1},
    {"nothing found returns 5", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 2u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 5, false, 0, 9, 0, 3, 1},
    {"the same cell returns 8", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 100, 0, 0, 0u, 2u, 0u, 0u, 0u, {-1, 0}, 0u, 64, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 8, false, 0, 9, 0, 4, 3},
    {"a cell on the next boundary returns 8", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 524288, 0, 0, 0u, 2u, 0u, 0u, 0u, {-1, 0}, 0u, 1, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 8, false, 0, 9, 1, 7, 4},
    {"a different cell queues the follow-up", {area_reclaim_unit, 0}, {area_reclaim_order, 0}, 0u, {area_reclaim_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {area_reclaim_defn, 0}, {area_reclaim_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 2u, 0u, 0u, 0u, {-1, 0}, 0u, 1, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 0, 0, 0, 0u, 0u, 64, {area_reclaim_anim, 0}, 1, {area_reclaim_feature, 0}, 1000u, {area_reclaim_game, 0}, 1u, 2, false, 0, 10, 5, 11, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AreaReclaimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AreaReclaimChange area_reclaim_changes[] = {
    {area_reclaim_order, 6, 0x01},
    {area_reclaim_order, 10, 0xe9},
    {area_reclaim_order, 11, 0x03},
    {area_reclaim_order, 34, 0x09},
    {area_reclaim_order, 38, 0x08},
    {area_reclaim_order, 42, 0x07},
    {area_reclaim_order, 7, 0x07},
    {area_reclaim_order, 7, 0x07},
    {area_reclaim_order, 7, 0x07},
    {area_reclaim_order, 34, 0x00},
    {area_reclaim_order, 5, 0x01},
    {area_reclaim_order, 6, 0x01},
    {area_reclaim_order, 10, 0xe9},
    {area_reclaim_order, 11, 0x03},
    {area_reclaim_order, 34, 0x00},
};
enum AreaReclaimCalled : uint8_t { area_reclaim_calls_activity, area_reclaim_calls_feature_at, area_reclaim_calls_chatter, area_reclaim_calls_plot_at, area_reclaim_calls_ready, area_reclaim_calls_start_script, area_reclaim_calls_bind_rect, area_reclaim_calls_clear_busy, area_reclaim_calls_set_busy, area_reclaim_calls_ground, area_reclaim_calls_heading, area_reclaim_calls_alloc, area_reclaim_calls_kind_name, area_reclaim_calls_construct, area_reclaim_calls_queue, area_reclaim_calls_gate, area_reclaim_calls_burst, area_reclaim_calls_send_feature, area_reclaim_calls_nearest, area_reclaim_calls_choose, area_reclaim_calls_aim, area_reclaim_calls_within, area_reclaim_calls_destroy, area_reclaim_calls_release, area_reclaim_calls_reach, area_reclaim_calls_step_motion, area_reclaim_calls_prepare, area_reclaim_calls_detach, area_reclaim_calls_place, area_reclaim_calls_bind_script, area_reclaim_calls_rewrite, area_reclaim_calls_delay_pair, area_reclaim_calls_weapon_unit, area_reclaim_calls_blocked, area_reclaim_calls_clear, area_reclaim_calls_note, area_reclaim_calls_link_a, area_reclaim_calls_link_b, area_reclaim_calls_find };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AreaReclaimCall {
    AreaReclaimCalled called{};
    uint8_t argument_count{};
    AreaReclaimRef arguments[13]{};
    AreaReclaimRef result{};
};
inline constexpr AreaReclaimCall area_reclaim_calls[] = {
    {area_reclaim_calls_aim, 3, {{area_reclaim_order, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {area_reclaim_calls_aim, 3, {{area_reclaim_order, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {area_reclaim_calls_aim, 3, {{area_reclaim_order, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {area_reclaim_calls_nearest, 4, {{area_reclaim_unit, 0}, {area_reclaim_order, 54}, {area_reclaim_order, 66}, {-2, 0}}, {-1, 0}},
    {area_reclaim_calls_nearest, 4, {{area_reclaim_unit, 0}, {area_reclaim_order, 54}, {area_reclaim_order, 66}, {-2, 0}}, {-1, 1}},
    {area_reclaim_calls_plot_at, 1, {{area_reclaim_order, 34}}, {area_reclaim_plot, 0}},
    {area_reclaim_calls_plot_at, 1, {{-2, 0}}, {area_reclaim_plot, 0}},
    {area_reclaim_calls_nearest, 4, {{area_reclaim_unit, 0}, {area_reclaim_order, 54}, {area_reclaim_order, 66}, {-2, 0}}, {-1, 1}},
    {area_reclaim_calls_plot_at, 1, {{area_reclaim_order, 34}}, {area_reclaim_plot, 0}},
    {area_reclaim_calls_plot_at, 1, {{-2, 0}}, {area_reclaim_plot, 14}},
    {area_reclaim_calls_choose, 6, {{-2, 0}, {-1, 12}, {area_reclaim_unit, 0}, {-1, 0}, {area_reclaim_order, 34}, {-1, 0}}, {-1, 3141627}},
    {area_reclaim_calls_nearest, 4, {{area_reclaim_unit, 0}, {area_reclaim_order, 54}, {area_reclaim_order, 66}, {-2, 0}}, {-1, 1}},
    {area_reclaim_calls_plot_at, 1, {{area_reclaim_order, 34}}, {area_reclaim_plot, 0}},
    {area_reclaim_calls_plot_at, 1, {{-2, 0}}, {area_reclaim_plot, 14}},
    {area_reclaim_calls_choose, 6, {{-2, 0}, {-1, 12}, {area_reclaim_unit, 0}, {-1, 0}, {area_reclaim_order, 34}, {-1, 0}}, {-1, 3141627}},
    {area_reclaim_calls_alloc, 1, {{-1, 114}}, {area_reclaim_scratch, 0}},
    {area_reclaim_calls_construct, 13, {{area_reclaim_scratch, 0}, {-1, 12}, {-1, 0}, {area_reclaim_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {area_reclaim_scratch, 0}},
    {area_reclaim_calls_queue, 2, {{area_reclaim_unit, 0}, {area_reclaim_scratch, 0}}, {-1, 0}},
};
// End of reference cases jmxxvyvqms.
// clang-format on

// clang-format off
// Reference cases, generated: set jntyyrnjmt, 8 cases. Do not edit by hand.
enum StandByBuffer : int8_t { stand_by_unit, stand_by_target, stand_by_credit, stand_by_subject, stand_by_carrier, stand_by_assisted, stand_by_defn, stand_by_tdef, stand_by_motion, stand_by_weapon, stand_by_players, stand_by_words, stand_by_feature, stand_by_anim, stand_by_plot, stand_by_scratch, stand_by_queued, stand_by_answers, stand_by_order, stand_by_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StandByRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StandByCase {
    const char* name{};
    StandByRef unit_ref{};
    StandByRef order_ref{};
    uint32_t command{};
    StandByRef unit_motion{};
    StandByRef unit_w0{};
    uint16_t unit_w0f{};
    StandByRef unit_w1{};
    uint16_t unit_w1f{};
    StandByRef unit_w2{};
    uint16_t unit_w2f{};
    StandByRef unit_node{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_foot_x{};
    int16_t unit_foot_z{};
    uint16_t unit_heading{};
    StandByRef unit_carrier{};
    StandByRef unit_def{};
    StandByRef unit_seat{};
    uint32_t unit_script{};
    uint32_t unit_machine{};
    uint32_t unit_cleared{};
    StandByRef unit_credit{};
    uint32_t unit_occupy{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t unit_activity{};
    uint8_t unit_script_bits{};
    uint32_t unit_flags{};
    uint16_t unit_type{};
    StandByRef target_motion{};
    StandByRef target_w0{};
    uint16_t target_w0f{};
    StandByRef target_w1{};
    uint16_t target_w1f{};
    StandByRef target_w2{};
    uint16_t target_w2f{};
    StandByRef target_node{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    int16_t target_foot_x{};
    int16_t target_foot_z{};
    uint16_t target_heading{};
    StandByRef target_carrier{};
    StandByRef target_def{};
    StandByRef target_seat{};
    uint32_t target_script{};
    uint32_t target_machine{};
    uint32_t target_cleared{};
    StandByRef target_credit{};
    uint32_t target_occupy{};
    /// Bit pattern.
    uint32_t target_build{};
    uint8_t target_activity{};
    uint8_t target_script_bits{};
    uint32_t target_flags{};
    uint16_t target_type{};
    StandByRef credit_motion{};
    StandByRef credit_w0{};
    uint16_t credit_w0f{};
    StandByRef credit_w1{};
    uint16_t credit_w1f{};
    StandByRef credit_w2{};
    uint16_t credit_w2f{};
    StandByRef credit_node{};
    int32_t credit_pos_x{};
    int32_t credit_pos_y{};
    int32_t credit_pos_z{};
    int16_t credit_foot_x{};
    int16_t credit_foot_z{};
    uint16_t credit_heading{};
    StandByRef credit_carrier{};
    StandByRef credit_def{};
    StandByRef credit_seat{};
    uint32_t credit_script{};
    uint32_t credit_machine{};
    uint32_t credit_cleared{};
    StandByRef credit_credit{};
    uint32_t credit_occupy{};
    /// Bit pattern.
    uint32_t credit_build{};
    uint8_t credit_activity{};
    uint8_t credit_script_bits{};
    uint32_t credit_flags{};
    uint16_t credit_type{};
    StandByRef subject_motion{};
    StandByRef subject_w0{};
    uint16_t subject_w0f{};
    StandByRef subject_w1{};
    uint16_t subject_w1f{};
    StandByRef subject_w2{};
    uint16_t subject_w2f{};
    StandByRef subject_node{};
    int32_t subject_pos_x{};
    int32_t subject_pos_y{};
    int32_t subject_pos_z{};
    int16_t subject_foot_x{};
    int16_t subject_foot_z{};
    uint16_t subject_heading{};
    StandByRef subject_carrier{};
    StandByRef subject_def{};
    StandByRef subject_seat{};
    uint32_t subject_script{};
    uint32_t subject_machine{};
    uint32_t subject_cleared{};
    StandByRef subject_credit{};
    uint32_t subject_occupy{};
    /// Bit pattern.
    uint32_t subject_build{};
    uint8_t subject_activity{};
    uint8_t subject_script_bits{};
    uint32_t subject_flags{};
    uint16_t subject_type{};
    StandByRef carrier_motion{};
    StandByRef carrier_w0{};
    uint16_t carrier_w0f{};
    StandByRef carrier_w1{};
    uint16_t carrier_w1f{};
    StandByRef carrier_w2{};
    uint16_t carrier_w2f{};
    StandByRef carrier_node{};
    int32_t carrier_pos_x{};
    int32_t carrier_pos_y{};
    int32_t carrier_pos_z{};
    int16_t carrier_foot_x{};
    int16_t carrier_foot_z{};
    uint16_t carrier_heading{};
    StandByRef carrier_carrier{};
    StandByRef carrier_def{};
    StandByRef carrier_seat{};
    uint32_t carrier_script{};
    uint32_t carrier_machine{};
    uint32_t carrier_cleared{};
    StandByRef carrier_credit{};
    uint32_t carrier_occupy{};
    /// Bit pattern.
    uint32_t carrier_build{};
    uint8_t carrier_activity{};
    uint8_t carrier_script_bits{};
    uint32_t carrier_flags{};
    uint16_t carrier_type{};
    StandByRef assisted_motion{};
    StandByRef assisted_w0{};
    uint16_t assisted_w0f{};
    StandByRef assisted_w1{};
    uint16_t assisted_w1f{};
    StandByRef assisted_w2{};
    uint16_t assisted_w2f{};
    StandByRef assisted_node{};
    int32_t assisted_pos_x{};
    int32_t assisted_pos_y{};
    int32_t assisted_pos_z{};
    int16_t assisted_foot_x{};
    int16_t assisted_foot_z{};
    uint16_t assisted_heading{};
    StandByRef assisted_carrier{};
    StandByRef assisted_def{};
    StandByRef assisted_seat{};
    uint32_t assisted_script{};
    uint32_t assisted_machine{};
    uint32_t assisted_cleared{};
    StandByRef assisted_credit{};
    uint32_t assisted_occupy{};
    /// Bit pattern.
    uint32_t assisted_build{};
    uint8_t assisted_activity{};
    uint8_t assisted_script_bits{};
    uint32_t assisted_flags{};
    uint16_t assisted_type{};
    StandByRef defn_primary{};
    StandByRef defn_secondary{};
    StandByRef defn_special{};
    StandByRef defn_none{};
    int16_t defn_foot_x{};
    int16_t defn_foot_z{};
    int32_t defn_water{};
    int32_t defn_road{};
    uint16_t defn_turn{};
    uint16_t defn_leash{};
    uint32_t defn_traits{};
    uint32_t defn_caps{};
    StandByRef tdef_primary{};
    StandByRef tdef_secondary{};
    StandByRef tdef_special{};
    StandByRef tdef_none{};
    int16_t tdef_foot_x{};
    int16_t tdef_foot_z{};
    int32_t tdef_water{};
    int32_t tdef_road{};
    uint16_t tdef_turn{};
    uint16_t tdef_leash{};
    uint32_t tdef_traits{};
    uint32_t tdef_caps{};
    uint16_t motion_word{};
    uint32_t weapon_flags{};
    uint8_t players_occupied{};
    uint32_t players_pitch{};
    uint32_t players_rows{};
    uint8_t players_allied0{};
    uint8_t players_allied1{};
    uint8_t players_live{};
    uint8_t players_status{};
    uint8_t players_index{};
    uint8_t players_occupied_b{};
    uint32_t players_pitch_b{};
    uint32_t players_rows_b{};
    uint8_t players_allied0_b{};
    uint8_t players_allied1_b{};
    uint8_t players_live_b{};
    uint8_t players_status_b{};
    uint8_t players_index_b{};
    uint32_t words_w0{};
    uint32_t words_w1{};
    uint32_t words_w2{};
    /// Bit pattern.
    uint32_t feature_energy{};
    uint32_t feature_decompose{};
    uint8_t feature_height{};
    uint16_t plot_feature{};
    uint8_t plot_back_z{};
    uint8_t plot_back_x{};
    uint16_t plot_marks{};
    uint16_t plot_feature_b{};
    uint8_t plot_back_z_b{};
    uint8_t plot_back_x_b{};
    uint16_t plot_marks_b{};
    uint8_t queued_kind{};
    uint8_t queued_state{};
    uint32_t queued_pieces{};
    uint32_t queued_wake{};
    uint32_t queued_bound{};
    StandByRef queued_target{};
    uint32_t queued_link{};
    int32_t queued_pos_x{};
    int32_t queued_pos_y{};
    int32_t queued_pos_z{};
    int16_t queued_mark_x{};
    int16_t queued_mark_z{};
    int32_t queued_span_a{};
    int32_t queued_span_b{};
    int32_t queued_span_c{};
    int32_t queued_span_d{};
    int32_t queued_span_e{};
    int32_t queued_span_f{};
    int32_t queued_count{};
    int32_t queued_extra{};
    int32_t queued_limit{};
    uint32_t queued_marks{};
    uint32_t queued_next{};
    uint32_t answers_cell{};
    uint32_t answers_foot{};
    int32_t answers_fx{};
    int32_t answers_fy{};
    int32_t answers_fz{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_wake{};
    uint32_t order_bound{};
    StandByRef order_target{};
    uint32_t order_link{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_span_a{};
    int32_t order_span_b{};
    int32_t order_span_c{};
    int32_t order_span_d{};
    int32_t order_span_e{};
    int32_t order_span_f{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_next{};
    int32_t game_tiles{};
    StandByRef game_anims{};
    int32_t game_count{};
    StandByRef game_features{};
    uint32_t game_tick{};
    StandByRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into stand_by_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stand_by_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr StandByCase stand_by_cases[] = {
    {"outside the span queues a standby order", {stand_by_unit, 0}, {stand_by_order, 0}, 0u, {stand_by_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {stand_by_defn, 0}, {stand_by_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {stand_by_anim, 0}, 1, {stand_by_feature, 0}, 1000u, {stand_by_game, 0}, 1u, 0, false, 0, 0, 0, 0, 5},
    {"outside the span with a missed name returns 7", {stand_by_unit, 0}, {stand_by_order, 0}, 0u, {stand_by_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {stand_by_defn, 0}, {stand_by_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {stand_by_anim, 0}, 1, {stand_by_feature, 0}, 1000u, {stand_by_game, 0}, 1u, 7, false, 0, 0, 0, 5, 6},
    {"state 0 without motion returns 7", {stand_by_unit, 0}, {stand_by_order, 0}, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {stand_by_defn, 0}, {stand_by_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {stand_by_anim, 0}, 1, {stand_by_feature, 0}, 1000u, {stand_by_game, 0}, 1u, 7, false, 0, 0, 0, 11, 1},
    {"state 0 waits", {stand_by_unit, 0}, {stand_by_order, 0}, 0u, {stand_by_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {stand_by_defn, 0}, {stand_by_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {stand_by_anim, 0}, 1, {stand_by_feature, 0}, 1000u, {stand_by_game, 0}, 1u, 1, false, 0, 0, 3, 12, 3},
    {"state 2 returns 7", {stand_by_unit, 0}, {stand_by_order, 0}, 0u, {stand_by_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {stand_by_defn, 0}, {stand_by_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 2u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {stand_by_anim, 0}, 1, {stand_by_feature, 0}, 1000u, {stand_by_game, 0}, 1u, 7, false, 0, 3, 0, 15, 1},
    {"state 1 reaches the subject", {stand_by_unit, 0}, {stand_by_order, 0}, 0u, {stand_by_motion, 0}, {stand_by_weapon, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 65536, 0, 0, 0, 0, 0u, {-1, 0}, {stand_by_defn, 0}, {stand_by_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 151584768u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {stand_by_tdef, 0}, {stand_by_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 268435456u, 288u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 32768u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {stand_by_anim, 0}, 1, {stand_by_feature, 0}, 1000u, {stand_by_game, 0}, 1u, 5, false, 0, 3, 0, 16, 4},
    {"an unarmed unit waits without a search", {stand_by_unit, 0}, {stand_by_order, 0}, 0u, {stand_by_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {stand_by_defn, 0}, {stand_by_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {stand_by_anim, 0}, 1, {stand_by_feature, 0}, 1000u, {stand_by_game, 0}, 1u, 2, true, 16807u, 3, 3, 20, 1},
    {"state 1 with nobody found waits", {stand_by_unit, 0}, {stand_by_order, 0}, 0u, {stand_by_motion, 0}, {-1, 0}, 0u, {stand_by_weapon, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {stand_by_defn, 0}, {stand_by_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 151519232u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {stand_by_anim, 0}, 1, {stand_by_feature, 0}, 1000u, {stand_by_game, 0}, 1u, 2, true, 16807u, 6, 3, 21, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StandByChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr StandByChange stand_by_changes[] = {
    {stand_by_order, 6, 0x21},
    {stand_by_order, 10, 0xe9},
    {stand_by_order, 11, 0x03},
    {stand_by_order, 6, 0x21},
    {stand_by_order, 10, 0xef},
    {stand_by_order, 11, 0x03},
    {stand_by_order, 6, 0x21},
    {stand_by_order, 10, 0xef},
    {stand_by_order, 11, 0x03},
};
enum StandByCalled : uint8_t { stand_by_calls_activity, stand_by_calls_feature_at, stand_by_calls_chatter, stand_by_calls_plot_at, stand_by_calls_ready, stand_by_calls_start_script, stand_by_calls_bind_rect, stand_by_calls_clear_busy, stand_by_calls_set_busy, stand_by_calls_ground, stand_by_calls_heading, stand_by_calls_alloc, stand_by_calls_kind_name, stand_by_calls_construct, stand_by_calls_queue, stand_by_calls_gate, stand_by_calls_burst, stand_by_calls_send_feature, stand_by_calls_nearest, stand_by_calls_choose, stand_by_calls_aim, stand_by_calls_within, stand_by_calls_destroy, stand_by_calls_release, stand_by_calls_reach, stand_by_calls_step_motion, stand_by_calls_prepare, stand_by_calls_detach, stand_by_calls_place, stand_by_calls_bind_script, stand_by_calls_rewrite, stand_by_calls_delay_pair, stand_by_calls_weapon_unit, stand_by_calls_blocked, stand_by_calls_clear, stand_by_calls_note, stand_by_calls_link_a, stand_by_calls_link_b, stand_by_calls_weapon_slot, stand_by_calls_nearby };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StandByCall {
    StandByCalled called{};
    uint8_t argument_count{};
    StandByRef arguments[13]{};
    StandByRef result{};
};
inline constexpr StandByCall stand_by_calls[] = {
    {stand_by_calls_within, 3, {{stand_by_unit, 0}, {-1, 1}, {-1, 2}}, {-1, 1}},
    {stand_by_calls_alloc, 1, {{-1, 114}}, {stand_by_scratch, 0}},
    {stand_by_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141552}},
    {stand_by_calls_construct, 13, {{stand_by_scratch, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {stand_by_scratch, 0}},
    {stand_by_calls_queue, 2, {{stand_by_unit, 0}, {stand_by_scratch, 0}}, {-1, 0}},
    {stand_by_calls_within, 3, {{stand_by_unit, 0}, {-1, 1}, {-1, 2}}, {-1, 1}},
    {stand_by_calls_alloc, 1, {{-1, 114}}, {stand_by_scratch, 0}},
    {stand_by_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141552}},
    {stand_by_calls_construct, 13, {{stand_by_scratch, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {stand_by_scratch, 0}},
    {stand_by_calls_destroy, 1, {{stand_by_scratch, 0}}, {-1, 0}},
    {stand_by_calls_release, 1, {{stand_by_scratch, 0}}, {-1, 0}},
    {stand_by_calls_within, 3, {{stand_by_unit, 0}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {stand_by_calls_within, 3, {{stand_by_unit, 0}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {stand_by_calls_step_motion, 1, {{stand_by_motion, 0}}, {-1, 0}},
    {stand_by_calls_set_busy, 2, {{stand_by_unit, 0}, {-1, 3}}, {-1, 0}},
    {stand_by_calls_within, 3, {{stand_by_unit, 0}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {stand_by_calls_within, 3, {{stand_by_unit, 0}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {stand_by_calls_weapon_slot, 1, {{stand_by_unit, 0}}, {-1, 0}},
    {stand_by_calls_nearby, 3, {{stand_by_unit, 0}, {-1, 0}, {-1, 0}}, {stand_by_subject, 0}},
    {stand_by_calls_reach, 6, {{stand_by_unit, 0}, {stand_by_subject, 0}, {-1, 0}, {stand_by_unit, 104}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {stand_by_calls_within, 3, {{stand_by_unit, 0}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {stand_by_calls_within, 3, {{stand_by_unit, 0}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {stand_by_calls_weapon_slot, 1, {{stand_by_unit, 0}}, {-1, 1}},
    {stand_by_calls_nearby, 3, {{stand_by_unit, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
};
// End of reference cases jntyyrnjmt.
// clang-format on

// clang-format off
// Reference cases, generated: set xggpmmjtzn, 11 cases. Do not edit by hand.
enum WanderBuffer : int8_t { wander_unit, wander_target, wander_credit, wander_subject, wander_carrier, wander_assisted, wander_defn, wander_tdef, wander_motion, wander_weapon, wander_players, wander_words, wander_feature, wander_anim, wander_plot, wander_scratch, wander_queued, wander_answers, wander_order, wander_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WanderRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WanderCase {
    const char* name{};
    WanderRef unit_ref{};
    WanderRef order_ref{};
    uint32_t command{};
    WanderRef unit_motion{};
    WanderRef unit_w0{};
    uint16_t unit_w0f{};
    WanderRef unit_w1{};
    uint16_t unit_w1f{};
    WanderRef unit_w2{};
    uint16_t unit_w2f{};
    WanderRef unit_node{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_foot_x{};
    int16_t unit_foot_z{};
    uint16_t unit_heading{};
    WanderRef unit_carrier{};
    WanderRef unit_def{};
    WanderRef unit_seat{};
    uint32_t unit_script{};
    uint32_t unit_machine{};
    uint32_t unit_cleared{};
    WanderRef unit_credit{};
    uint32_t unit_occupy{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t unit_activity{};
    uint8_t unit_script_bits{};
    uint32_t unit_flags{};
    uint16_t unit_type{};
    WanderRef target_motion{};
    WanderRef target_w0{};
    uint16_t target_w0f{};
    WanderRef target_w1{};
    uint16_t target_w1f{};
    WanderRef target_w2{};
    uint16_t target_w2f{};
    WanderRef target_node{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    int16_t target_foot_x{};
    int16_t target_foot_z{};
    uint16_t target_heading{};
    WanderRef target_carrier{};
    WanderRef target_def{};
    WanderRef target_seat{};
    uint32_t target_script{};
    uint32_t target_machine{};
    uint32_t target_cleared{};
    WanderRef target_credit{};
    uint32_t target_occupy{};
    /// Bit pattern.
    uint32_t target_build{};
    uint8_t target_activity{};
    uint8_t target_script_bits{};
    uint32_t target_flags{};
    uint16_t target_type{};
    WanderRef credit_motion{};
    WanderRef credit_w0{};
    uint16_t credit_w0f{};
    WanderRef credit_w1{};
    uint16_t credit_w1f{};
    WanderRef credit_w2{};
    uint16_t credit_w2f{};
    WanderRef credit_node{};
    int32_t credit_pos_x{};
    int32_t credit_pos_y{};
    int32_t credit_pos_z{};
    int16_t credit_foot_x{};
    int16_t credit_foot_z{};
    uint16_t credit_heading{};
    WanderRef credit_carrier{};
    WanderRef credit_def{};
    WanderRef credit_seat{};
    uint32_t credit_script{};
    uint32_t credit_machine{};
    uint32_t credit_cleared{};
    WanderRef credit_credit{};
    uint32_t credit_occupy{};
    /// Bit pattern.
    uint32_t credit_build{};
    uint8_t credit_activity{};
    uint8_t credit_script_bits{};
    uint32_t credit_flags{};
    uint16_t credit_type{};
    WanderRef subject_motion{};
    WanderRef subject_w0{};
    uint16_t subject_w0f{};
    WanderRef subject_w1{};
    uint16_t subject_w1f{};
    WanderRef subject_w2{};
    uint16_t subject_w2f{};
    WanderRef subject_node{};
    int32_t subject_pos_x{};
    int32_t subject_pos_y{};
    int32_t subject_pos_z{};
    int16_t subject_foot_x{};
    int16_t subject_foot_z{};
    uint16_t subject_heading{};
    WanderRef subject_carrier{};
    WanderRef subject_def{};
    WanderRef subject_seat{};
    uint32_t subject_script{};
    uint32_t subject_machine{};
    uint32_t subject_cleared{};
    WanderRef subject_credit{};
    uint32_t subject_occupy{};
    /// Bit pattern.
    uint32_t subject_build{};
    uint8_t subject_activity{};
    uint8_t subject_script_bits{};
    uint32_t subject_flags{};
    uint16_t subject_type{};
    WanderRef carrier_motion{};
    WanderRef carrier_w0{};
    uint16_t carrier_w0f{};
    WanderRef carrier_w1{};
    uint16_t carrier_w1f{};
    WanderRef carrier_w2{};
    uint16_t carrier_w2f{};
    WanderRef carrier_node{};
    int32_t carrier_pos_x{};
    int32_t carrier_pos_y{};
    int32_t carrier_pos_z{};
    int16_t carrier_foot_x{};
    int16_t carrier_foot_z{};
    uint16_t carrier_heading{};
    WanderRef carrier_carrier{};
    WanderRef carrier_def{};
    WanderRef carrier_seat{};
    uint32_t carrier_script{};
    uint32_t carrier_machine{};
    uint32_t carrier_cleared{};
    WanderRef carrier_credit{};
    uint32_t carrier_occupy{};
    /// Bit pattern.
    uint32_t carrier_build{};
    uint8_t carrier_activity{};
    uint8_t carrier_script_bits{};
    uint32_t carrier_flags{};
    uint16_t carrier_type{};
    WanderRef assisted_motion{};
    WanderRef assisted_w0{};
    uint16_t assisted_w0f{};
    WanderRef assisted_w1{};
    uint16_t assisted_w1f{};
    WanderRef assisted_w2{};
    uint16_t assisted_w2f{};
    WanderRef assisted_node{};
    int32_t assisted_pos_x{};
    int32_t assisted_pos_y{};
    int32_t assisted_pos_z{};
    int16_t assisted_foot_x{};
    int16_t assisted_foot_z{};
    uint16_t assisted_heading{};
    WanderRef assisted_carrier{};
    WanderRef assisted_def{};
    WanderRef assisted_seat{};
    uint32_t assisted_script{};
    uint32_t assisted_machine{};
    uint32_t assisted_cleared{};
    WanderRef assisted_credit{};
    uint32_t assisted_occupy{};
    /// Bit pattern.
    uint32_t assisted_build{};
    uint8_t assisted_activity{};
    uint8_t assisted_script_bits{};
    uint32_t assisted_flags{};
    uint16_t assisted_type{};
    WanderRef defn_primary{};
    WanderRef defn_secondary{};
    WanderRef defn_special{};
    WanderRef defn_none{};
    int16_t defn_foot_x{};
    int16_t defn_foot_z{};
    int32_t defn_water{};
    int32_t defn_road{};
    uint16_t defn_turn{};
    uint16_t defn_leash{};
    uint32_t defn_traits{};
    uint32_t defn_caps{};
    WanderRef tdef_primary{};
    WanderRef tdef_secondary{};
    WanderRef tdef_special{};
    WanderRef tdef_none{};
    int16_t tdef_foot_x{};
    int16_t tdef_foot_z{};
    int32_t tdef_water{};
    int32_t tdef_road{};
    uint16_t tdef_turn{};
    uint16_t tdef_leash{};
    uint32_t tdef_traits{};
    uint32_t tdef_caps{};
    uint16_t motion_word{};
    uint32_t weapon_flags{};
    uint8_t players_occupied{};
    uint32_t players_pitch{};
    uint32_t players_rows{};
    uint8_t players_allied0{};
    uint8_t players_allied1{};
    uint8_t players_live{};
    uint8_t players_status{};
    uint8_t players_index{};
    uint8_t players_occupied_b{};
    uint32_t players_pitch_b{};
    uint32_t players_rows_b{};
    uint8_t players_allied0_b{};
    uint8_t players_allied1_b{};
    uint8_t players_live_b{};
    uint8_t players_status_b{};
    uint8_t players_index_b{};
    uint32_t words_w0{};
    uint32_t words_w1{};
    uint32_t words_w2{};
    /// Bit pattern.
    uint32_t feature_energy{};
    uint32_t feature_decompose{};
    uint8_t feature_height{};
    uint16_t plot_feature{};
    uint8_t plot_back_z{};
    uint8_t plot_back_x{};
    uint16_t plot_marks{};
    uint16_t plot_feature_b{};
    uint8_t plot_back_z_b{};
    uint8_t plot_back_x_b{};
    uint16_t plot_marks_b{};
    uint8_t queued_kind{};
    uint8_t queued_state{};
    uint32_t queued_pieces{};
    uint32_t queued_wake{};
    uint32_t queued_bound{};
    WanderRef queued_target{};
    uint32_t queued_link{};
    int32_t queued_pos_x{};
    int32_t queued_pos_y{};
    int32_t queued_pos_z{};
    int16_t queued_mark_x{};
    int16_t queued_mark_z{};
    int32_t queued_span_a{};
    int32_t queued_span_b{};
    int32_t queued_span_c{};
    int32_t queued_span_d{};
    int32_t queued_span_e{};
    int32_t queued_span_f{};
    int32_t queued_count{};
    int32_t queued_extra{};
    int32_t queued_limit{};
    uint32_t queued_marks{};
    uint32_t queued_next{};
    uint32_t answers_cell{};
    uint32_t answers_foot{};
    int32_t answers_fx{};
    int32_t answers_fy{};
    int32_t answers_fz{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_wake{};
    uint32_t order_bound{};
    WanderRef order_target{};
    uint32_t order_link{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_span_a{};
    int32_t order_span_b{};
    int32_t order_span_c{};
    int32_t order_span_d{};
    int32_t order_span_e{};
    int32_t order_span_f{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_next{};
    int32_t game_tiles{};
    WanderRef game_anims{};
    int32_t game_count{};
    WanderRef game_features{};
    uint32_t game_tick{};
    WanderRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into wander_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wander_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr WanderCase wander_cases[] = {
    {"state 0 without motion returns 7", {wander_unit, 0}, {wander_order, 0}, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 7, false, 0, 0, 0, 0, 0},
    {"state 0 records the anchor", {wander_unit, 0}, {wander_order, 0}, 0u, {wander_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 327680, 0, 458752, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 1, false, 0, 0, 5, 0, 1},
    {"state 3 returns 7", {wander_unit, 0}, {wander_order, 0}, 0u, {wander_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 3u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 7, false, 0, 5, 0, 1, 0},
    {"command bit 0x400 rerolls the wait", {wander_unit, 0}, {wander_order, 0}, 1024u, {wander_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 2u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 4, true, 282475249u, 5, 6, 1, 0},
    {"command 0 leaves a nonzero idle roll", {wander_unit, 0}, {wander_order, 0}, 0u, {wander_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 2u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 3, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 4, true, 16807u, 11, 4, 1, 0},
    {"no move order ends the step", {wander_unit, 0}, {wander_order, 0}, 0u, {wander_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 1, true, 16807u, 15, 4, 1, 1},
    {"the extra count drops by one", {wander_unit, 0}, {wander_order, 0}, 0u, {wander_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 151060480u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 5, 7, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 1, true, 16807u, 19, 5, 2, 1},
    {"a subject on the leash is not followed", {wander_unit, 0}, {wander_order, 0}, 0u, {wander_motion, 0}, {wander_weapon, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 151584768u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 983040, 0, 458752, 0, 0, 0u, {-1, 0}, {wander_tdef, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 32768u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 5, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 1, true, 1622650073u, 24, 5, 3, 4},
    {"an armed subject exactly on the leash is not followed", {wander_unit, 0}, {wander_order, 0}, 0u, {wander_motion, 0}, {wander_weapon, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 151584768u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 983040, 0, 458752, 0, 0, 0u, {-1, 0}, {wander_tdef, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 268435456u, 32u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 32768u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 5, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 1, true, 1622650073u, 29, 5, 7, 4},
    {"a subject inside the leash is followed", {wander_unit, 0}, {wander_order, 0}, 0u, {wander_motion, 0}, {wander_weapon, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 151584768u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 917504, 0, 458752, 0, 0, 0u, {-1, 0}, {wander_tdef, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 268435456u, 32u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 32768u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 5, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 3, false, 0, 34, 0, 11, 8},
    {"wander draws far then near", {wander_unit, 0}, {wander_order, 0}, 0u, {wander_motion, 0}, {-1, 0}, 0u, {wander_weapon, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {wander_defn, 0}, {wander_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 151650304u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {wander_anim, 0}, 1, {wander_feature, 0}, 1000u, {wander_game, 0}, 1u, 1, true, 984943658u, 34, 5, 19, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WanderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WanderChange wander_changes[] = {
    {wander_order, 6, 0x21},
    {wander_order, 10, 0xe9},
    {wander_order, 11, 0x03},
    {wander_order, 46, 0x05},
    {wander_order, 48, 0x07},
    {wander_order, 5, 0x01},
    {wander_order, 6, 0x01},
    {wander_order, 10, 0xe9},
    {wander_order, 11, 0x03},
    {wander_order, 78, 0x00},
    {wander_order, 82, 0x0a},
    {wander_order, 5, 0x01},
    {wander_order, 6, 0x01},
    {wander_order, 10, 0xe9},
    {wander_order, 11, 0x03},
    {wander_order, 6, 0x01},
    {wander_order, 7, 0x07},
    {wander_order, 10, 0xf1},
    {wander_order, 11, 0x03},
    {wander_order, 6, 0x01},
    {wander_order, 7, 0x07},
    {wander_order, 10, 0xf1},
    {wander_order, 11, 0x03},
    {wander_order, 82, 0x02},
    {wander_order, 6, 0x01},
    {wander_order, 7, 0x07},
    {wander_order, 10, 0x01},
    {wander_order, 11, 0x04},
    {wander_order, 78, 0x01},
    {wander_order, 6, 0x01},
    {wander_order, 7, 0x07},
    {wander_order, 10, 0x01},
    {wander_order, 11, 0x04},
    {wander_order, 78, 0x01},
    {wander_order, 6, 0x01},
    {wander_order, 7, 0x07},
    {wander_order, 10, 0xf2},
    {wander_order, 11, 0x03},
    {wander_order, 78, 0x01},
};
enum WanderCalled : uint8_t { wander_calls_activity, wander_calls_feature_at, wander_calls_chatter, wander_calls_plot_at, wander_calls_ready, wander_calls_start_script, wander_calls_bind_rect, wander_calls_clear_busy, wander_calls_set_busy, wander_calls_ground, wander_calls_heading, wander_calls_alloc, wander_calls_kind_name, wander_calls_construct, wander_calls_queue, wander_calls_gate, wander_calls_burst, wander_calls_send_feature, wander_calls_nearest, wander_calls_choose, wander_calls_aim, wander_calls_within, wander_calls_destroy, wander_calls_release, wander_calls_reach, wander_calls_step_motion, wander_calls_prepare, wander_calls_detach, wander_calls_place, wander_calls_bind_script, wander_calls_rewrite, wander_calls_delay_pair, wander_calls_weapon_unit, wander_calls_blocked, wander_calls_clear, wander_calls_note, wander_calls_link_a, wander_calls_link_b, wander_calls_weapon_slot, wander_calls_nearby };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WanderCall {
    WanderCalled called{};
    uint8_t argument_count{};
    WanderRef arguments[13]{};
    WanderRef result{};
};
inline constexpr WanderCall wander_calls[] = {
    {wander_calls_set_busy, 2, {{wander_unit, 0}, {-1, 3}}, {-1, 0}},
    {wander_calls_step_motion, 1, {{wander_motion, 0}}, {-1, 0}},
    {wander_calls_step_motion, 1, {{wander_motion, 0}}, {-1, 0}},
    {wander_calls_step_motion, 1, {{wander_motion, 0}}, {-1, 0}},
    {wander_calls_weapon_slot, 1, {{wander_unit, 0}}, {-1, 0}},
    {wander_calls_nearby, 3, {{wander_unit, 0}, {-1, 0}, {-1, 0}}, {wander_subject, 0}},
    {wander_calls_aim, 3, {{wander_order, 0}, {-2, 0}, {-1, 16}}, {-1, 0}},
    {wander_calls_step_motion, 1, {{wander_motion, 0}}, {-1, 0}},
    {wander_calls_weapon_slot, 1, {{wander_unit, 0}}, {-1, 0}},
    {wander_calls_nearby, 3, {{wander_unit, 0}, {-1, 0}, {-1, 0}}, {wander_subject, 0}},
    {wander_calls_aim, 3, {{wander_order, 0}, {-2, 0}, {-1, 16}}, {-1, 0}},
    {wander_calls_step_motion, 1, {{wander_motion, 0}}, {-1, 0}},
    {wander_calls_weapon_slot, 1, {{wander_unit, 0}}, {-1, 0}},
    {wander_calls_nearby, 3, {{wander_unit, 0}, {-1, 0}, {-1, 0}}, {wander_subject, 0}},
    {wander_calls_choose, 6, {{-2, 0}, {-1, 3}, {wander_unit, 0}, {wander_subject, 0}, {-1, 0}, {-1, 0}}, {-1, 3141623}},
    {wander_calls_prepare, 2, {{wander_order, 0}, {-1, 0}}, {-1, 0}},
    {wander_calls_alloc, 1, {{-1, 114}}, {wander_scratch, 0}},
    {wander_calls_construct, 13, {{wander_scratch, 0}, {-1, 9}, {wander_subject, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 10}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {wander_scratch, 0}},
    {wander_calls_queue, 2, {{wander_unit, 0}, {wander_scratch, 0}}, {-1, 0}},
    {wander_calls_step_motion, 1, {{wander_motion, 0}}, {-1, 0}},
    {wander_calls_weapon_slot, 1, {{wander_unit, 0}}, {-1, 1}},
    {wander_calls_nearby, 3, {{wander_unit, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {wander_calls_aim, 3, {{wander_order, 0}, {-2, 0}, {-1, 80}}, {-1, 0}},
};
// End of reference cases xggpmmjtzn.
// clang-format on

// clang-format off
// Reference cases, generated: set kntxpypwkw, 12 cases. Do not edit by hand.
enum ParkBuffer : int8_t { park_unit, park_target, park_credit, park_subject, park_carrier, park_assisted, park_defn, park_tdef, park_motion, park_weapon, park_players, park_words, park_feature, park_anim, park_plot, park_scratch, park_queued, park_answers, park_order, park_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ParkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ParkCase {
    const char* name{};
    ParkRef unit_ref{};
    ParkRef order_ref{};
    uint32_t command{};
    ParkRef unit_motion{};
    ParkRef unit_w0{};
    uint16_t unit_w0f{};
    ParkRef unit_w1{};
    uint16_t unit_w1f{};
    ParkRef unit_w2{};
    uint16_t unit_w2f{};
    ParkRef unit_node{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_foot_x{};
    int16_t unit_foot_z{};
    uint16_t unit_heading{};
    ParkRef unit_carrier{};
    ParkRef unit_def{};
    ParkRef unit_seat{};
    uint32_t unit_script{};
    uint32_t unit_machine{};
    uint32_t unit_cleared{};
    ParkRef unit_credit{};
    uint32_t unit_occupy{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t unit_activity{};
    uint8_t unit_script_bits{};
    uint32_t unit_flags{};
    uint16_t unit_type{};
    ParkRef target_motion{};
    ParkRef target_w0{};
    uint16_t target_w0f{};
    ParkRef target_w1{};
    uint16_t target_w1f{};
    ParkRef target_w2{};
    uint16_t target_w2f{};
    ParkRef target_node{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    int16_t target_foot_x{};
    int16_t target_foot_z{};
    uint16_t target_heading{};
    ParkRef target_carrier{};
    ParkRef target_def{};
    ParkRef target_seat{};
    uint32_t target_script{};
    uint32_t target_machine{};
    uint32_t target_cleared{};
    ParkRef target_credit{};
    uint32_t target_occupy{};
    /// Bit pattern.
    uint32_t target_build{};
    uint8_t target_activity{};
    uint8_t target_script_bits{};
    uint32_t target_flags{};
    uint16_t target_type{};
    ParkRef credit_motion{};
    ParkRef credit_w0{};
    uint16_t credit_w0f{};
    ParkRef credit_w1{};
    uint16_t credit_w1f{};
    ParkRef credit_w2{};
    uint16_t credit_w2f{};
    ParkRef credit_node{};
    int32_t credit_pos_x{};
    int32_t credit_pos_y{};
    int32_t credit_pos_z{};
    int16_t credit_foot_x{};
    int16_t credit_foot_z{};
    uint16_t credit_heading{};
    ParkRef credit_carrier{};
    ParkRef credit_def{};
    ParkRef credit_seat{};
    uint32_t credit_script{};
    uint32_t credit_machine{};
    uint32_t credit_cleared{};
    ParkRef credit_credit{};
    uint32_t credit_occupy{};
    /// Bit pattern.
    uint32_t credit_build{};
    uint8_t credit_activity{};
    uint8_t credit_script_bits{};
    uint32_t credit_flags{};
    uint16_t credit_type{};
    ParkRef subject_motion{};
    ParkRef subject_w0{};
    uint16_t subject_w0f{};
    ParkRef subject_w1{};
    uint16_t subject_w1f{};
    ParkRef subject_w2{};
    uint16_t subject_w2f{};
    ParkRef subject_node{};
    int32_t subject_pos_x{};
    int32_t subject_pos_y{};
    int32_t subject_pos_z{};
    int16_t subject_foot_x{};
    int16_t subject_foot_z{};
    uint16_t subject_heading{};
    ParkRef subject_carrier{};
    ParkRef subject_def{};
    ParkRef subject_seat{};
    uint32_t subject_script{};
    uint32_t subject_machine{};
    uint32_t subject_cleared{};
    ParkRef subject_credit{};
    uint32_t subject_occupy{};
    /// Bit pattern.
    uint32_t subject_build{};
    uint8_t subject_activity{};
    uint8_t subject_script_bits{};
    uint32_t subject_flags{};
    uint16_t subject_type{};
    ParkRef carrier_motion{};
    ParkRef carrier_w0{};
    uint16_t carrier_w0f{};
    ParkRef carrier_w1{};
    uint16_t carrier_w1f{};
    ParkRef carrier_w2{};
    uint16_t carrier_w2f{};
    ParkRef carrier_node{};
    int32_t carrier_pos_x{};
    int32_t carrier_pos_y{};
    int32_t carrier_pos_z{};
    int16_t carrier_foot_x{};
    int16_t carrier_foot_z{};
    uint16_t carrier_heading{};
    ParkRef carrier_carrier{};
    ParkRef carrier_def{};
    ParkRef carrier_seat{};
    uint32_t carrier_script{};
    uint32_t carrier_machine{};
    uint32_t carrier_cleared{};
    ParkRef carrier_credit{};
    uint32_t carrier_occupy{};
    /// Bit pattern.
    uint32_t carrier_build{};
    uint8_t carrier_activity{};
    uint8_t carrier_script_bits{};
    uint32_t carrier_flags{};
    uint16_t carrier_type{};
    ParkRef assisted_motion{};
    ParkRef assisted_w0{};
    uint16_t assisted_w0f{};
    ParkRef assisted_w1{};
    uint16_t assisted_w1f{};
    ParkRef assisted_w2{};
    uint16_t assisted_w2f{};
    ParkRef assisted_node{};
    int32_t assisted_pos_x{};
    int32_t assisted_pos_y{};
    int32_t assisted_pos_z{};
    int16_t assisted_foot_x{};
    int16_t assisted_foot_z{};
    uint16_t assisted_heading{};
    ParkRef assisted_carrier{};
    ParkRef assisted_def{};
    ParkRef assisted_seat{};
    uint32_t assisted_script{};
    uint32_t assisted_machine{};
    uint32_t assisted_cleared{};
    ParkRef assisted_credit{};
    uint32_t assisted_occupy{};
    /// Bit pattern.
    uint32_t assisted_build{};
    uint8_t assisted_activity{};
    uint8_t assisted_script_bits{};
    uint32_t assisted_flags{};
    uint16_t assisted_type{};
    ParkRef defn_primary{};
    ParkRef defn_secondary{};
    ParkRef defn_special{};
    ParkRef defn_none{};
    int16_t defn_foot_x{};
    int16_t defn_foot_z{};
    int32_t defn_water{};
    int32_t defn_road{};
    uint16_t defn_turn{};
    uint16_t defn_leash{};
    uint32_t defn_traits{};
    uint32_t defn_caps{};
    ParkRef tdef_primary{};
    ParkRef tdef_secondary{};
    ParkRef tdef_special{};
    ParkRef tdef_none{};
    int16_t tdef_foot_x{};
    int16_t tdef_foot_z{};
    int32_t tdef_water{};
    int32_t tdef_road{};
    uint16_t tdef_turn{};
    uint16_t tdef_leash{};
    uint32_t tdef_traits{};
    uint32_t tdef_caps{};
    uint16_t motion_word{};
    uint32_t weapon_flags{};
    uint8_t players_occupied{};
    uint32_t players_pitch{};
    uint32_t players_rows{};
    uint8_t players_allied0{};
    uint8_t players_allied1{};
    uint8_t players_live{};
    uint8_t players_status{};
    uint8_t players_index{};
    uint8_t players_occupied_b{};
    uint32_t players_pitch_b{};
    uint32_t players_rows_b{};
    uint8_t players_allied0_b{};
    uint8_t players_allied1_b{};
    uint8_t players_live_b{};
    uint8_t players_status_b{};
    uint8_t players_index_b{};
    uint32_t words_w0{};
    uint32_t words_w1{};
    uint32_t words_w2{};
    /// Bit pattern.
    uint32_t feature_energy{};
    uint32_t feature_decompose{};
    uint8_t feature_height{};
    uint16_t plot_feature{};
    uint8_t plot_back_z{};
    uint8_t plot_back_x{};
    uint16_t plot_marks{};
    uint16_t plot_feature_b{};
    uint8_t plot_back_z_b{};
    uint8_t plot_back_x_b{};
    uint16_t plot_marks_b{};
    uint8_t queued_kind{};
    uint8_t queued_state{};
    uint32_t queued_pieces{};
    uint32_t queued_wake{};
    uint32_t queued_bound{};
    ParkRef queued_target{};
    uint32_t queued_link{};
    int32_t queued_pos_x{};
    int32_t queued_pos_y{};
    int32_t queued_pos_z{};
    int16_t queued_mark_x{};
    int16_t queued_mark_z{};
    int32_t queued_span_a{};
    int32_t queued_span_b{};
    int32_t queued_span_c{};
    int32_t queued_span_d{};
    int32_t queued_span_e{};
    int32_t queued_span_f{};
    int32_t queued_count{};
    int32_t queued_extra{};
    int32_t queued_limit{};
    uint32_t queued_marks{};
    uint32_t queued_next{};
    uint32_t answers_cell{};
    uint32_t answers_foot{};
    int32_t answers_fx{};
    int32_t answers_fy{};
    int32_t answers_fz{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_wake{};
    uint32_t order_bound{};
    ParkRef order_target{};
    uint32_t order_link{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_span_a{};
    int32_t order_span_b{};
    int32_t order_span_c{};
    int32_t order_span_d{};
    int32_t order_span_e{};
    int32_t order_span_f{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_next{};
    int32_t game_tiles{};
    ParkRef game_anims{};
    int32_t game_count{};
    ParkRef game_features{};
    uint32_t game_tick{};
    ParkRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into park_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into park_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ParkCase park_cases[] = {
    {"unlink clears the target", {park_unit, 0}, {park_order, 0}, 8u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {park_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 1, false, 0, 0, 2, 0, 1},
    {"state 0 without motion returns 7", {park_unit, 0}, {park_order, 0}, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 7, false, 0, 2, 0, 1, 0},
    {"state 2 returns 7", {park_unit, 0}, {park_order, 0}, 0u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 2u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 7, false, 0, 2, 0, 1, 0},
    {"state 0 on the ground returns 1", {park_unit, 0}, {park_order, 0}, 0u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0u, 0u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 1, false, 0, 2, 1, 1, 0},
    {"the finish command returns 5", {park_unit, 0}, {park_order, 0}, 256u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 5, false, 0, 3, 0, 1, 0},
    {"a finished unit on an airbase returns 5", {park_unit, 0}, {park_order, 0}, 0u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {park_carrier, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777248u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 83886080u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 1u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 5, false, 0, 3, 0, 1, 0},
    {"a finished unit on another carrier does not return 5", {park_unit, 0}, {park_order, 0}, 0u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {park_carrier, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777248u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 10, 0, 12, 0, 0, 0u, {-1, 0}, {park_tdef, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {park_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0u, 1u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 2, false, 0, 3, 3, 1, 1},
    {"without a next order the step continues", {park_unit, 0}, {park_order, 0}, 0u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777248u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0u, 0u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 2, false, 0, 6, 3, 2, 1},
    {"an unordered build fraction counts as finished", {park_unit, 0}, {park_order, 0}, 0u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x7fc00000u, 0u, 0u, 16777248u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 1u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 5, false, 0, 9, 0, 3, 0},
    {"a limit equal to the dice continues", {park_unit, 0}, {park_order, 0}, 0u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777248u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0u, 0u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 2, true, 1622650073u, 9, 3, 3, 1},
    {"a limit above the dice returns 8", {park_unit, 0}, {park_order, 0}, 0u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777248u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0u, 0u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 8, true, 1622650073u, 12, 0, 4, 0},
    {"a flying approach sets the move kind", {park_unit, 0}, {park_order, 0}, 0u, {park_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {park_defn, 0}, {park_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 100, 20, 80, 0, 0, 0u, {-1, 0}, {park_tdef, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 0u, 10u, 2048u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {park_anim, 0}, 1, {park_feature, 0}, 1000u, {park_game, 0}, 1u, 0, true, 16807u, 12, 1, 4, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ParkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ParkChange park_changes[] = {
    {park_order, 23, 0x00},
    {park_order, 25, 0x00},
    {park_order, 86, 0x00},
    {park_order, 6, 0x08},
    {park_order, 7, 0x27},
    {park_order, 86, 0x01},
    {park_order, 6, 0x08},
    {park_order, 7, 0x27},
    {park_order, 86, 0x01},
    {park_order, 6, 0x08},
    {park_order, 7, 0x27},
    {park_order, 86, 0x06},
    {park_order, 4, 0x10},
};
enum ParkCalled : uint8_t { park_calls_activity, park_calls_feature_at, park_calls_chatter, park_calls_plot_at, park_calls_ready, park_calls_start_script, park_calls_bind_rect, park_calls_clear_busy, park_calls_set_busy, park_calls_ground, park_calls_heading, park_calls_alloc, park_calls_kind_name, park_calls_construct, park_calls_queue, park_calls_gate, park_calls_burst, park_calls_send_feature, park_calls_nearest, park_calls_choose, park_calls_aim, park_calls_within, park_calls_destroy, park_calls_release, park_calls_reach, park_calls_step_motion, park_calls_prepare, park_calls_detach, park_calls_place, park_calls_bind_script, park_calls_rewrite, park_calls_delay_pair, park_calls_weapon_unit, park_calls_blocked, park_calls_clear, park_calls_note, park_calls_link_a, park_calls_link_b, park_calls_find };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ParkCall {
    ParkCalled called{};
    uint8_t argument_count{};
    ParkRef arguments[4]{};
    ParkRef result{};
};
inline constexpr ParkCall park_calls[] = {
    {park_calls_detach, 2, {{park_order, 18}, {-1, 0}}, {-1, 0}},
    {park_calls_place, 4, {{park_order, 0}, {park_target, 104}, {-1, 33}, {-1, 11}}, {-1, 0}},
    {park_calls_place, 4, {{park_order, 0}, {park_unit, 104}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {park_calls_place, 4, {{park_order, 0}, {park_unit, 104}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {park_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141596}},
    {park_calls_bind_script, 2, {{park_order, 0}, {-1, 16}}, {-1, 0}},
};
// End of reference cases kntxpypwkw.
// clang-format on

// clang-format off
// Reference cases, generated: set mpmhkwwzyh, 20 cases. Do not edit by hand.
enum GroundGuardBuffer : int8_t { ground_guard_unit, ground_guard_target, ground_guard_credit, ground_guard_subject, ground_guard_carrier, ground_guard_assisted, ground_guard_defn, ground_guard_tdef, ground_guard_motion, ground_guard_weapon, ground_guard_players, ground_guard_words, ground_guard_feature, ground_guard_anim, ground_guard_plot, ground_guard_scratch, ground_guard_queued, ground_guard_answers, ground_guard_order, ground_guard_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundGuardRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GroundGuardCase {
    const char* name{};
    GroundGuardRef unit_ref{};
    GroundGuardRef order_ref{};
    uint32_t command{};
    GroundGuardRef unit_motion{};
    GroundGuardRef unit_w0{};
    uint16_t unit_w0f{};
    GroundGuardRef unit_w1{};
    uint16_t unit_w1f{};
    GroundGuardRef unit_w2{};
    uint16_t unit_w2f{};
    GroundGuardRef unit_node{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_foot_x{};
    int16_t unit_foot_z{};
    uint16_t unit_heading{};
    GroundGuardRef unit_carrier{};
    GroundGuardRef unit_def{};
    GroundGuardRef unit_seat{};
    uint32_t unit_script{};
    uint32_t unit_machine{};
    uint32_t unit_cleared{};
    GroundGuardRef unit_credit{};
    uint32_t unit_occupy{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t unit_activity{};
    uint8_t unit_script_bits{};
    uint32_t unit_flags{};
    uint16_t unit_type{};
    GroundGuardRef target_motion{};
    GroundGuardRef target_w0{};
    uint16_t target_w0f{};
    GroundGuardRef target_w1{};
    uint16_t target_w1f{};
    GroundGuardRef target_w2{};
    uint16_t target_w2f{};
    GroundGuardRef target_node{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    int16_t target_foot_x{};
    int16_t target_foot_z{};
    uint16_t target_heading{};
    GroundGuardRef target_carrier{};
    GroundGuardRef target_def{};
    GroundGuardRef target_seat{};
    uint32_t target_script{};
    uint32_t target_machine{};
    uint32_t target_cleared{};
    GroundGuardRef target_credit{};
    uint32_t target_occupy{};
    /// Bit pattern.
    uint32_t target_build{};
    uint8_t target_activity{};
    uint8_t target_script_bits{};
    uint32_t target_flags{};
    uint16_t target_type{};
    GroundGuardRef credit_motion{};
    GroundGuardRef credit_w0{};
    uint16_t credit_w0f{};
    GroundGuardRef credit_w1{};
    uint16_t credit_w1f{};
    GroundGuardRef credit_w2{};
    uint16_t credit_w2f{};
    GroundGuardRef credit_node{};
    int32_t credit_pos_x{};
    int32_t credit_pos_y{};
    int32_t credit_pos_z{};
    int16_t credit_foot_x{};
    int16_t credit_foot_z{};
    uint16_t credit_heading{};
    GroundGuardRef credit_carrier{};
    GroundGuardRef credit_def{};
    GroundGuardRef credit_seat{};
    uint32_t credit_script{};
    uint32_t credit_machine{};
    uint32_t credit_cleared{};
    GroundGuardRef credit_credit{};
    uint32_t credit_occupy{};
    /// Bit pattern.
    uint32_t credit_build{};
    uint8_t credit_activity{};
    uint8_t credit_script_bits{};
    uint32_t credit_flags{};
    uint16_t credit_type{};
    GroundGuardRef subject_motion{};
    GroundGuardRef subject_w0{};
    uint16_t subject_w0f{};
    GroundGuardRef subject_w1{};
    uint16_t subject_w1f{};
    GroundGuardRef subject_w2{};
    uint16_t subject_w2f{};
    GroundGuardRef subject_node{};
    int32_t subject_pos_x{};
    int32_t subject_pos_y{};
    int32_t subject_pos_z{};
    int16_t subject_foot_x{};
    int16_t subject_foot_z{};
    uint16_t subject_heading{};
    GroundGuardRef subject_carrier{};
    GroundGuardRef subject_def{};
    GroundGuardRef subject_seat{};
    uint32_t subject_script{};
    uint32_t subject_machine{};
    uint32_t subject_cleared{};
    GroundGuardRef subject_credit{};
    uint32_t subject_occupy{};
    /// Bit pattern.
    uint32_t subject_build{};
    uint8_t subject_activity{};
    uint8_t subject_script_bits{};
    uint32_t subject_flags{};
    uint16_t subject_type{};
    GroundGuardRef carrier_motion{};
    GroundGuardRef carrier_w0{};
    uint16_t carrier_w0f{};
    GroundGuardRef carrier_w1{};
    uint16_t carrier_w1f{};
    GroundGuardRef carrier_w2{};
    uint16_t carrier_w2f{};
    GroundGuardRef carrier_node{};
    int32_t carrier_pos_x{};
    int32_t carrier_pos_y{};
    int32_t carrier_pos_z{};
    int16_t carrier_foot_x{};
    int16_t carrier_foot_z{};
    uint16_t carrier_heading{};
    GroundGuardRef carrier_carrier{};
    GroundGuardRef carrier_def{};
    GroundGuardRef carrier_seat{};
    uint32_t carrier_script{};
    uint32_t carrier_machine{};
    uint32_t carrier_cleared{};
    GroundGuardRef carrier_credit{};
    uint32_t carrier_occupy{};
    /// Bit pattern.
    uint32_t carrier_build{};
    uint8_t carrier_activity{};
    uint8_t carrier_script_bits{};
    uint32_t carrier_flags{};
    uint16_t carrier_type{};
    GroundGuardRef assisted_motion{};
    GroundGuardRef assisted_w0{};
    uint16_t assisted_w0f{};
    GroundGuardRef assisted_w1{};
    uint16_t assisted_w1f{};
    GroundGuardRef assisted_w2{};
    uint16_t assisted_w2f{};
    GroundGuardRef assisted_node{};
    int32_t assisted_pos_x{};
    int32_t assisted_pos_y{};
    int32_t assisted_pos_z{};
    int16_t assisted_foot_x{};
    int16_t assisted_foot_z{};
    uint16_t assisted_heading{};
    GroundGuardRef assisted_carrier{};
    GroundGuardRef assisted_def{};
    GroundGuardRef assisted_seat{};
    uint32_t assisted_script{};
    uint32_t assisted_machine{};
    uint32_t assisted_cleared{};
    GroundGuardRef assisted_credit{};
    uint32_t assisted_occupy{};
    /// Bit pattern.
    uint32_t assisted_build{};
    uint8_t assisted_activity{};
    uint8_t assisted_script_bits{};
    uint32_t assisted_flags{};
    uint16_t assisted_type{};
    GroundGuardRef defn_primary{};
    GroundGuardRef defn_secondary{};
    GroundGuardRef defn_special{};
    GroundGuardRef defn_none{};
    int16_t defn_foot_x{};
    int16_t defn_foot_z{};
    int32_t defn_water{};
    int32_t defn_road{};
    uint16_t defn_turn{};
    uint16_t defn_leash{};
    uint32_t defn_traits{};
    uint32_t defn_caps{};
    GroundGuardRef tdef_primary{};
    GroundGuardRef tdef_secondary{};
    GroundGuardRef tdef_special{};
    GroundGuardRef tdef_none{};
    int16_t tdef_foot_x{};
    int16_t tdef_foot_z{};
    int32_t tdef_water{};
    int32_t tdef_road{};
    uint16_t tdef_turn{};
    uint16_t tdef_leash{};
    uint32_t tdef_traits{};
    uint32_t tdef_caps{};
    uint16_t motion_word{};
    uint32_t weapon_flags{};
    uint8_t players_occupied{};
    uint32_t players_pitch{};
    uint32_t players_rows{};
    uint8_t players_allied0{};
    uint8_t players_allied1{};
    uint8_t players_live{};
    uint8_t players_status{};
    uint8_t players_index{};
    uint8_t players_occupied_b{};
    uint32_t players_pitch_b{};
    uint32_t players_rows_b{};
    uint8_t players_allied0_b{};
    uint8_t players_allied1_b{};
    uint8_t players_live_b{};
    uint8_t players_status_b{};
    uint8_t players_index_b{};
    uint32_t words_w0{};
    uint32_t words_w1{};
    uint32_t words_w2{};
    /// Bit pattern.
    uint32_t feature_energy{};
    uint32_t feature_decompose{};
    uint8_t feature_height{};
    uint16_t plot_feature{};
    uint8_t plot_back_z{};
    uint8_t plot_back_x{};
    uint16_t plot_marks{};
    uint16_t plot_feature_b{};
    uint8_t plot_back_z_b{};
    uint8_t plot_back_x_b{};
    uint16_t plot_marks_b{};
    uint8_t queued_kind{};
    uint8_t queued_state{};
    uint32_t queued_pieces{};
    uint32_t queued_wake{};
    uint32_t queued_bound{};
    GroundGuardRef queued_target{};
    uint32_t queued_link{};
    int32_t queued_pos_x{};
    int32_t queued_pos_y{};
    int32_t queued_pos_z{};
    int16_t queued_mark_x{};
    int16_t queued_mark_z{};
    int32_t queued_span_a{};
    int32_t queued_span_b{};
    int32_t queued_span_c{};
    int32_t queued_span_d{};
    int32_t queued_span_e{};
    int32_t queued_span_f{};
    int32_t queued_count{};
    int32_t queued_extra{};
    int32_t queued_limit{};
    uint32_t queued_marks{};
    uint32_t queued_next{};
    uint32_t answers_cell{};
    uint32_t answers_foot{};
    int32_t answers_fx{};
    int32_t answers_fy{};
    int32_t answers_fz{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_wake{};
    uint32_t order_bound{};
    GroundGuardRef order_target{};
    uint32_t order_link{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_span_a{};
    int32_t order_span_b{};
    int32_t order_span_c{};
    int32_t order_span_d{};
    int32_t order_span_e{};
    int32_t order_span_f{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_next{};
    int32_t game_tiles{};
    GroundGuardRef game_anims{};
    int32_t game_count{};
    GroundGuardRef game_features{};
    uint32_t game_tick{};
    GroundGuardRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into ground_guard_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ground_guard_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GroundGuardCase ground_guard_cases[] = {
    {"no target returns 5", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 5, false, 0, 0, 0, 0, 0},
    {"a dead target returns 5", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_tdef, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 5, false, 0, 0, 0, 0, 0},
    {"a held target returns 5", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16781312u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 5, false, 0, 0, 0, 0, 0},
    {"a carried unit returns 7", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {ground_guard_carrier, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 7, false, 0, 0, 0, 0, 0},
    {"a flying target returns 8", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 2048u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 8, false, 0, 0, 0, 0, 0},
    {"state 0 stores the near and far counts", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 1, false, 0, 0, 2, 0, 2},
    {"outside the slot queues a formation order", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 0, false, 0, 2, 1, 2, 5},
    {"outside the slot with a missed name returns 7", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 7, false, 0, 3, 1, 7, 6},
    {"a marked slot with a zero die rewrites the squad", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 134217728u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 4u, 2, true, 67228u, 4, 0, 13, 3},
    {"state 2 waits one tick", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 2u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 4, false, 0, 4, 4, 16, 1},
    {"state 3 returns 7", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 3u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 7, false, 0, 8, 0, 17, 1},
    {"guard reach engages the credited unit", {ground_guard_unit, 0}, {ground_guard_order, 0}, 16u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 17367040u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {ground_guard_credit, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 272}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {ground_guard_words, 8}, 1, 1, 0, 0, 0u, 10u, 268435456u, 288u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 1u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 3, false, 0, 8, 0, 18, 2},
    {"assisting itself waits", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {ground_guard_queued, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 0u, 0u, 0u, 0u, {ground_guard_unit, 0}, 0u, 4, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 524288u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 32u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 2, true, 16807u, 8, 4, 20, 4},
    {"help clears the pieces then sleeps", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {ground_guard_queued, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 0u, 0u, 0u, 0u, {ground_guard_assisted, 0}, 0u, 4, 1, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 524288u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 32u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 2, false, 0, 12, 3, 24, 10},
    {"a category bit notes the primary slot", {ground_guard_unit, 0}, {ground_guard_order, 0}, 16u, {-1, 0}, {ground_guard_weapon, 0}, 4u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 17301504u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {ground_guard_credit, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 272}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 16u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {ground_guard_words, 0}, {ground_guard_words, 0}, {ground_guard_words, 4}, {ground_guard_words, 8}, 1, 1, 0, 0, 0u, 10u, 65536u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 65536u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 2, true, 16807u, 15, 4, 34, 5},
    {"only the selected weapon slot is noted", {ground_guard_unit, 0}, {ground_guard_order, 0}, 16u, {-1, 0}, {ground_guard_weapon, 0}, 4u, {-1, 0}, 0u, {ground_guard_weapon, 0}, 4u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 2164785152u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {ground_guard_credit, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 272}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 16u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {ground_guard_words, 0}, {ground_guard_words, 0}, {ground_guard_words, 4}, {ground_guard_words, 8}, 1, 1, 0, 0, 0u, 10u, 65536u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 65536u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 2, true, 16807u, 19, 4, 39, 5},
    {"the fire order notes a clear weapon", {ground_guard_unit, 0}, {ground_guard_order, 0}, 16u, {-1, 0}, {ground_guard_weapon, 0}, 4u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 17301504u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {ground_guard_credit, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 272}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 16u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {ground_guard_words, 0}, {ground_guard_words, 0}, {ground_guard_words, 4}, {ground_guard_words, 8}, 1, 1, 0, 0, 0u, 10u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 65536u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 2, true, 16807u, 23, 4, 44, 5},
    {"the second slot uses the secondary table", {ground_guard_unit, 0}, {ground_guard_order, 0}, 16u, {-1, 0}, {-1, 0}, 0u, {ground_guard_weapon, 0}, 4u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 17301504u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {ground_guard_credit, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 272}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 16u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {ground_guard_words, 8}, {ground_guard_words, 0}, {ground_guard_words, 4}, {ground_guard_words, 8}, 1, 1, 0, 0, 0u, 10u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 65536u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 2, true, 16807u, 27, 4, 49, 5},
    {"a far guard faces across the long distance", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 1073741823, 46337, 605, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 1000u, 10u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16384, 16384, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 2, false, 0, 31, 3, 54, 7},
    {"a near guard waits and places the ring", {ground_guard_unit, 0}, {ground_guard_order, 0}, 0u, {ground_guard_motion, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {ground_guard_defn, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 1, 1, 0u, {-1, 0}, {ground_guard_tdef, 0}, {ground_guard_players, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 16777216u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0x00000000u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 10u, 0u, 2048u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 1, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0x00000000u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0u, 0u, 0, 0, 0, 0u, 1u, 0u, 0u, 0u, {ground_guard_target, 0}, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0u, 0u, 64, {ground_guard_anim, 0}, 1, {ground_guard_feature, 0}, 1000u, {ground_guard_game, 0}, 1u, 2, true, 16807u, 34, 4, 61, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GroundGuardChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GroundGuardChange ground_guard_changes[] = {
    {ground_guard_order, 78, 0x40},
    {ground_guard_order, 82, 0x70},
    {ground_guard_order, 93, 0x08},
    {ground_guard_order, 93, 0x08},
    {ground_guard_order, 5, 0x01},
    {ground_guard_order, 6, 0x01},
    {ground_guard_order, 10, 0xe9},
    {ground_guard_order, 11, 0x03},
    {ground_guard_order, 6, 0x39},
    {ground_guard_order, 7, 0x07},
    {ground_guard_order, 10, 0xfe},
    {ground_guard_order, 11, 0x03},
    {ground_guard_order, 6, 0x01},
    {ground_guard_order, 10, 0xe9},
    {ground_guard_order, 11, 0x03},
    {ground_guard_order, 6, 0x19},
    {ground_guard_order, 7, 0x07},
    {ground_guard_order, 10, 0xfe},
    {ground_guard_order, 11, 0x03},
    {ground_guard_order, 6, 0x19},
    {ground_guard_order, 7, 0x07},
    {ground_guard_order, 10, 0xfe},
    {ground_guard_order, 11, 0x03},
    {ground_guard_order, 6, 0x19},
    {ground_guard_order, 7, 0x07},
    {ground_guard_order, 10, 0xfe},
    {ground_guard_order, 11, 0x03},
    {ground_guard_order, 6, 0x19},
    {ground_guard_order, 7, 0x07},
    {ground_guard_order, 10, 0xfe},
    {ground_guard_order, 11, 0x03},
    {ground_guard_order, 6, 0x01},
    {ground_guard_order, 10, 0xe9},
    {ground_guard_order, 11, 0x03},
    {ground_guard_order, 6, 0x19},
    {ground_guard_order, 7, 0x07},
    {ground_guard_order, 10, 0xfe},
    {ground_guard_order, 11, 0x03},
};
enum GroundGuardCalled : uint8_t { ground_guard_calls_activity, ground_guard_calls_feature_at, ground_guard_calls_chatter, ground_guard_calls_plot_at, ground_guard_calls_ready, ground_guard_calls_start_script, ground_guard_calls_bind_rect, ground_guard_calls_clear_busy, ground_guard_calls_set_busy, ground_guard_calls_ground, ground_guard_calls_heading, ground_guard_calls_alloc, ground_guard_calls_kind_name, ground_guard_calls_construct, ground_guard_calls_queue, ground_guard_calls_gate, ground_guard_calls_burst, ground_guard_calls_send_feature, ground_guard_calls_nearest, ground_guard_calls_choose, ground_guard_calls_aim, ground_guard_calls_within, ground_guard_calls_destroy, ground_guard_calls_release, ground_guard_calls_reach, ground_guard_calls_step_motion, ground_guard_calls_prepare, ground_guard_calls_detach, ground_guard_calls_place, ground_guard_calls_bind_script, ground_guard_calls_rewrite, ground_guard_calls_delay_pair, ground_guard_calls_weapon_unit, ground_guard_calls_blocked, ground_guard_calls_clear, ground_guard_calls_note, ground_guard_calls_link_a, ground_guard_calls_link_b, ground_guard_calls_find };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroundGuardCall {
    GroundGuardCalled called{};
    uint8_t argument_count{};
    GroundGuardRef arguments[13]{};
    GroundGuardRef result{};
};
inline constexpr GroundGuardCall ground_guard_calls[] = {
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {ground_guard_calls_set_busy, 2, {{ground_guard_unit, 0}, {-1, 3}}, {-1, 0}},
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 1}},
    {ground_guard_calls_alloc, 1, {{-1, 114}}, {ground_guard_scratch, 0}},
    {ground_guard_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141520}},
    {ground_guard_calls_construct, 13, {{ground_guard_scratch, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967293}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {ground_guard_scratch, 0}},
    {ground_guard_calls_queue, 2, {{ground_guard_unit, 0}, {ground_guard_scratch, 0}}, {-1, 0}},
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 1}},
    {ground_guard_calls_alloc, 1, {{-1, 114}}, {ground_guard_scratch, 0}},
    {ground_guard_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141520}},
    {ground_guard_calls_construct, 13, {{ground_guard_scratch, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967293}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {ground_guard_scratch, 0}},
    {ground_guard_calls_destroy, 1, {{ground_guard_scratch, 0}}, {-1, 0}},
    {ground_guard_calls_release, 1, {{ground_guard_scratch, 0}}, {-1, 0}},
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 1}},
    {ground_guard_calls_rewrite, 1, {{ground_guard_unit, 0}}, {-1, 0}},
    {ground_guard_calls_delay_pair, 2, {{ground_guard_unit, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {ground_guard_calls_reach, 6, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {ground_guard_calls_link_a, 2, {{ground_guard_unit, 0}, {ground_guard_target, 0}}, {-1, 0}},
    {ground_guard_calls_link_b, 2, {{ground_guard_unit, 0}, {ground_guard_target, 0}}, {-1, 0}},
    {ground_guard_calls_place, 4, {{ground_guard_order, 0}, {ground_guard_target, 104}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {ground_guard_calls_link_a, 2, {{ground_guard_unit, 0}, {ground_guard_target, 0}}, {-1, 0}},
    {ground_guard_calls_link_b, 2, {{ground_guard_unit, 0}, {ground_guard_target, 0}}, {-1, 0}},
    {ground_guard_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141627}},
    {ground_guard_calls_link_b, 2, {{ground_guard_unit, 0}, {ground_guard_assisted, 0}}, {-1, 1}},
    {ground_guard_calls_prepare, 2, {{ground_guard_order, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141608}},
    {ground_guard_calls_alloc, 1, {{-1, 114}}, {ground_guard_scratch, 0}},
    {ground_guard_calls_construct, 13, {{ground_guard_scratch, 0}, {-1, 11}, {ground_guard_assisted, 0}, {ground_guard_queued, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {ground_guard_scratch, 0}},
    {ground_guard_calls_queue, 2, {{ground_guard_unit, 0}, {ground_guard_scratch, 0}}, {-1, 0}},
    {ground_guard_calls_reach, 6, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_weapon_unit, 2, {{ground_guard_unit, 0}, {-1, 0}}, {ground_guard_credit, 0}},
    {ground_guard_calls_blocked, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_clear, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 0}}, {-1, 1}},
    {ground_guard_calls_note, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_reach, 6, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_weapon_unit, 2, {{ground_guard_unit, 0}, {-1, 2}}, {ground_guard_credit, 0}},
    {ground_guard_calls_blocked, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 2}}, {-1, 0}},
    {ground_guard_calls_clear, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 2}}, {-1, 1}},
    {ground_guard_calls_note, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 2}}, {-1, 0}},
    {ground_guard_calls_reach, 6, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_weapon_unit, 2, {{ground_guard_unit, 0}, {-1, 0}}, {ground_guard_credit, 0}},
    {ground_guard_calls_blocked, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_clear, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 0}}, {-1, 1}},
    {ground_guard_calls_note, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_reach, 6, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_guard_calls_weapon_unit, 2, {{ground_guard_unit, 0}, {-1, 1}}, {ground_guard_credit, 0}},
    {ground_guard_calls_blocked, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 1}}, {-1, 0}},
    {ground_guard_calls_clear, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 1}}, {-1, 1}},
    {ground_guard_calls_note, 3, {{ground_guard_unit, 0}, {ground_guard_credit, 0}, {-1, 1}}, {-1, 0}},
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {ground_guard_calls_link_a, 2, {{ground_guard_unit, 0}, {ground_guard_target, 0}}, {-1, 0}},
    {ground_guard_calls_link_b, 2, {{ground_guard_unit, 0}, {ground_guard_target, 0}}, {-1, 0}},
    {ground_guard_calls_alloc, 1, {{-1, 114}}, {ground_guard_scratch, 0}},
    {ground_guard_calls_kind_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141520}},
    {ground_guard_calls_construct, 13, {{ground_guard_scratch, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 16384}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {ground_guard_scratch, 0}},
    {ground_guard_calls_queue, 2, {{ground_guard_unit, 0}, {ground_guard_scratch, 0}}, {-1, 0}},
    {ground_guard_calls_within, 3, {{ground_guard_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {ground_guard_calls_link_a, 2, {{ground_guard_unit, 0}, {ground_guard_target, 0}}, {-1, 0}},
    {ground_guard_calls_link_b, 2, {{ground_guard_unit, 0}, {ground_guard_target, 0}}, {-1, 0}},
    {ground_guard_calls_place, 4, {{ground_guard_order, 0}, {ground_guard_target, 104}, {-1, 5}, {-1, 0}}, {-1, 0}},
};
// End of reference cases mpmhkwwzyh.
// clang-format on

template <typename Enumeration>
constexpr int id(Enumeration value) {
    return static_cast<int>(value);
}

enum Buffer : int {
    b_unit,
    b_target,
    b_credit,
    b_subject,
    b_carrier,
    b_assisted,
    b_defn,
    b_tdef,
    b_motion,
    b_weapon,
    b_players,
    b_words,
    b_feature,
    b_anim,
    b_plot,
    b_scratch,
    b_queued,
    b_answers,
    b_order,
    b_game,
};

enum Called : int {
    c_activity,
    c_feature_at,
    c_chatter,
    c_plot_at,
    c_ready,
    c_start_script,
    c_bind_rect,
    c_clear_busy,
    c_set_busy,
    c_ground,
    c_heading,
    c_alloc,
    c_kind_name,
    c_construct,
    c_queue,
    c_gate,
    c_burst,
    c_send_feature,
    c_nearest,
    c_choose,
    c_aim,
    c_within,
    c_destroy,
    c_release,
    c_reach,
    c_step_motion,
    c_prepare,
    c_detach,
    c_place,
    c_bind_script,
    c_rewrite,
    c_delay_pair,
    c_weapon_unit,
    c_blocked,
    c_clear,
    c_note,
    c_link_a,
    c_link_b,
    c_weapon_slot,
    c_nearby,
};

static_assert(id(feature_reclaim_unit) == id(b_unit) && id(feature_reclaim_order) == id(b_order));
static_assert(id(area_reclaim_unit) == id(b_unit) && id(stand_by_game) == id(b_game));
static_assert(id(wander_queued) == id(b_queued) && id(park_plot) == id(b_plot));
static_assert(
    id(ground_guard_answers) == id(b_answers) && id(ground_guard_scratch) == id(b_scratch)
);
static_assert(id(feature_reclaim_calls_activity) == id(c_activity));
static_assert(
    id(stand_by_calls_weapon_slot) == id(c_weapon_slot) && id(stand_by_calls_nearby) == id(c_nearby)
);
static_assert(
    id(wander_calls_weapon_slot) == id(c_weapon_slot) && id(wander_calls_nearby) == id(c_nearby)
);
static_assert(id(ground_guard_calls_reach) == id(c_reach));
static_assert(id(park_calls_place) == id(c_place) && id(wander_calls_aim) == id(c_aim));
static_assert(id(stand_by_calls_kind_name) == id(c_kind_name));
static_assert(offsetof(KingdomsOrder, target) == 0x16 && offsetof(KingdomsOrder, pos_x) == 0x22);
static_assert(offsetof(KingdomsOrder, marks) == 0x5a && offsetof(KingdomsUnit, pos_x) == 0x68);
static_assert(sizeof(KingdomsOrder) == orders::order_bytes);

constexpr uint32_t first_unit_token = 0x1000;
constexpr uint32_t unit_stride = 0x138;
constexpr uint32_t order_capacity = 16;
constexpr uint32_t slot_order = 1;
constexpr uint32_t slot_queued = 7;
constexpr uint32_t slot_drop = order_capacity - 1;
constexpr uint32_t goal_slots = 4;
constexpr int max_rows = 64;
constexpr int max_pushed = 16;
constexpr int max_goals = 8;
constexpr int unit_count = 6;
constexpr int word_count = 8;

/// A position the program logged for one aim or ring. The two wander draws are separate
/// statements, far then near; swapping them changes this point and the comparison fails.
struct PointExpect {
    const char* name{};
    int32_t x{};
    int32_t z{};
};

inline constexpr PointExpect point_expects[] = {
    {"state 1 clamps z to its own corner", 200, 20},
    {"state 1 keeps a point inside the rectangle", 200, 40},
    {"state 1 clamps z up to the low corner", 200, 30},
    {"a subject on the leash is not followed", static_cast<int32_t>(0xfffe0d90u), 0x00062498},
    {"an armed subject exactly on the leash is not followed",
     static_cast<int32_t>(0xfffe0d90u),
     0x00062498},
    {"wander draws far then near", 0x02f7de00, 0x018a3fc0},
    {"a finished unit on another carrier does not return 5", 10, 12},
    {"without a next order the step continues", 0, 0},
    {"a limit equal to the dice continues", 0, 0},
    {"assisting itself waits", 0, 0},
    {"a near guard waits and places the ring", 0, 0},
};

struct Val {
    int buffer{};
    int64_t offset{};
};

struct Row {
    int routine{};
    int argument_count{};
    Val argument[13]{};
    Val result{};
};

struct GoalLog {
    int kind{};
    int32_t x{};
    int32_t z{};
    uint32_t radius{};
    uint32_t extra{};
    uint32_t first{};
    uint32_t second{};
};

struct Answers {
    uint32_t cell{};
    uint32_t foot{};
    int32_t fx{};
    int32_t fy{};
    int32_t fz{};
};

struct World {
    KingdomsGame game{};
    KingdomsUnitDef defs[2]{};
    KingdomsPlayer players[2]{};
    KingdomsOrder orders[order_capacity]{};
    uint8_t order_in_use[order_capacity]{};
    orders::OrderStore store{};
    uint8_t goal_bytes[goal_slots * orders::goal_slot_bytes]{};
    uint8_t goal_in_use[goal_slots]{};
    orders::GoalStore goals{};
    orders::ScriptKind script{};
    KingdomsFeature features[8]{};
    oa::kingdoms::sim::features::FeatureAnimation anims[8]{};
    KingdomsWeapon weapons[2]{};
    uint32_t words[word_count]{};
    oa::kingdoms::sim::map::MapPlot plots[2]{};
    Answers answers{};
    uint16_t sight[128 * 128]{};
    orders::NearbyHooks nearby{};
    orders::SeatPicture picture{};
    orders::SeatPicture* seats[orders::k_seat_count]{};
    KingdomsUnit* candidate{};
    KingdomsUnit* gathered_unit{};
    orders::NearbyUnitList gathered{};
    uint32_t pick_state{};
    const Row* nearby_call{};
    int range_calls{};
    KingdomsUnit* picked{};
    KingdomsUnit* rewritten{};
    orders::OrderQueueEnv queue{};
    orders::OrderQueueHooks queue_hooks{};
    orders::OrderChoiceHooks choice{};
    orders::OrderChoiceView choice_view{};
    orders::IssueOrderHooks issue{};
    orders::ReclaimHooks hooks{};
    orders::ReclaimEnv env{};
    uint32_t random_state = 1;
    uint16_t motion_word = 0;
    uint32_t command = 0;
    Row rows[max_rows]{};
    int row_count = 0;
    int cursor = 0;
    bool bad = false;
    // The slot pool can start on an odd byte. Exercise the ring and approach
    // calls with a packed unit immediately after the status byte.
    KingdomsUnit units[unit_count]{};
    const char* name = "";
    uint8_t pushed[max_pushed]{};
    int push_count = 0;
    int push_read = 0;
    GoalLog goal_logs[max_goals]{};
    int goal_count = 0;
    int32_t headings[8]{};
    int heading_count = 0;
    uint8_t before_use[order_capacity]{};
};

World* g = nullptr;

uint32_t token_of(int index) {
    return first_unit_token + static_cast<uint32_t>(index) * unit_stride;
}

bool is_deferred(int routine) {
    return routine == c_activity || routine == c_heading || routine == c_alloc ||
           routine == c_construct || routine == c_queue || routine == c_choose ||
           routine == c_aim || routine == c_destroy || routine == c_release || routine == c_reach ||
           routine == c_place || routine == c_bind_script || routine == c_bind_rect;
}

void fail(const char* what) {
    std::fprintf(stderr, "case \"%s\": %s\n", g->name, what);
    g->bad = true;
    OA_CHECK(false);
}

void drain_deferred() {
    while (g->cursor < g->row_count && is_deferred(g->rows[g->cursor].routine))
        ++g->cursor;
}

const Row* take(int routine) {
    while (g->cursor < g->row_count && is_deferred(g->rows[g->cursor].routine))
        ++g->cursor;
    if (g->cursor >= g->row_count || g->rows[g->cursor].routine != routine) {
        fail("a call the program did not make, or made out of order");
        return nullptr;
    }
    return &g->rows[g->cursor++];
}

Val val_of(const void* pointer) {
    if (pointer == nullptr)
        return {-1, 0};
    const auto* bytes = static_cast<const uint8_t*>(pointer);
    for (int index = 0; index < unit_count; ++index) {
        const auto* base = reinterpret_cast<const uint8_t*>(&g->units[index]);
        if (bytes >= base && bytes < base + sizeof(KingdomsUnit))
            return {b_unit + index, bytes - base};
    }
    const auto* order_base = reinterpret_cast<const uint8_t*>(&g->orders[slot_order]);
    if (bytes >= order_base && bytes < order_base + sizeof(KingdomsOrder))
        return {b_order, bytes - order_base};
    const auto* queued_base = reinterpret_cast<const uint8_t*>(&g->orders[slot_queued]);
    if (bytes >= queued_base && bytes < queued_base + sizeof(KingdomsOrder))
        return {b_queued, bytes - queued_base};
    for (uint32_t slot = 0; slot < order_capacity; ++slot) {
        if (slot == slot_order || slot == slot_queued)
            continue;
        const auto* base = reinterpret_cast<const uint8_t*>(&g->orders[slot]);
        if (bytes >= base && bytes < base + sizeof(KingdomsOrder))
            return {b_scratch, bytes - base};
    }
    const auto* plot_base = reinterpret_cast<const uint8_t*>(&g->plots[0]);
    if (bytes >= plot_base && bytes < plot_base + sizeof(g->plots))
        return {b_plot, bytes - plot_base};
    const auto* answer_base = reinterpret_cast<const uint8_t*>(&g->answers);
    if (bytes >= answer_base && bytes < answer_base + sizeof(g->answers))
        return {b_answers, bytes - answer_base};
    const auto* word_base = reinterpret_cast<const uint8_t*>(g->words);
    if (bytes >= word_base && bytes < word_base + sizeof(g->words))
        return {b_words, bytes - word_base};
    if (pointer == &g->defs[0])
        return {b_defn, 0};
    if (pointer == &g->defs[1])
        return {b_tdef, 0};
    if (pointer == &g->players[0])
        return {b_players, 0};
    if (pointer == &g->players[1])
        return {b_players, 0x110};
    if (pointer == &g->features[0])
        return {b_feature, 0};
    if (pointer == &g->anims[0])
        return {b_anim, 0};
    if (pointer == &g->game)
        return {b_game, 0};
    if (pointer == &g->weapons[1])
        return {b_weapon, 0};
    return {-9, 0};
}

Val number(uint32_t value) {
    return {-1, static_cast<int64_t>(value)};
}

bool same(const Val& expected, const Val& actual) {
    if (expected.buffer == -2 || expected.buffer == -3)
        return true;
    // The motion argument is the token 1. The recording names the motion buffer.
    if (expected.buffer == b_motion && expected.offset == 0 && actual.buffer == -1 &&
        actual.offset == 1)
        return true;
    // Detach is called on the order. The recording names the target link.
    if (expected.buffer == b_order && expected.offset == 0x12 && actual.buffer == b_order &&
        actual.offset == 0)
        return true;
    return expected.buffer == actual.buffer && expected.offset == actual.offset;
}

void check_argument(const Row& row, int index, const Val& actual) {
    if (index >= row.argument_count || !same(row.argument[index], actual)) {
        const Val expected = index < row.argument_count ? row.argument[index] : Val{-8, 0};
        std::fprintf(
            stderr,
            "  argument %d expected %d:%lld actual %d:%lld\n",
            index,
            expected.buffer,
            static_cast<long long>(expected.offset),
            actual.buffer,
            static_cast<long long>(actual.offset)
        );
        fail("an argument differs from the recorded call");
    }
}

uint32_t result_u32(const Row* row) {
    if (row == nullptr || row->result.buffer != -1)
        return 0;
    return static_cast<uint32_t>(row->result.offset);
}

KingdomsUnit* unit_from_buffer(int buffer) {
    if (buffer < b_unit || buffer > b_assisted)
        return nullptr;
    return &g->units[buffer - b_unit];
}

KingdomsUnit* result_unit(const Row* row) {
    if (row == nullptr)
        return nullptr;
    return unit_from_buffer(row->result.buffer);
}

const oa::kingdoms::sim::map::MapPlot* result_plot(const Row* row) {
    if (row == nullptr || row->result.buffer != b_plot)
        return nullptr;
    if (row->result.offset == 0)
        return &g->plots[0];
    if (row->result.offset == 14)
        return &g->plots[1];
    fail("a plot result the case does not state");
    return nullptr;
}

KingdomsUnit* unit_by_token(uint32_t token) {
    if (token < first_unit_token)
        return nullptr;
    const uint32_t delta = token - first_unit_token;
    if (delta % unit_stride != 0)
        return nullptr;
    const uint32_t index = delta / unit_stride;
    if (index >= static_cast<uint32_t>(unit_count))
        return nullptr;
    return &g->units[index];
}

const KingdomsUnitDef* def_by_token(uint32_t token) {
    if (token == 0)
        return &g->defs[0];
    if (token == 1)
        return &g->defs[1];
    return nullptr;
}

KingdomsPlayer* player_by_token(uint32_t token) {
    if (token == 1)
        return &g->players[0];
    if (token == 2)
        return &g->players[1];
    return nullptr;
}

bool allocated_name(const char* name) {
    return std::strcmp(name, "FacingNoFormation") == 0 ||
           std::strcmp(name, "Move_Ground_FormationStandby") == 0 ||
           std::strcmp(name, "Move_Ground_Formation") == 0 || std::strcmp(name, "Facing") == 0;
}

uint8_t kind_of(const char* name) {
    if (name == nullptr)
        return 0;
    if (std::strcmp(name, "FacingNoFormation") == 0)
        return 21;
    if (std::strcmp(name, "Move_Ground_FormationStandby") == 0)
        return 22;
    if (std::strcmp(name, "Move_Ground_Formation") == 0)
        return 23;
    if (std::strcmp(name, "Facing") == 0)
        return 24;
    if (std::strcmp(name, "HelpBuild") == 0 || std::strcmp(name, "HELPBUILD") == 0 ||
        std::strcmp(name, "MobileBuild") == 0 || std::strcmp(name, "BuildingBuild") == 0)
        return 11;
    if (std::strcmp(name, "RepairUnit") == 0)
        return 13;
    if (std::strcmp(name, "VTOL_MOVE") == 0)
        return 16;
    if (std::strcmp(name, "RECLAIM") == 0)
        return 12;
    if (std::strcmp(name, "ATTACK_KAMIKAZE") == 0)
        return 9;
    if (std::strcmp(name, "MOVE_GROUND") == 0)
        return 4;
    return 0;
}

void push_kind(uint8_t kind) {
    if (g->push_count >= max_pushed) {
        fail("more names than the case looks up");
        return;
    }
    g->pushed[g->push_count++] = kind;
}

uint8_t hook_kind_for_name(void*, const char* name) {
    const Row* row = take(c_kind_name);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, Val{-2, 0});
    check_argument(*row, 1, Val{-3, 0});
    if (name != nullptr && allocated_name(name)) {
        if (g->store.cursor != 2 || g->order_in_use[2] == 0)
            fail("the name was looked up before the order was taken");
    }
    uint8_t kind = 0;
    if (g->name == nullptr || std::strstr(g->name, "miss") == nullptr)
        kind = kind_of(name);
    push_kind(kind);
    return kind;
}

uint8_t hook_script_index(void*, const char* name) {
    return kind_of(name);
}

const orders::ScriptKind* hook_script_at(void*, uint8_t) {
    g->script = orders::ScriptKind{};
    return &g->script;
}

KingdomsPlayer* hook_player_from_ref(void*, oa_ref32 seat) {
    return player_by_token(seat);
}

const KingdomsUnitDef* hook_unit_definition(void*, oa_ref32 def) {
    return def_by_token(def);
}

void hook_replace_goal(void*, KingdomsOrder&, uint32_t) {
}

uint32_t hook_motion_goal(void*, const KingdomsUnit&) {
    return 0;
}

void hook_release_goal(void*, uint32_t, int32_t) {
}

void hook_release_piece(void*, uint32_t) {
}

void hook_script_piece(void*, uint32_t, KingdomsUnit*, KingdomsOrder&, int32_t) {
}

void hook_signal_effect(void*, KingdomsUnit&, int32_t) {
}

void hook_drop_marked(void*, KingdomsUnit&, int32_t) {
}

uint32_t
hook_make_circle(void*, uint32_t storage, KingdomsOrder&, int32_t x, int32_t z, uint32_t extra) {
    if (g->goal_count < max_goals)
        g->goal_logs[g->goal_count++] = GoalLog{0, x, z, 0, extra, 0, 0};
    return storage;
}

uint32_t hook_make_ring(
    void*, uint32_t storage, KingdomsOrder&, int32_t x, int32_t z, uint32_t radius, uint32_t extra
) {
    if (g->goal_count < max_goals)
        g->goal_logs[g->goal_count++] = GoalLog{1, x, z, radius, extra, 0, 0};
    return storage;
}

uint32_t hook_make_rect(void*, uint32_t storage, KingdomsOrder&, uint32_t first, uint32_t second) {
    if (g->goal_count < max_goals)
        g->goal_logs[g->goal_count++] = GoalLog{2, 0, 0, 0, 0, first, second};
    return storage;
}

int32_t hook_find_script(void*, KingdomsUnit&, const char*) {
    return 0;
}

void hook_queue_start_script(
    void*,
    KingdomsUnit&,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t word,
    int32_t,
    int32_t,
    int32_t
) {
    if (g->heading_count < 8)
        g->headings[g->heading_count++] = word;
}

void hook_send_script_call(void*, uint32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t) {
}

uint32_t hook_feature_gate(void*, const oa::kingdoms::sim::map::MapPlot*) {
    return 0;
}

uint32_t hook_feature_can_reclaim(void*, const oa::kingdoms::sim::map::MapPlot*) {
    if (g->name != nullptr && std::strcmp(g->name, "a different cell queues the follow-up") == 0)
        return 1;
    return 0;
}

const KingdomsUnitDef* hook_choice_definition(void*, const KingdomsUnit& unit) {
    return def_by_token(unit.def);
}

KingdomsPlayer* hook_choice_seat(void*, const KingdomsUnit& unit) {
    return player_by_token(unit.seat);
}

int32_t hook_choice_zero(void*, const KingdomsUnit&, const KingdomsUnit&) {
    return 0;
}

int32_t hook_local_builders(void*, int32_t) {
    return 0;
}

void hook_issue_start(void*, oa_ref32, const char*, int32_t, int32_t) {
}

void hook_walk(void*, KingdomsUnit&, int32_t) {
}

void hook_notice(void*, uint32_t, const orders::ActivityNotice&) {
}

void hook_prepare(void*, KingdomsOrder& order, int32_t value) {
    const Row* row = take(c_prepare);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&order));
    check_argument(*row, 1, number(static_cast<uint32_t>(value)));
}

int32_t hook_gate(void*, KingdomsUnit& unit, KingdomsOrder& order, uint32_t value) {
    const Row* row = take(c_gate);
    if (row != nullptr) {
        check_argument(*row, 0, val_of(&unit));
        check_argument(*row, 1, val_of(&order));
        check_argument(*row, 2, number(value));
    }
    int32_t result = 2;
    if ((unit.script_bits & 1u) != 0) {
        result = 1;
    } else {
        order.pieces = value | 4u;
        result = 2;
    }
    if (row != nullptr && result_u32(row) != static_cast<uint32_t>(result))
        fail("the gate returned a different word than the program");
    return result;
}

void hook_start_script(void*, uint32_t script, const char*, int32_t zero, int32_t one) {
    const Row* row = take(c_start_script);
    if (row == nullptr)
        return;
    check_argument(*row, 0, number(script));
    check_argument(*row, 1, Val{-3, 0});
    check_argument(*row, 2, number(static_cast<uint32_t>(zero)));
    check_argument(*row, 3, number(static_cast<uint32_t>(one)));
}

void hook_chatter(void*, KingdomsUnit& unit, const char*) {
    const Row* row = take(c_chatter);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, Val{-3, 0});
}

void hook_burst(void*, uint32_t machine, int32_t first, int32_t second) {
    const Row* row = take(c_burst);
    if (row == nullptr)
        return;
    check_argument(*row, 0, number(machine));
    check_argument(*row, 1, number(static_cast<uint32_t>(first)));
    check_argument(*row, 2, number(static_cast<uint32_t>(second)));
}

void hook_send_feature(void*, KingdomsUnit& unit, const int32_t* point) {
    const Row* row = take(c_send_feature);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(point));
}

void hook_clear_busy(void*, KingdomsUnit& unit, uint8_t which) {
    const Row* row = take(c_clear_busy);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(which));
}

void hook_set_busy(void*, KingdomsUnit& unit, uint8_t which) {
    const Row* row = take(c_set_busy);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(which));
}

uint16_t hook_feature_at(void*, const int32_t* point, uint32_t* cell, uint32_t* footprint) {
    const Row* row = take(c_feature_at);
    if (row != nullptr) {
        check_argument(*row, 0, val_of(point));
        check_argument(*row, 1, Val{-2, 0});
        check_argument(*row, 2, Val{-2, 0});
    }
    if (cell != nullptr)
        *cell = g->answers.cell;
    if (footprint != nullptr)
        *footprint = g->answers.foot;
    return static_cast<uint16_t>(result_u32(row));
}

const oa::kingdoms::sim::map::MapPlot* hook_plot_at(void*, const int32_t* point) {
    const Row* row = take(c_plot_at);
    if (row == nullptr)
        return nullptr;
    check_argument(*row, 0, val_of(point));
    return result_plot(row);
}

uint8_t hook_ready(void*, const oa::kingdoms::sim::map::MapPlot* plot) {
    const Row* row = take(c_ready);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(plot));
    return static_cast<uint8_t>(result_u32(row));
}

int32_t hook_ground(void*, const int32_t* point) {
    const Row* row = take(c_ground);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(point));
    return static_cast<int32_t>(result_u32(row));
}

void hook_store_time(void*, oa::kingdoms::sim::features::FeatureAnimation& anim, uint32_t time) {
    auto* bytes = reinterpret_cast<uint8_t*>(&anim);
    std::memcpy(bytes + 0x3c, &time, sizeof time);
}

int32_t hook_nearest(
    void*, KingdomsUnit& unit, const int32_t* minimum, const int32_t* maximum, int32_t* out
) {
    const Row* row = take(c_nearest);
    if (row != nullptr) {
        check_argument(*row, 0, val_of(&unit));
        check_argument(*row, 1, val_of(minimum));
        check_argument(*row, 2, val_of(maximum));
        check_argument(*row, 3, Val{-2, 0});
    }
    if (out != nullptr && row != nullptr && result_u32(row) != 0) {
        out[0] = g->answers.fx;
        out[1] = g->answers.fy;
        out[2] = g->answers.fz;
    }
    return static_cast<int32_t>(result_u32(row));
}

int32_t hook_within(void*, KingdomsUnit& unit, int32_t mode, int32_t limit) {
    const Row* row = take(c_within);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(static_cast<uint32_t>(mode)));
    check_argument(*row, 2, number(static_cast<uint32_t>(limit)));
    return static_cast<int32_t>(result_u32(row));
}

void hook_step_motion(void*, uint32_t motion) {
    const Row* row = take(c_step_motion);
    if (row == nullptr)
        return;
    check_argument(*row, 0, number(motion));
}

uint16_t hook_motion_word(void*, uint32_t) {
    return g->motion_word;
}

uint32_t hook_weapon_slot(void*, KingdomsUnit& unit) {
    const Row* row = take(c_weapon_slot);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    g->nearby_call = take(c_nearby);
    return result_u32(row);
}

void hook_rewrite(void*, KingdomsUnit& unit) {
    const Row* row = take(c_rewrite);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    // The drop follows the rewrite. A zero flag keeps the marked successor.
    g->rewritten = &unit;
    unit.node_list = slot_drop;
    g->order_in_use[slot_drop] = 1;
    g->orders[slot_drop].next = slot_queued;
    g->orders[slot_queued].marks |= orders::k_piece_keep;
}

void check_drop(KingdomsUnit& unit) {
    const Row* row = take(c_delay_pair);
    if (row == nullptr)
        return;
    if (g->order_in_use[slot_drop] != 0 || unit.node_list != slot_queued)
        fail("the squad rewrite did not drop the first order and keep its successor");
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(g->order_in_use[slot_queued] == 0 ? 1u : 0u));
}

int32_t hook_link(int routine, KingdomsUnit& unit, KingdomsUnit* other) {
    const Row* row = take(routine);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(other));
    return static_cast<int32_t>(result_u32(row));
}

int32_t hook_link_a(void*, KingdomsUnit& unit, KingdomsUnit* other) {
    return hook_link(c_link_a, unit, other);
}

int32_t hook_link_b(void*, KingdomsUnit& unit, KingdomsUnit* other) {
    return hook_link(c_link_b, unit, other);
}

KingdomsUnit* hook_weapon_unit(void*, KingdomsUnit& unit, uint32_t slot) {
    const Row* row = take(c_weapon_unit);
    if (row == nullptr)
        return nullptr;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(slot));
    return result_unit(row);
}

int32_t hook_weapon_flag(int routine, KingdomsUnit& unit, KingdomsUnit& aimed, uint32_t slot) {
    const Row* row = take(routine);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(&aimed));
    check_argument(*row, 2, number(slot));
    return static_cast<int32_t>(result_u32(row));
}

int32_t hook_blocked(void*, KingdomsUnit& unit, KingdomsUnit& aimed, uint32_t slot) {
    return hook_weapon_flag(c_blocked, unit, aimed, slot);
}

int32_t hook_clear(void*, KingdomsUnit& unit, KingdomsUnit& aimed, uint32_t slot) {
    return hook_weapon_flag(c_clear, unit, aimed, slot);
}

void hook_note(void*, KingdomsUnit& unit, KingdomsUnit& credit, uint32_t slot) {
    const Row* row = take(c_note);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(&credit));
    check_argument(*row, 2, number(slot));
}

void hook_detach(void*, KingdomsOrder& order, KingdomsUnit* unit) {
    const Row* row = take(c_detach);
    if (row != nullptr) {
        check_argument(*row, 0, val_of(&order));
        check_argument(*row, 1, val_of(unit));
    }
    order.target = 0;
    order.link_next = 0;
}

KingdomsUnit* hook_unit_at(void*, uint32_t ref) {
    KingdomsUnit* unit = unit_by_token(ref);
    g->picked = unit;
    return unit;
}

KingdomsOrder* hook_order_at(void*, uint32_t ref) {
    if (ref == 0 || ref >= order_capacity)
        return nullptr;
    return &g->orders[ref];
}

const KingdomsUnitDef* hook_definition_of(void*, const KingdomsUnit& unit) {
    return def_by_token(unit.def);
}

KingdomsPlayer* hook_player_of(void*, const KingdomsUnit& unit) {
    return player_by_token(unit.seat);
}

const uint32_t* hook_category_words(void*, uint32_t stored) {
    if (stored >= 0x400u && stored < 0x400u + sizeof(g->words))
        return g->words + (stored - 0x400u) / sizeof(uint32_t);
    return g->words;
}

/// The seat sees at most one candidate. Scoring it takes its own draws because the
/// recorded nearby call returned a unit without advancing the order's generator.
void install_nearby(World& world) {
    world.seats[0] = &world.picture;
    world.picture.primary = {&world.candidate, 0, 1};
    world.gathered = {&world.gathered_unit, 0, 1};
    world.queue.seats = world.seats;
    world.queue.gathered = &world.gathered;
    world.queue.random_state = &world.pick_state;
    world.queue.nearby_hooks = &world.nearby;
    world.queue.hooks.weapon_slot = hook_weapon_slot;

    auto& hooks = world.nearby;
    hooks.unit_definition = hook_definition_of;
    hooks.unit_owner = hook_player_of;
    hooks.defined_weapon =
        [](void*, const KingdomsUnitDef&, int32_t slot) -> const KingdomsWeapon* {
        if (slot < 0 || slot >= 3 || g->units[0].weapons[slot].weapon == 0)
            return nullptr;
        return &g->weapons[1];
    };
    hooks.slot_weapon = [](void*, const KingdomsUnit& unit, int32_t slot) -> const KingdomsWeapon* {
        return &g->weapons[unit.weapons[slot].weapon];
    };
    hooks.weapon_range = [](void*, const KingdomsUnit& unit, uint32_t slot) {
        if (g->nearby_call != nullptr) {
            check_argument(*g->nearby_call, 0, val_of(&unit));
            check_argument(*g->nearby_call, 1, number(slot));
        }
        ++g->range_calls;
        return 64;
    };
    hooks.behavior_extra = [](void*, const KingdomsWeapon&) -> uint8_t { return 0; };
    hooks.behavior_stone = hooks.behavior_extra;
    hooks.behavior_freeze = hooks.behavior_extra;
    hooks.behavior_hold = hooks.behavior_extra;
    hooks.weapon_damage = [](void*, const KingdomsUnit&, const KingdomsUnit&, uint32_t) {
        return 1;
    };
    hooks.weapon_min_range = [](void*, const KingdomsUnit&, const KingdomsUnit&, uint32_t) {
        return 0;
    };
    hooks.damage_divisor = [](void*, const KingdomsWeapon&, const KingdomsUnit&) { return 1; };
    hooks.category_words = [](void*, const KingdomsUnitDef&, int32_t) -> const uint32_t* {
        return g->words;
    };
    hooks.motion_marks = [](void*, const KingdomsUnit&) -> uint16_t { return g->motion_word; };
    hooks.heading_between =
        [](void*, const orders::WorldPoint&, const orders::WorldPoint&) -> int16_t { return 0; };
}

void install(World& world) {
    std::memset(world.sight, 0xff, sizeof world.sight);
    world.store.orders = world.orders;
    world.store.in_use = world.order_in_use;
    world.store.capacity = order_capacity;
    world.goals.bytes = world.goal_bytes;
    world.goals.in_use = world.goal_in_use;
    world.goals.slot_count = goal_slots;
    world.queue.game = &world.game;
    world.queue.units = world.units;
    world.queue.unit_count = unit_count;
    world.queue.unit_defs = world.defs;
    world.queue.orders = &world.store;
    world.queue.goals = &world.goals;
    world.queue.activity_hooks = &world.issue;
    world.queue.choice_hooks = &world.choice;
    world.queue.choice_view = &world.choice_view;
    install_nearby(world);
    world.env.hooks = world.hooks;
    world.env.random_state = &world.random_state;
    world.env.queue = &world.queue;
    world.env.features = world.features;
    world.env.feature_count = 8;
    world.env.feature_anims = world.anims;
    world.env.feature_anim_count = 8;
    world.env.weapons = world.weapons;
    world.env.weapon_count = 2;
    world.choice_view.sight = world.sight;
    world.choice_view.features = world.features;

    auto& q = world.queue.hooks;
    q.player_from_ref = hook_player_from_ref;
    q.unit_definition = hook_unit_definition;
    q.script_at = hook_script_at;
    q.kind_for_name = hook_kind_for_name;
    q.replace_goal = hook_replace_goal;
    q.motion_goal = hook_motion_goal;
    q.release_goal = hook_release_goal;
    q.release_piece = hook_release_piece;
    q.script_piece = hook_script_piece;
    q.signal_effect = hook_signal_effect;
    q.drop_marked_orders = hook_drop_marked;
    q.make_circle = hook_make_circle;
    q.make_ring = hook_make_ring;
    q.make_rect = hook_make_rect;
    q.find_script = hook_find_script;
    q.start_script = hook_queue_start_script;
    q.send_script_call = hook_send_script_call;

    auto& c = world.choice;
    c.script_index = hook_script_index;
    c.selected_slot = [](void*, const KingdomsUnit& unit) {
        return unit.weapons[0].weapon != 0 ? 0u : 1u;
    };
    c.weapon_of = [](void*, oa_ref32 ref) -> const KingdomsWeapon* { return &g->weapons[ref]; };
    c.weapon_engages = [](void*, const KingdomsWeapon&, const KingdomsUnit&) { return 0; };
    c.feature_can_resurrect = hook_feature_gate;
    c.feature_can_animate = hook_feature_gate;
    c.feature_can_reclaim = hook_feature_can_reclaim;
    c.definition_of = hook_choice_definition;
    c.seat_of = hook_choice_seat;
    c.can_help_build = hook_choice_zero;
    c.can_repair = hook_choice_zero;
    c.can_load = hook_choice_zero;
    c.local_builders = hook_local_builders;

    auto& issue = world.issue;
    issue.start_script = hook_issue_start;
    issue.walk_callbacks = hook_walk;
    issue.send_notice = hook_notice;
    issue.player_from_ref = hook_player_from_ref;

    auto& h = world.hooks;
    h.prepare_follow = hook_prepare;
    h.gate_order = hook_gate;
    h.start_script = hook_start_script;
    h.unit_chatter = hook_chatter;
    h.emit_burst = hook_burst;
    h.send_feature = hook_send_feature;
    h.clear_weapon_busy = hook_clear_busy;
    h.set_weapon_busy = hook_set_busy;
    h.feature_at = hook_feature_at;
    h.plot_at = hook_plot_at;
    h.feature_ready = hook_ready;
    h.ground_height = hook_ground;
    h.store_decompose_time = hook_store_time;
    h.nearest_reclaim = hook_nearest;
    h.within_span = hook_within;
    h.step_motion = hook_step_motion;
    h.motion_word = hook_motion_word;
    h.rewrite_squad = hook_rewrite;
    h.order_link_a = hook_link_a;
    h.order_link_b = hook_link_b;
    h.weapon_unit = hook_weapon_unit;
    h.weapon_blocked = hook_blocked;
    h.weapon_clear = hook_clear;
    h.weapon_note = hook_note;
    h.detach_target = hook_detach;
    h.unit_at = hook_unit_at;
    h.credit_at = hook_unit_at;
    h.order_at = hook_order_at;
    h.definition_of = hook_definition_of;
    h.player_of = hook_player_of;
    h.category_words = hook_category_words;
    world.env.hooks = world.hooks;
}

void reset_case(World& world) {
    std::memset(world.units, 0, sizeof world.units);
    std::memset(world.defs, 0, sizeof world.defs);
    std::memset(world.players, 0, sizeof world.players);
    for (KingdomsOrder& order : world.orders)
        order = KingdomsOrder{};
    std::memset(world.order_in_use, 0, sizeof world.order_in_use);
    std::memset(world.goal_bytes, 0, sizeof world.goal_bytes);
    std::memset(world.goal_in_use, 0, sizeof world.goal_in_use);
    std::memset(world.features, 0, sizeof world.features);
    for (auto& anim : world.anims)
        anim = {};
    std::memset(world.weapons, 0, sizeof world.weapons);
    std::memset(world.words, 0, sizeof world.words);
    for (auto& plot : world.plots)
        plot = {};
    world.answers = Answers{};
    world.store.cursor = 1;
    world.goals.cursor = 3;
    world.random_state = 1;
    world.pick_state = 1;
    world.nearby_call = nullptr;
    world.picked = nullptr;
    world.rewritten = nullptr;
    world.range_calls = 0;
    world.picture.primary.count = 0;
    world.motion_word = 0;
    world.command = 0;
    world.row_count = 0;
    world.cursor = 0;
    world.bad = false;
    world.push_count = 0;
    world.push_read = 0;
    world.goal_count = 0;
    world.heading_count = 0;
    world.game.unit_array_begin = first_unit_token;
    world.game.periodic_seat = 0;
    world.order_in_use[slot_order] = 1;
    world.order_in_use[slot_queued] = 1;
}

template <typename Ref>
uint32_t table_token(const Ref& ref) {
    if (ref.buffer != b_words)
        return 0;
    return 0x400u + static_cast<uint32_t>(ref.offset);
}

template <typename Ref>
uint32_t unit_ref_token(const Ref& ref) {
    if (ref.buffer < b_unit || ref.buffer > b_assisted)
        return 0;
    return token_of(ref.buffer - b_unit);
}

template <typename Ref>
uint32_t seat_token(const Ref& ref) {
    if (ref.buffer != b_players)
        return 0;
    return ref.offset == 0 ? 1u : 2u;
}

template <typename Ref>
uint32_t def_token(const Ref& ref) {
    if (ref.buffer == b_defn)
        return 0;
    if (ref.buffer == b_tdef)
        return 1;
    return 0xffffffffu;
}

template <typename Ref>
uint32_t node_slot(const Ref& ref) {
    if (ref.buffer == b_queued)
        return slot_queued;
    return 0;
}

template <typename Ref>
void set_weapon(KingdomsWeaponSlot& slot, const Ref& ref, uint16_t flags) {
    slot = KingdomsWeaponSlot{};
    slot.flags = flags;
    if (ref.buffer == b_weapon)
        slot.weapon = 1;
}

void store_u32(void* base, uint32_t offset, uint32_t bits) {
    auto* bytes = static_cast<unsigned char*>(base);
    std::memcpy(bytes + offset, &bits, sizeof bits);
}

template <typename Case>
void fill_unit(KingdomsUnit& unit, const Case& c, int role) {
    const auto motion = role == 0   ? c.unit_motion
                        : role == 1 ? c.target_motion
                        : role == 2 ? c.credit_motion
                        : role == 3 ? c.subject_motion
                        : role == 4 ? c.carrier_motion
                                    : c.assisted_motion;
    unit.motion = motion.buffer == b_motion ? 1u : 0u;
    unit.type_index = role == 0   ? c.unit_type
                      : role == 1 ? c.target_type
                      : role == 2 ? c.credit_type
                      : role == 3 ? c.subject_type
                      : role == 4 ? c.carrier_type
                                  : c.assisted_type;
    unit.pos_x = role == 0   ? c.unit_pos_x
                 : role == 1 ? c.target_pos_x
                 : role == 2 ? c.credit_pos_x
                 : role == 3 ? c.subject_pos_x
                 : role == 4 ? c.carrier_pos_x
                             : c.assisted_pos_x;
    unit.pos_y = role == 0   ? c.unit_pos_y
                 : role == 1 ? c.target_pos_y
                 : role == 2 ? c.credit_pos_y
                 : role == 3 ? c.subject_pos_y
                 : role == 4 ? c.carrier_pos_y
                             : c.assisted_pos_y;
    unit.pos_z = role == 0   ? c.unit_pos_z
                 : role == 1 ? c.target_pos_z
                 : role == 2 ? c.credit_pos_z
                 : role == 3 ? c.subject_pos_z
                 : role == 4 ? c.carrier_pos_z
                             : c.assisted_pos_z;
    unit.footprint_x = role == 0   ? c.unit_foot_x
                       : role == 1 ? c.target_foot_x
                       : role == 2 ? c.credit_foot_x
                       : role == 3 ? c.subject_foot_x
                       : role == 4 ? c.carrier_foot_x
                                   : c.assisted_foot_x;
    unit.footprint_z = role == 0   ? c.unit_foot_z
                       : role == 1 ? c.target_foot_z
                       : role == 2 ? c.credit_foot_z
                       : role == 3 ? c.subject_foot_z
                       : role == 4 ? c.carrier_foot_z
                                   : c.assisted_foot_z;
    unit.heading = role == 0   ? c.unit_heading
                   : role == 1 ? c.target_heading
                   : role == 2 ? c.credit_heading
                   : role == 3 ? c.subject_heading
                   : role == 4 ? c.carrier_heading
                               : c.assisted_heading;
    unit.flags = role == 0   ? c.unit_flags
                 : role == 1 ? c.target_flags
                 : role == 2 ? c.credit_flags
                 : role == 3 ? c.subject_flags
                 : role == 4 ? c.carrier_flags
                             : c.assisted_flags;
    unit.script = role == 0   ? c.unit_script
                  : role == 1 ? c.target_script
                  : role == 2 ? c.credit_script
                  : role == 3 ? c.subject_script
                  : role == 4 ? c.carrier_script
                              : c.assisted_script;
    unit.script_machine = role == 0   ? c.unit_machine
                          : role == 1 ? c.target_machine
                          : role == 2 ? c.credit_machine
                          : role == 3 ? c.subject_machine
                          : role == 4 ? c.carrier_machine
                                      : c.assisted_machine;
    unit.callback_cleared = role == 0   ? c.unit_cleared
                            : role == 1 ? c.target_cleared
                            : role == 2 ? c.credit_cleared
                            : role == 3 ? c.subject_cleared
                            : role == 4 ? c.carrier_cleared
                                        : c.assisted_cleared;
    unit.activity = role == 0   ? c.unit_activity
                    : role == 1 ? c.target_activity
                    : role == 2 ? c.credit_activity
                    : role == 3 ? c.subject_activity
                    : role == 4 ? c.carrier_activity
                                : c.assisted_activity;
    unit.script_bits = role == 0   ? c.unit_script_bits
                       : role == 1 ? c.target_script_bits
                       : role == 2 ? c.credit_script_bits
                       : role == 3 ? c.subject_script_bits
                       : role == 4 ? c.carrier_script_bits
                                   : c.assisted_script_bits;
    const uint32_t build = role == 0   ? c.unit_build
                           : role == 1 ? c.target_build
                           : role == 2 ? c.credit_build
                           : role == 3 ? c.subject_build
                           : role == 4 ? c.carrier_build
                                       : c.assisted_build;
    store_u32(&unit, static_cast<uint32_t>(offsetof(KingdomsUnit, build_remaining)), build);
    if (role == 0) {
        set_weapon(unit.weapons[0], c.unit_w0, c.unit_w0f);
        set_weapon(unit.weapons[1], c.unit_w1, c.unit_w1f);
        set_weapon(unit.weapons[2], c.unit_w2, c.unit_w2f);
        unit.node_list = node_slot(c.unit_node);
        unit.carrier = unit_ref_token(c.unit_carrier);
        unit.def = def_token(c.unit_def);
        unit.seat = seat_token(c.unit_seat);
        unit.credit_unit = unit_ref_token(c.unit_credit);
        unit.occupy_follow = c.unit_occupy;
    } else if (role == 1) {
        set_weapon(unit.weapons[0], c.target_w0, c.target_w0f);
        set_weapon(unit.weapons[1], c.target_w1, c.target_w1f);
        set_weapon(unit.weapons[2], c.target_w2, c.target_w2f);
        unit.node_list = node_slot(c.target_node);
        unit.carrier = unit_ref_token(c.target_carrier);
        unit.def = def_token(c.target_def);
        unit.seat = seat_token(c.target_seat);
        unit.credit_unit = unit_ref_token(c.target_credit);
        unit.occupy_follow = c.target_occupy;
    } else if (role == 2) {
        set_weapon(unit.weapons[0], c.credit_w0, c.credit_w0f);
        set_weapon(unit.weapons[1], c.credit_w1, c.credit_w1f);
        set_weapon(unit.weapons[2], c.credit_w2, c.credit_w2f);
        unit.node_list = node_slot(c.credit_node);
        unit.carrier = unit_ref_token(c.credit_carrier);
        unit.def = def_token(c.credit_def);
        unit.seat = seat_token(c.credit_seat);
        unit.credit_unit = unit_ref_token(c.credit_credit);
        unit.occupy_follow = c.credit_occupy;
    } else if (role == 3) {
        set_weapon(unit.weapons[0], c.subject_w0, c.subject_w0f);
        set_weapon(unit.weapons[1], c.subject_w1, c.subject_w1f);
        set_weapon(unit.weapons[2], c.subject_w2, c.subject_w2f);
        unit.node_list = node_slot(c.subject_node);
        unit.carrier = unit_ref_token(c.subject_carrier);
        unit.def = def_token(c.subject_def);
        unit.seat = seat_token(c.subject_seat);
        unit.credit_unit = unit_ref_token(c.subject_credit);
        unit.occupy_follow = c.subject_occupy;
    } else if (role == 4) {
        set_weapon(unit.weapons[0], c.carrier_w0, c.carrier_w0f);
        set_weapon(unit.weapons[1], c.carrier_w1, c.carrier_w1f);
        set_weapon(unit.weapons[2], c.carrier_w2, c.carrier_w2f);
        unit.node_list = node_slot(c.carrier_node);
        unit.carrier = unit_ref_token(c.carrier_carrier);
        unit.def = def_token(c.carrier_def);
        unit.seat = seat_token(c.carrier_seat);
        unit.credit_unit = unit_ref_token(c.carrier_credit);
        unit.occupy_follow = c.carrier_occupy;
    } else {
        set_weapon(unit.weapons[0], c.assisted_w0, c.assisted_w0f);
        set_weapon(unit.weapons[1], c.assisted_w1, c.assisted_w1f);
        set_weapon(unit.weapons[2], c.assisted_w2, c.assisted_w2f);
        unit.node_list = node_slot(c.assisted_node);
        unit.carrier = unit_ref_token(c.assisted_carrier);
        unit.def = def_token(c.assisted_def);
        unit.seat = seat_token(c.assisted_seat);
        unit.credit_unit = unit_ref_token(c.assisted_credit);
        unit.occupy_follow = c.assisted_occupy;
    }
}

template <typename Case>
void fill_player(KingdomsPlayer& player, const Case& c, bool second) {
    player.occupied = second ? c.players_occupied_b : c.players_occupied;
    player.los_pitch = second ? c.players_pitch_b : c.players_pitch;
    player.los_rows = second ? c.players_rows_b : c.players_rows;
    player.allied[0] = second ? c.players_allied0_b : c.players_allied0;
    player.allied[1] = second ? c.players_allied1_b : c.players_allied1;
    player.units_live = second ? c.players_live_b : c.players_live;
    player.status = second ? c.players_status_b : c.players_status;
    player.index = second ? c.players_index_b : c.players_index;
}

template <typename Ref>
void fill_order_target(KingdomsOrder& order, const Ref& ref, uint32_t link) {
    order.target = unit_ref_token(ref);
    order.link_next = link;
}

template <typename Case>
void place_inputs(const Case& c) {
    g->name = c.name;
    g->command = c.command;
    g->random_state = c.random_state;
    g->pick_state = c.random_state;
    g->candidate = unit_from_buffer(b_subject);
    g->picture.primary.count = c.subject_flags == 0 ? 0 : 1;
    g->motion_word = c.motion_word;
    g->answers.cell = c.answers_cell;
    g->answers.foot = c.answers_foot;
    g->answers.fx = c.answers_fx;
    g->answers.fy = c.answers_fy;
    g->answers.fz = c.answers_fz;
    for (int role = 0; role < unit_count; ++role)
        fill_unit(g->units[role], c, role);
    fill_player(g->players[0], c, false);
    fill_player(g->players[1], c, true);
    g->defs[0].bad_target_primary = table_token(c.defn_primary);
    g->defs[0].bad_target_secondary = table_token(c.defn_secondary);
    g->defs[0].bad_target_special = table_token(c.defn_special);
    g->defs[0].no_target = table_token(c.defn_none);
    g->defs[0].footprint_x = c.defn_foot_x;
    g->defs[0].footprint_z = c.defn_foot_z;
    g->defs[0].water_multiplier = c.defn_water;
    g->defs[0].road_multiplier = c.defn_road;
    g->defs[0].turn_in_place_rate = c.defn_turn;
    g->defs[0].maneuver_leash = c.defn_leash;
    g->defs[0].trait_flags = c.defn_traits;
    g->defs[0].capability_flags = c.defn_caps;
    g->defs[1].bad_target_primary = table_token(c.tdef_primary);
    g->defs[1].bad_target_secondary = table_token(c.tdef_secondary);
    g->defs[1].bad_target_special = table_token(c.tdef_special);
    g->defs[1].no_target = table_token(c.tdef_none);
    g->defs[1].footprint_x = c.tdef_foot_x;
    g->defs[1].footprint_z = c.tdef_foot_z;
    g->defs[1].water_multiplier = c.tdef_water;
    g->defs[1].road_multiplier = c.tdef_road;
    g->defs[1].turn_in_place_rate = c.tdef_turn;
    g->defs[1].maneuver_leash = c.tdef_leash;
    g->defs[1].trait_flags = c.tdef_traits;
    g->defs[1].capability_flags = c.tdef_caps;
    g->words[0] = c.words_w0;
    g->words[1] = c.words_w1;
    g->words[2] = c.words_w2;
    store_u32(
        &g->features[0], static_cast<uint32_t>(offsetof(KingdomsFeature, energy)), c.feature_energy
    );
    g->features[0].decompose_time = c.feature_decompose;
    g->features[0].height = c.feature_height;
    g->plots[0].feature = c.plot_feature;
    g->plots[0].back_z = c.plot_back_z;
    g->plots[0].back_x = c.plot_back_x;
    g->plots[0].marks = c.plot_marks;
    g->plots[1].feature = c.plot_feature_b;
    g->plots[1].back_z = c.plot_back_z_b;
    g->plots[1].back_x = c.plot_back_x_b;
    g->plots[1].marks = c.plot_marks_b;
    g->weapons[1].flags = c.weapon_flags;
    KingdomsOrder& order = g->orders[slot_order];
    order.kind = c.order_kind;
    order.state = c.order_state;
    order.pieces = c.order_pieces;
    order.wake_tick = c.order_wake;
    fill_order_target(order, c.order_target, c.order_link);
    order.pos_x = c.order_pos_x;
    order.pos_y = c.order_pos_y;
    order.pos_z = c.order_pos_z;
    order.mark_x = c.order_mark_x;
    order.mark_z = c.order_mark_z;
    order.span_a = c.order_span_a;
    order.span_b = c.order_span_b;
    order.span_c = c.order_span_c;
    order.span_d = c.order_span_d;
    order.span_e = c.order_span_e;
    order.span_f = c.order_span_f;
    order.count = c.order_count;
    order.extra = c.order_extra;
    order.limit = c.order_limit;
    order.marks = c.order_marks;
    order.next = c.order_next;
    order.bound = token_of(0);
    KingdomsOrder& queued = g->orders[slot_queued];
    queued.kind = c.queued_kind;
    queued.state = c.queued_state;
    queued.pieces = c.queued_pieces;
    queued.wake_tick = c.queued_wake;
    queued.bound = c.queued_bound;
    fill_order_target(queued, c.queued_target, c.queued_link);
    queued.pos_x = c.queued_pos_x;
    queued.pos_y = c.queued_pos_y;
    queued.pos_z = c.queued_pos_z;
    queued.mark_x = c.queued_mark_x;
    queued.mark_z = c.queued_mark_z;
    queued.span_a = c.queued_span_a;
    queued.span_b = c.queued_span_b;
    queued.span_c = c.queued_span_c;
    queued.span_d = c.queued_span_d;
    queued.span_e = c.queued_span_e;
    queued.span_f = c.queued_span_f;
    queued.count = c.queued_count;
    queued.extra = c.queued_extra;
    queued.limit = c.queued_limit;
    queued.marks = c.queued_marks;
    queued.next = c.queued_next;
    g->game.sim_tick = c.game_tick;
    g->game.map_tiles_x = c.game_tiles;
    g->game.feature_def_count = c.game_count;
}

template <typename Ref, std::size_t Count>
void copy_arguments(Row& row, const Ref (&arguments)[Count], int argument_count) {
    for (int arg = 0; arg < 13; ++arg) {
        if (arg < argument_count && static_cast<std::size_t>(arg) < Count) {
            row.argument[arg].buffer = arguments[arg].buffer;
            row.argument[arg].offset = arguments[arg].offset;
        } else {
            row.argument[arg] = {};
        }
    }
}

template <typename Call>
void load_rows(const Call* calls, uint32_t first, uint32_t count) {
    if (count > static_cast<uint32_t>(max_rows)) {
        fail("a case made more calls than the test holds");
        count = max_rows;
    }
    g->row_count = static_cast<int>(count);
    for (uint32_t index = 0; index < count; ++index) {
        const Call& call = calls[first + index];
        Row& row = g->rows[index];
        row.routine = id(call.called);
        row.argument_count = call.argument_count;
        copy_arguments(row, call.arguments, call.argument_count);
        row.result.buffer = call.result.buffer;
        row.result.offset = call.result.offset;
    }
}

bool arg_null(const Val& value) {
    return value.buffer == -1 && value.offset == 0;
}

int32_t arg_i32(const Val& value) {
    return static_cast<int32_t>(static_cast<uint32_t>(value.offset));
}

const int32_t* arg_point(const Val& value) {
    if (value.buffer == b_order && value.offset == 0x22)
        return &g->orders[slot_order].pos_x;
    if (value.buffer == b_queued && value.offset == 0x22)
        return &g->orders[slot_queued].pos_x;
    return nullptr;
}

void check_made(const KingdomsOrder& made, const Row& row, uint8_t kind) {
    if (kind == 0)
        return;
    if (made.kind != kind)
        fail("a built order has a different kind");
    if (made.count != arg_i32(row.argument[4]) || made.extra != arg_i32(row.argument[5]) ||
        made.limit != arg_i32(row.argument[6]))
        fail("a built order has a different count, extra, or limit");
    const int32_t* point = arg_point(row.argument[3]);
    if (arg_null(row.argument[3])) {
        if (made.pos_x != 0 || made.pos_y != 0 || made.pos_z != 0)
            fail("a built order was given a position");
    } else if (point == nullptr) {
        fail("a built order's position is not one the case states");
    } else if (made.pos_x != point[0] || made.pos_y != point[1] || made.pos_z != point[2]) {
        fail("a built order's position differs");
    }
    if (g->name != nullptr && std::strcmp(g->name, "a subject inside the leash is followed") == 0) {
        if (made.mark_x != g->orders[slot_order].mark_x ||
            made.mark_z != g->orders[slot_order].mark_z)
            fail("the follow-up did not keep the anchor");
    }
    if (made.span_a != 0 || made.span_b != 0 || made.span_c != 0 || made.span_d != 0 ||
        made.span_e != 0 || made.span_f != 0)
        fail("a built order was given a span");
    if (made.bound == 0)
        fail("a built order was not queued");
}

void check_reach_row(const Row& row) {
    const bool guard =
        g->name != nullptr && std::strcmp(g->name, "guard reach engages the credited unit") == 0;
    const bool standby =
        g->name != nullptr && std::strcmp(g->name, "state 1 reaches the subject") == 0;
    if (guard) {
        const bool words = row.argument[0].buffer == b_unit && row.argument[0].offset == 0 &&
                           row.argument[1].buffer == b_credit && row.argument[1].offset == 0 &&
                           arg_i32(row.argument[2]) == 1 && arg_null(row.argument[3]) &&
                           arg_i32(row.argument[4]) == 0 && arg_i32(row.argument[5]) == 0;
        if (!words)
            fail("the guard reach is not unit, credit, 1, 0, 0, 0");
    }
    if (standby) {
        const bool words = row.argument[0].buffer == b_unit && row.argument[0].offset == 0 &&
                           row.argument[1].buffer == b_subject && row.argument[1].offset == 0 &&
                           arg_i32(row.argument[2]) == 0 && row.argument[3].buffer == b_unit &&
                           row.argument[3].offset == 104 && arg_i32(row.argument[4]) == 1 &&
                           arg_i32(row.argument[5]) == 0;
        if (!words)
            fail("the standby reach is not unit, subject, 0, unit+104, 1, 0");
    }
    int slots[4] = {};
    int count = 0;
    for (uint32_t slot = 1; slot < order_capacity; ++slot) {
        if (g->before_use[slot] != 0 || g->order_in_use[slot] == 0)
            continue;
        if (count < 4)
            slots[count++] = static_cast<int>(slot);
    }
    const int32_t stub = arg_i32(row.result);
    if (stub == 0) {
        if (count != 0)
            fail("a reach that queues nothing left an order");
        return;
    }
    const int32_t engage = arg_i32(row.argument[2]);
    if (engage != 0) {
        if (count != 1 || g->orders[slots[0]].kind != 9 || g->orders[slots[0]].extra != 0 ||
            g->orders[slots[0]].pos_x != 0 || g->orders[slots[0]].pos_z != 0)
            fail("an engaging reach did not queue one attack of extra 0");
        return;
    }
    const int32_t counted = arg_i32(row.argument[4]);
    const int32_t approach_extra = arg_null(row.argument[3]) ? 0 : 1;
    const int32_t attack_extra = counted != 0 ? 1 : 0;
    if (count != 2 || slots[0] != 2 || slots[1] != 3)
        fail("a maneuver reach did not queue the approach and then the attack");
    const KingdomsOrder& approach = g->orders[2];
    const KingdomsOrder& attack = g->orders[3];
    if (approach.kind != 4 || approach.extra != approach_extra ||
        approach.pos_x != g->units[0].pos_x || approach.pos_z != g->units[0].pos_z)
        fail("the approach order differs");
    if (attack.kind != 9 || attack.extra != attack_extra ||
        attack.limit != static_cast<int32_t>(g->defs[0].maneuver_leash))
        fail("the attack order differs");
}

void check_constructs() {
    const Row* reach = nullptr;
    int constructs = 0;
    int zero_kinds = 0;
    for (int index = 0; index < g->row_count; ++index) {
        if (g->rows[index].routine == c_reach)
            reach = &g->rows[index];
        if (g->rows[index].routine == c_construct)
            ++constructs;
    }
    if (reach != nullptr && constructs != 0)
        fail("the program both reached and built an order");
    if (reach != nullptr) {
        check_reach_row(*reach);
        return;
    }
    int slots[8] = {};
    int live = 0;
    for (uint32_t slot = 1; slot < order_capacity; ++slot) {
        if (g->before_use[slot] != 0 || g->order_in_use[slot] == 0)
            continue;
        if (live < 8)
            slots[live++] = static_cast<int>(slot);
    }
    int matched = 0;
    g->push_read = 0;
    for (int index = 0; index < g->row_count; ++index) {
        const Row& row = g->rows[index];
        if (row.routine != c_construct)
            continue;
        const Val& kind_arg = row.argument[1];
        uint8_t kind = 0;
        if (kind_arg.buffer == -2) {
            if (g->push_read >= g->push_count) {
                fail("a built order has no name");
                return;
            }
            kind = g->pushed[g->push_read++];
        } else {
            kind = static_cast<uint8_t>(arg_i32(kind_arg));
        }
        if (kind == 0) {
            ++zero_kinds;
            continue;
        }
        if (matched >= live) {
            fail("the program built an order the store does not hold");
            return;
        }
        check_made(g->orders[slots[matched]], row, kind);
        ++matched;
    }
    if (matched != live)
        fail("the store holds an order the program did not build");
    if (zero_kinds != 0) {
        if (live != 0 || g->order_in_use[g->store.cursor] != 0 ||
            g->orders[g->store.cursor].kind != 0)
            fail("a missed name left the order allocated");
    }
}

const PointExpect* point_for(const char* name) {
    for (const PointExpect& point : point_expects) {
        if (std::strcmp(point.name, name) == 0)
            return &point;
    }
    return nullptr;
}

void check_goals() {
    int logged = 0;
    for (int index = 0; index < g->row_count; ++index) {
        const Row& row = g->rows[index];
        if (row.routine != c_aim && row.routine != c_place && row.routine != c_bind_rect)
            continue;
        if (logged >= g->goal_count) {
            fail("the program placed a goal the store did not");
            return;
        }
        const GoalLog& log = g->goal_logs[logged++];
        if (row.routine == c_bind_rect) {
            if (log.kind != 2 || log.first != static_cast<uint32_t>(arg_i32(row.argument[1])) ||
                log.second != static_cast<uint32_t>(arg_i32(row.argument[2])))
                fail("the rectangle differs from the recorded call");
            continue;
        }
        const PointExpect* point = point_for(g->name);
        if (point == nullptr || log.x != point->x || log.z != point->z)
            fail("a position differs from the recorded call");
        if (row.routine == c_aim) {
            if (log.kind != 0 || log.extra != static_cast<uint32_t>(arg_i32(row.argument[2])))
                fail("the aim extra differs from the recorded call");
        } else if (
            log.kind != 1 || log.radius != static_cast<uint32_t>(arg_i32(row.argument[2])) ||
            log.extra != static_cast<uint32_t>(arg_i32(row.argument[3]))
        ) {
            fail("the ring differs from the recorded call");
        }
    }
    if (logged != g->goal_count)
        fail("the store placed a goal the program did not");
}

void check_headings() {
    int count = 0;
    for (int index = 0; index < g->row_count; ++index) {
        if (g->rows[index].routine != c_heading)
            continue;
        if (count >= g->heading_count) {
            fail("the heading word was not started");
            return;
        }
        const int32_t word = arg_i32(g->rows[index].argument[2]);
        if (g->headings[count] != word)
            fail("the heading word differs");
        ++count;
    }
    if (count != g->heading_count)
        fail("a heading was started that the program did not record");
}

template <typename Change>
void apply_changes(uint8_t* expected, const Change* changes, uint32_t first, uint32_t count) {
    for (uint32_t index = 0; index < count; ++index) {
        const Change& change = changes[first + index];
        if (change.buffer != b_order) {
            fail("a change outside the order");
            continue;
        }
        if (change.offset >= 0x16 && change.offset < 0x1e)
            continue;
        if (change.offset >= orders::order_bytes) {
            fail("a change past the order");
            continue;
        }
        expected[change.offset] = change.value;
    }
}

void overlay_expected(uint8_t* expected) {
    auto* order = reinterpret_cast<KingdomsOrder*>(expected);
    bool detach = false;
    bool heading = false;
    for (int index = 0; index < g->row_count; ++index) {
        if (g->rows[index].routine == c_detach)
            detach = true;
        if (g->rows[index].routine == c_heading)
            heading = true;
    }
    if (detach) {
        order->target = 0;
        order->link_next = 0;
    }
    if (heading)
        order->marks |= 0x200000u;
}

template <typename Case, typename Change, typename Call>
void run_case(const Case& c, const Change* changes, const Call* calls, int32_t (*entry)(World&)) {
    reset_case(*g);
    place_inputs(c);
    load_rows(calls, c.first_call, c.call_count);
    std::memcpy(g->before_use, g->order_in_use, sizeof g->before_use);
    KingdomsOrder& order = g->orders[slot_order];
    uint8_t expected[orders::order_bytes];
    std::memcpy(expected, &order, sizeof expected);
    apply_changes(expected, changes, c.first_change, c.change_count);
    const uint32_t cleared_before = g->units[0].callback_cleared;
    std::fprintf(stderr, "run %s\n", c.name);
    std::fflush(stderr);
    const int32_t result = entry(*g);
    if (g->rewritten != nullptr)
        check_drop(*g->rewritten);
    if (g->nearby_call != nullptr) {
        // With sight shorter than range, allowing sight queries the range twice.
        check_argument(*g->nearby_call, 2, number(g->range_calls == 2 ? 0u : 1u));
        if (!same(g->nearby_call->result, val_of(g->picked)))
            fail("the nearby search returned a different unit");
    }
    drain_deferred();
    if (g->cursor < g->row_count)
        fail("the program made calls this routine did not");
    overlay_expected(expected);
    if (result != c.result) {
        std::fprintf(stderr, "  result %d, program %d\n", result, c.result);
        fail("the result differs");
    }
    uint8_t actual[orders::order_bytes];
    std::memcpy(actual, &order, sizeof actual);
    if (std::memcmp(actual, expected, sizeof actual) != 0) {
        for (uint32_t at = 0; at < orders::order_bytes; ++at) {
            if (actual[at] != expected[at])
                std::fprintf(
                    stderr,
                    "  order byte %u actual %02x expected %02x\n",
                    at,
                    actual[at],
                    expected[at]
                );
        }
        fail("the order differs");
    }
    const uint32_t state_after = c.random_state_written ? c.random_state_after : c.random_state;
    if (g->random_state != state_after)
        fail("the generator state differs");
    uint32_t cleared = cleared_before;
    if (std::strcmp(c.name, "hold wait raises the cleared tick") == 0 ||
        std::strcmp(c.name, "hold feature index equal to the count returns 2") == 0)
        cleared = 1300;
    if (g->units[0].callback_cleared != cleared)
        fail("the cleared tick differs");
    const auto* anim = reinterpret_cast<const uint8_t*>(g->anims);
    for (std::size_t at = 0; at < sizeof g->anims; ++at) {
        if (anim[at] != 0) {
            fail("the animation dword was stored");
            break;
        }
    }
    check_constructs();
    check_goals();
    check_headings();
}

template <typename Case, typename Change, typename Call>
void run_block(
    const Case* cases,
    std::size_t case_count,
    const Change* changes,
    const Call* calls,
    int32_t (*entry)(World&)
) {
    for (std::size_t index = 0; index < case_count; ++index)
        run_case(cases[index], changes, calls, entry);
}

int32_t call_resurrect(World& world) {
    return orders::sim_order_resurrect(
        world.env,
        world.game,
        world.units[0],
        world.defs[0],
        world.orders[slot_order],
        world.command
    );
}

int32_t call_reclaim(World& world) {
    return orders::sim_order_reclaim(
        world.env, world.units[0], world.defs[0], world.orders[slot_order], world.command
    );
}

int32_t call_standby(World& world) {
    return orders::sim_step_off_formation(
        world.env, world.units[0], world.orders[slot_order], world.command
    );
}

int32_t call_wander(World& world) {
    return orders::sim_order_standby_mine(
        world.env, world.units[0], world.defs[0], world.orders[slot_order], world.command
    );
}

int32_t call_park(World& world) {
    return orders::sim_order_attack_special(
        world.env, world.units[0], world.defs[0], world.orders[slot_order], world.command
    );
}

int32_t call_guard(World& world) {
    return orders::sim_order_move_seek_pickup(
        world.env, world.units[0], world.defs[0], world.orders[slot_order], world.command
    );
}

// Pins for lines the recorded cases leave alone. A pin that expects the program
// to end runs in a child, so the mutant's crash is a failed check here.

int pin_names = 1;
int pin_outside = 0;
uint16_t pin_feature = 0;
uint8_t pin_ready_value = 1;
int32_t pin_height = 0;
int pin_hit = 0;
int pin_linked = 0;
int pin_notes = 0;
int pin_help = 0;
int pin_gate = 0;

uint8_t pin_kind_for_name(void*, const char* name) {
    if (pin_names == 0)
        return 0;
    return kind_of(name);
}

uint16_t pin_feature_at(void*, const int32_t*, uint32_t* cell, uint32_t* foot) {
    if (cell != nullptr)
        *cell = g->answers.cell;
    if (foot != nullptr)
        *foot = g->answers.foot;
    return pin_feature;
}

const oa::kingdoms::sim::map::MapPlot* pin_plot(void*, const int32_t* point) {
    if (point == &g->orders[slot_order].pos_x)
        return &g->plots[0];
    return &g->plots[1];
}

uint8_t pin_ready(void*, const oa::kingdoms::sim::map::MapPlot*) {
    return pin_ready_value;
}

int32_t pin_ground(void*, const int32_t*) {
    return pin_height;
}

int32_t pin_nearest(void*, KingdomsUnit&, const int32_t*, const int32_t*, int32_t* out) {
    if (out != nullptr) {
        out[0] = g->answers.fx;
        out[1] = g->answers.fy;
        out[2] = g->answers.fz;
    }
    return pin_hit;
}

int32_t pin_within(void*, KingdomsUnit&, int32_t, int32_t) {
    return pin_outside;
}

void pin_busy(void*, KingdomsUnit&, uint8_t) {
}

void pin_motion(void*, uint32_t) {
}

void pin_unit(void*, KingdomsUnit&) {
}

void pin_prepare(void*, KingdomsOrder&, int32_t) {
}

void pin_start(void*, uint32_t, const char*, int32_t, int32_t) {
}

void pin_chatter(void*, KingdomsUnit&, const char*) {
}

void pin_burst(void*, uint32_t, int32_t, int32_t) {
}

void pin_send(void*, KingdomsUnit&, const int32_t*) {
}

int32_t pin_link_a(void*, KingdomsUnit&, KingdomsUnit*) {
    return pin_linked;
}

int32_t pin_link_b(void*, KingdomsUnit&, KingdomsUnit*) {
    return 0;
}

KingdomsUnit* pin_no_weapon_unit(void*, KingdomsUnit&, uint32_t) {
    return nullptr;
}

void pin_weapon_note(void*, KingdomsUnit&, KingdomsUnit&, uint32_t) {
    ++pin_notes;
}

int32_t pin_can_help(void*, const KingdomsUnit&, const KingdomsUnit&) {
    return pin_help;
}

uint32_t pin_reclaim_gate(void*, const oa::kingdoms::sim::map::MapPlot*) {
    return static_cast<uint32_t>(pin_gate);
}

void arm() {
    reset_case(*g);
    g->name = "pin";
    g->game.sim_tick = 1000;
    g->game.feature_def_count = 8;
    g->game.map_tiles_x = 4;
    pin_names = 1;
    pin_outside = 0;
    pin_feature = 0;
    pin_ready_value = 1;
    pin_height = 0;
    pin_hit = 0;
    pin_linked = 0;
    pin_notes = 0;
    pin_help = 0;
    pin_gate = 0;
    auto& hooks = g->env.hooks;
    hooks.prepare_follow = pin_prepare;
    hooks.start_script = pin_start;
    hooks.unit_chatter = pin_chatter;
    hooks.emit_burst = pin_burst;
    hooks.send_feature = pin_send;
    hooks.clear_weapon_busy = pin_busy;
    hooks.set_weapon_busy = pin_busy;
    hooks.feature_at = pin_feature_at;
    hooks.plot_at = pin_plot;
    hooks.feature_ready = pin_ready;
    hooks.nearest_reclaim = pin_nearest;
    hooks.ground_height = pin_ground;
    hooks.within_span = pin_within;
    hooks.step_motion = pin_motion;
    hooks.rewrite_squad = pin_unit;
    hooks.order_link_a = pin_link_a;
    hooks.order_link_b = pin_link_b;
    hooks.weapon_unit = pin_no_weapon_unit;
    hooks.weapon_note = pin_weapon_note;
    g->queue.hooks.kind_for_name = pin_kind_for_name;
    g->choice.can_help_build = pin_can_help;
    g->choice.feature_can_reclaim = pin_reclaim_gate;
}

void pin_seat() {
    g->players[0].occupied = 1;
    g->players[0].status = 1;
    g->players[0].index = 0;
    g->players[0].units_live = 1;
    g->players[0].allied[0] = 1;
    g->players[0].los_pitch = 4;
    g->players[0].los_rows = 4;
    g->units[0].seat = 1;
    g->units[0].def = 0;
    g->units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
}

void pin_target() {
    g->units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    g->units[1].seat = 1;
    g->units[1].def = 0;
    g->orders[slot_order].target = token_of(1);
}

const KingdomsOrder* queued_kind(uint8_t kind) {
    for (uint32_t slot = 1; slot < order_capacity; ++slot) {
        if (slot == slot_order)
            continue;
        if (g->order_in_use[slot] != 0 && g->orders[slot].kind == kind)
            return &g->orders[slot];
    }
    return nullptr;
}

void pin_require(const char* name, bool ok) {
    if (ok)
        return;
    std::fprintf(stderr, "pin %s\n", name);
    fail(name);
}

bool pin_activity() {
    arm();
    g->units[0].activity = 8;
    g->units[0].seat = 1;
    g->players[0].occupied = 0;
    g->command = 2;
    const int32_t result = call_resurrect(*g);
    return result == 5 && g->units[0].activity == 0;
}

bool pin_miss() {
    arm();
    pin_seat();
    pin_names = 0;
    pin_outside = 1;
    const int32_t result = call_standby(*g);
    return result == 7 && g->order_in_use[2] == 0 && g->store.cursor == 2;
}

bool pin_last() {
    arm();
    pin_seat();
    pin_outside = 1;
    g->store.cursor = 2;
    for (uint32_t slot = 1; slot < order_capacity; ++slot)
        g->order_in_use[slot] = 1;
    g->order_in_use[2] = 0;
    const int32_t result = call_standby(*g);
    return result == 0 && g->order_in_use[2] != 0 && g->orders[2].kind == 22 &&
           g->orders[2].bound != 0;
}

bool pin_snap(int32_t raw, int32_t expect) {
    arm();
    g->orders[slot_order].state = 2;
    g->orders[slot_order].pos_x = 7;
    g->orders[slot_order].pos_z = 9;
    g->answers.fx = raw;
    pin_hit = 1;
    const int32_t result = call_reclaim(*g);
    return result == 8 && g->orders[slot_order].pos_x == expect && g->orders[slot_order].pos_z == 0;
}

bool pin_snap_low() {
    return pin_snap(1, 0);
}

bool pin_snap_high() {
    return pin_snap(1 << 20, 1 << 20);
}

bool pin_turn(int32_t factor, bool face) {
    arm();
    pin_seat();
    pin_target();
    g->orders[slot_order].bound = token_of(0);
    g->orders[slot_order].state = 1;
    g->units[0].motion = 1;
    g->motion_word = 0x800;
    g->defs[0].turn_in_place_rate = 1000;
    g->defs[0].road_multiplier = factor;
    const int32_t result = call_guard(*g);
    const KingdomsOrder* facing = queued_kind(24);
    if (result != 2)
        return false;
    if (!face)
        return facing == nullptr;
    const int32_t heading = oa::base::game_math::direction(0, 0);
    return facing != nullptr && facing->count == heading && facing->bound != 0;
}

bool pin_turn_exact() {
    return pin_turn(65536, true);
}

bool pin_turn_under() {
    return pin_turn(65535, false);
}

bool pin_force() {
    arm();
    pin_seat();
    g->orders[slot_order].state = 1;
    g->units[0].flags = OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_ARMED | 0x80000u;
    g->units[0].weapons[0].weapon = 1;
    g->units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    g->units[1].seat = 1;
    g->units[1].def = 1;
    g->defs[1].trait_flags = OA_KINGDOMS_TRAIT_SHOOT_ME;
    g->defs[0].capability_flags = OA_KINGDOMS_CAP_WEAPON1;
    g->defs[0].trait_flags = OA_KINGDOMS_TRAIT_KAMIKAZE;
    g->players[0].allied[0] = 0;
    g->candidate = &g->units[1];
    g->picture.primary.count = 1;
    g->queue.hooks.weapon_slot = [](void*, KingdomsUnit&) { return 0u; };
    const int32_t result = call_standby(*g);
    return g->picked == g->candidate && result == 2 && queued_kind(9) == nullptr;
}

bool pin_weapons() {
    arm();
    pin_seat();
    pin_target();
    g->orders[slot_order].state = 1;
    g->units[0].flags =
        OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_FIRE_ORDER | OA_KINGDOMS_UNIT_WEAPON_SELECT;
    g->units[1].credit_unit = token_of(0);
    g->defs[0].trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    g->units[0].weapons[0].weapon = 1;
    g->units[0].weapons[0].flags = OA_KINGDOMS_SLOT_ATTACHED;
    g->weapons[1].flags = 0;
    g->players[0].allied[0] = 0;
    g->command = 0x10;
    const int32_t result = call_guard(*g);
    return result == 2 && pin_notes == 1;
}

bool pin_weapon_idle() {
    arm();
    pin_seat();
    pin_target();
    g->orders[slot_order].state = 1;
    g->units[0].flags =
        OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_FIRE_ORDER | OA_KINGDOMS_UNIT_WEAPON_SELECT;
    g->units[1].credit_unit = token_of(0);
    g->defs[0].trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    g->units[0].weapons[0].weapon = 0;
    g->units[0].weapons[0].flags = OA_KINGDOMS_SLOT_ATTACHED;
    g->players[0].allied[0] = 0;
    g->command = 0x10;
    const int32_t result = call_guard(*g);
    return result == 2 && pin_notes == 0;
}

void pin_weapons_null() {
    arm();
    pin_seat();
    pin_target();
    g->orders[slot_order].state = 1;
    g->units[0].flags =
        OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_FIRE_ORDER | OA_KINGDOMS_UNIT_WEAPON_SELECT;
    g->units[1].credit_unit = token_of(0);
    g->defs[0].trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    g->units[0].weapons[0].weapon = 1;
    g->units[0].weapons[0].flags = OA_KINGDOMS_SLOT_ATTACHED;
    g->env.weapons = nullptr;
    g->players[0].allied[0] = 0;
    g->command = 0x10;
    call_guard(*g);
}

bool pin_follow() {
    arm();
    pin_seat();
    pin_target();
    g->orders[slot_order].state = 1;
    g->units[0].motion = 1;
    pin_linked = 1;
    pin_help = 1;
    const int32_t result = call_guard(*g);
    const KingdomsOrder* made = queued_kind(11);
    return result == 3 && made != nullptr && made->count == 0 && made->extra == 0 &&
           made->limit == 0 && made->bound != 0 && made->span_b == 0 && made->span_f == 0;
}

bool pin_sight() {
    arm();
    pin_seat();
    g->defs[0].capability_flags = OA_KINGDOMS_CAP_CAN_RECLAIM;
    g->orders[slot_order].state = 2;
    g->orders[slot_order].pos_x = 7;
    g->orders[slot_order].mark_z = 256;
    pin_hit = 1;
    pin_gate = 1;
    const int32_t result = call_reclaim(*g);
    const KingdomsOrder* made = queued_kind(12);
    return result == 2 && made != nullptr && made->bound != 0;
}

bool pin_approach() {
    arm();
    pin_seat();
    g->orders[slot_order].state = 1;
    g->orders[slot_order].pos_x = 1;
    g->units[0].motion = 1;
    g->units[0].pos_z = static_cast<int32_t>(static_cast<uint32_t>(1) << 20);
    g->answers.cell = 1;
    pin_height = 5;
    g->defs[0].turn_in_place_rate = 1;
    const int32_t result = call_resurrect(*g);
    const int32_t scaled = static_cast<int32_t>(static_cast<uint32_t>(1) << 1);
    const int32_t aim = static_cast<int32_t>(static_cast<uint32_t>(scaled) << 19);
    const auto dx =
        static_cast<int32_t>(static_cast<uint32_t>(g->units[0].pos_x) - static_cast<uint32_t>(aim));
    const auto dz = static_cast<int32_t>(static_cast<uint32_t>(g->units[0].pos_z));
    const int32_t facing = oa::base::game_math::direction(dx, dz);
    const KingdomsOrder* made = queued_kind(21);
    return result == 1 && g->heading_count == 1 && g->headings[0] == facing && made != nullptr &&
           made->count == facing && made->extra == 0 && made->bound != 0;
}

void pin_hold_world() {
    arm();
    g->orders[slot_order].pos_x = 1;
    g->orders[slot_order].state = 3;
    g->orders[slot_order].count = 4;
    g->plots[0].feature = 0;
    g->plots[0].marks = 0x800;
}

bool pin_hold_ok() {
    pin_hold_world();
    return call_resurrect(*g) == 2;
}

void pin_anim_null() {
    pin_hold_world();
    g->env.feature_anims = nullptr;
    call_resurrect(*g);
}

void pin_anim_edge() {
    pin_hold_world();
    g->env.feature_anim_count = 0;
    call_resurrect(*g);
}

void pin_feature_null() {
    arm();
    g->orders[slot_order].pos_x = 1;
    g->env.features = nullptr;
    call_resurrect(*g);
}

void pin_feature_edge() {
    arm();
    g->orders[slot_order].pos_x = 1;
    g->env.feature_count = 0;
    call_resurrect(*g);
}

void pin_sleep_null() {
    arm();
    g->queue.game = nullptr;
    g->units[0].motion = 1;
    call_standby(*g);
}

void pin_activity_null() {
    arm();
    g->queue.activity_hooks = nullptr;
    g->command = 2;
    call_resurrect(*g);
}

void pin_choose_null() {
    arm();
    g->queue.game = nullptr;
    g->orders[slot_order].state = 2;
    g->orders[slot_order].pos_x = 7;
    pin_hit = 1;
    call_reclaim(*g);
}

void pin_orders_null() {
    arm();
    pin_outside = 1;
    g->store.orders = nullptr;
    call_standby(*g);
}

void pin_list_full() {
    arm();
    pin_outside = 1;
    for (uint32_t slot = 1; slot < order_capacity; ++slot)
        g->order_in_use[slot] = 1;
    call_standby(*g);
}

#ifndef _WIN32
void expect_abort(const char* name, void (*call)()) {
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        call();
        _exit(0);
    }
    int status = 0;
    const bool clean =
        waitpid(child, &status, 0) == child && WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
    if (!clean) {
        std::fprintf(stderr, "pin %s status %d\n", name, status);
        fail(name);
    }
}

void expect_exit_zero(const char* name, bool (*call)()) {
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0)
        _exit(call() ? 0 : 1);
    int status = 0;
    const bool clean =
        waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    if (!clean) {
        std::fprintf(stderr, "pin %s status %d\n", name, status);
        fail(name);
    }
}
#endif

void pin_observed() {
    pin_require("activity clears the building bit", pin_activity());
    pin_require("a missed name frees the slot", pin_miss());
    pin_require("a cell of 1 snaps to 0", pin_snap_low());
    pin_require("a cell boundary stays", pin_snap_high());
    pin_require("the road divisor faces at 1000", pin_turn_exact());
    pin_require("one below the divisor does not face", pin_turn_under());
    pin_require("a standby reach with force 0 sleeps", pin_force());
    pin_require("the selected weapon pair is excluded", pin_weapons());
    pin_require("an empty weapon slot is not noted", pin_weapon_idle());
    pin_require("a guard follow-up keeps extra 0", pin_follow());
    pin_require("a reclaim in sight queues", pin_sight());
    pin_require("the approach faces the cell", pin_approach());
#ifndef _WIN32
    expect_exit_zero("the last free slot is handed out", pin_last);
    expect_exit_zero("a hold stores the animation", pin_hold_ok);
    expect_abort("a full order list ends the program", pin_list_full);
    expect_abort("orders are required before a slot is taken", pin_orders_null);
    expect_abort("a missing feature table ends the program", pin_feature_null);
    expect_abort("a feature index at the count ends the program", pin_feature_edge);
    expect_abort("a missing animation table ends the program", pin_anim_null);
    expect_abort("an animation index at the count ends the program", pin_anim_edge);
    expect_abort("a missing sim tick ends the program", pin_sleep_null);
    expect_abort("a missing activity call ends the program", pin_activity_null);
    expect_abort("a missing sim state ends the choose", pin_choose_null);
    expect_abort("a missing weapon table ends the program", pin_weapons_null);
#endif
}

} // namespace

int main() {
    static World world;
    g = &world;
    install(world);
    run_block(
        feature_reclaim_cases,
        sizeof feature_reclaim_cases / sizeof feature_reclaim_cases[0],
        feature_reclaim_changes,
        feature_reclaim_calls,
        call_resurrect
    );
    run_block(
        area_reclaim_cases,
        sizeof area_reclaim_cases / sizeof area_reclaim_cases[0],
        area_reclaim_changes,
        area_reclaim_calls,
        call_reclaim
    );
    run_block(
        stand_by_cases,
        sizeof stand_by_cases / sizeof stand_by_cases[0],
        stand_by_changes,
        stand_by_calls,
        call_standby
    );
    run_block(
        wander_cases,
        sizeof wander_cases / sizeof wander_cases[0],
        wander_changes,
        wander_calls,
        call_wander
    );
    run_block(
        park_cases, sizeof park_cases / sizeof park_cases[0], park_changes, park_calls, call_park
    );
    run_block(
        ground_guard_cases,
        sizeof ground_guard_cases / sizeof ground_guard_cases[0],
        ground_guard_changes,
        ground_guard_calls,
        call_guard
    );
    pin_observed();
    return oa::test::check_exit_status();
}

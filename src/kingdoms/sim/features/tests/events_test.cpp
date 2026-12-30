// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature changes, animation ownership and match messages.
#include "oa/kingdoms/sim/features/events.hpp"

#include "oa/netgame/match_records/shaped.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <span>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::features;
namespace records = oa::netgame::match_records;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/features/tests/cases/events_test.txt"
};

enum ApplyBuffer : int8_t {
    apply_game,
    apply_defs,
    apply_plots,
    apply_anims,
    apply_session,
    apply_local,
    apply_other,
    apply_point,
    apply_unit,
    apply_origin,
    apply_sprites
};

struct ApplyCase {
    const char* name{};
    int32_t x{};
    int32_t z{};
    int32_t value{};
    oa::test::Ref game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_mission{};
    uint32_t game_suppress{};
    int32_t game_windx{};
    int32_t game_windz{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    oa::test::Ref game_local{};
    uint8_t game_status{};
    uint32_t game_other{};
    oa::test::Ref game_away{};
    uint8_t game_state{};
    uint32_t defs_first{};
    uint32_t defs_picture{};
    uint32_t defs_size{};
    oa::test::Ref defs_burn{};
    oa::test::Ref defs_shadow{};
    oa::test::Ref defs_die{};
    oa::test::Ref defs_shade{};
    oa::test::Ref defs_front{};
    oa::test::Ref defs_back{};
    uint32_t defs_effect{};
    uint16_t defs_timer{};
    uint16_t defs_damage{};
    uint16_t defs_dead{};
    uint16_t defs_burnt{};
    uint8_t defs_spread{};
    uint32_t defs_flags{};
    uint16_t plots_anchor{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_tail{};
    uint16_t plots_offset{};
    uint8_t plots_height{};
    uint16_t plots_near{};
    uint16_t plots_first{};
    uint16_t plots_next{};
    int16_t anims_link{};
    int16_t anims_prev{};
    uint8_t anims_bits{};
    int16_t anims_next{};
    int16_t anims_prior{};
    uint32_t anims_model{};
    int32_t anims_x{};
    int32_t anims_y{};
    int32_t anims_z{};
    uint16_t anims_damage{};
    int16_t anims_column{};
    int16_t anims_row{};
    uint16_t anims_kind{};
    uint8_t anims_allow{};
    int16_t anims_third{};
    int16_t anims_back{};
    int16_t anims_overflow_next{};
    int16_t anims_overflow_prev{};
    uint32_t session_kind{};
    uint8_t local_host{};
    uint8_t other_host{};
    int32_t point_x{};
    int32_t point_z{};
    oa::test::Ref unit_seat{};
    int16_t origin_x{};
    int16_t origin_z{};
    uint16_t sprites_burn_count{};
    uint16_t sprites_burn_repeat{};
    uint16_t sprites_burn_duration{};
    uint16_t sprites_shadow_count{};
    uint16_t sprites_shadow_repeat{};
    uint16_t sprites_shadow_duration{};
    uint16_t sprites_die_count{};
    uint16_t sprites_die_repeat{};
    uint16_t sprites_die_duration{};
    uint16_t sprites_shade_count{};
    uint16_t sprites_shade_repeat{};
    uint16_t sprites_shade_duration{};
    uint16_t sprites_front_count{};
    uint16_t sprites_front_repeat{};
    uint16_t sprites_front_duration{};
    uint16_t sprites_back_count{};
    uint16_t sprites_back_repeat{};
    uint16_t sprites_back_duration{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into apply_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into apply_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ApplyCalled : uint8_t {
    apply_calls_stamp,
    apply_calls_release,
    apply_calls_broadcast,
    apply_calls_directed,
    apply_calls_ignite
};

inline const auto& apply_cases = reference_file.cases<ApplyCase, 19>("apply");
inline const auto& apply_changes = reference_file.changes<227>("apply");
inline const auto& apply_calls = reference_file.calls<ApplyCalled, 2, 4>("apply");

enum BurnBuffer : int8_t {
    burn_game,
    burn_defs,
    burn_plots,
    burn_anims,
    burn_session,
    burn_local,
    burn_other,
    burn_point,
    burn_unit,
    burn_origin,
    burn_sprites
};

struct BurnCase {
    const char* name{};
    int32_t x{};
    int32_t z{};
    int32_t value{};
    oa::test::Ref game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_mission{};
    uint32_t game_suppress{};
    int32_t game_windx{};
    int32_t game_windz{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    oa::test::Ref game_local{};
    uint8_t game_status{};
    uint32_t game_other{};
    oa::test::Ref game_away{};
    uint8_t game_state{};
    uint32_t defs_first{};
    uint32_t defs_picture{};
    uint32_t defs_size{};
    oa::test::Ref defs_burn{};
    oa::test::Ref defs_shadow{};
    oa::test::Ref defs_die{};
    oa::test::Ref defs_shade{};
    oa::test::Ref defs_front{};
    oa::test::Ref defs_back{};
    uint32_t defs_effect{};
    uint16_t defs_timer{};
    uint16_t defs_damage{};
    uint16_t defs_dead{};
    uint16_t defs_burnt{};
    uint8_t defs_spread{};
    uint32_t defs_flags{};
    uint16_t plots_anchor{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_tail{};
    uint16_t plots_offset{};
    uint8_t plots_height{};
    uint16_t plots_near{};
    uint16_t plots_first{};
    uint16_t plots_next{};
    int16_t anims_link{};
    int16_t anims_prev{};
    uint8_t anims_bits{};
    int16_t anims_next{};
    int16_t anims_prior{};
    uint32_t anims_model{};
    int32_t anims_x{};
    int32_t anims_y{};
    int32_t anims_z{};
    uint16_t anims_damage{};
    int16_t anims_column{};
    int16_t anims_row{};
    uint16_t anims_kind{};
    uint8_t anims_allow{};
    int16_t anims_third{};
    int16_t anims_back{};
    uint32_t session_kind{};
    uint8_t local_host{};
    uint8_t other_host{};
    int32_t point_x{};
    int32_t point_z{};
    oa::test::Ref unit_seat{};
    int16_t origin_x{};
    int16_t origin_z{};
    uint16_t sprites_burn_count{};
    uint16_t sprites_burn_repeat{};
    uint16_t sprites_burn_duration{};
    uint16_t sprites_shadow_count{};
    uint16_t sprites_shadow_repeat{};
    uint16_t sprites_shadow_duration{};
    uint16_t sprites_die_count{};
    uint16_t sprites_die_repeat{};
    uint16_t sprites_die_duration{};
    uint16_t sprites_shade_count{};
    uint16_t sprites_shade_repeat{};
    uint16_t sprites_shade_duration{};
    uint16_t sprites_front_count{};
    uint16_t sprites_front_repeat{};
    uint16_t sprites_front_duration{};
    uint16_t sprites_back_count{};
    uint16_t sprites_back_repeat{};
    uint16_t sprites_back_duration{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into burn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into burn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BurnCalled : uint8_t {
    burn_calls_stamp,
    burn_calls_release,
    burn_calls_broadcast,
    burn_calls_directed,
    burn_calls_ignite
};

inline const auto& burn_cases = reference_file.cases<BurnCase, 16>("burn");
inline const auto& burn_changes = reference_file.changes<263>("burn");
inline const auto& burn_calls = reference_file.calls<BurnCalled, 3, 7>("burn");

enum DamageBuffer : int8_t {
    damage_game,
    damage_defs,
    damage_plots,
    damage_anims,
    damage_session,
    damage_local,
    damage_other,
    damage_point,
    damage_unit,
    damage_origin,
    damage_sprites
};

struct DamageCase {
    const char* name{};
    oa::test::Ref target{};
    int32_t x{};
    int32_t z{};
    uint16_t amount{};
    int32_t value{};
    oa::test::Ref game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_mission{};
    uint32_t game_suppress{};
    int32_t game_windx{};
    int32_t game_windz{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    oa::test::Ref game_local{};
    uint8_t game_status{};
    uint32_t game_other{};
    oa::test::Ref game_away{};
    uint8_t game_state{};
    uint8_t game_periodic{};
    oa::test::Ref game_setup2{};
    oa::test::Ref game_setup3{};
    oa::test::Ref game_setup4{};
    oa::test::Ref game_setup5{};
    oa::test::Ref game_setup6{};
    oa::test::Ref game_setup7{};
    oa::test::Ref game_setup8{};
    oa::test::Ref game_setup9{};
    uint8_t game_limit_status{};
    uint32_t game_limit_id{};
    uint32_t defs_first{};
    uint32_t defs_picture{};
    uint32_t defs_size{};
    oa::test::Ref defs_burn{};
    oa::test::Ref defs_shadow{};
    oa::test::Ref defs_die{};
    oa::test::Ref defs_shade{};
    oa::test::Ref defs_front{};
    oa::test::Ref defs_back{};
    uint32_t defs_effect{};
    uint16_t defs_timer{};
    uint16_t defs_damage{};
    uint16_t defs_dead{};
    uint16_t defs_burnt{};
    uint8_t defs_spread{};
    uint32_t defs_flags{};
    uint16_t plots_anchor{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_tail{};
    uint16_t plots_offset{};
    uint8_t plots_height{};
    uint16_t plots_near{};
    uint16_t plots_first{};
    uint16_t plots_next{};
    int16_t anims_link{};
    int16_t anims_prev{};
    uint8_t anims_bits{};
    int16_t anims_next{};
    int16_t anims_prior{};
    uint32_t anims_model{};
    int32_t anims_x{};
    int32_t anims_y{};
    int32_t anims_z{};
    uint16_t anims_damage{};
    int16_t anims_column{};
    int16_t anims_row{};
    uint16_t anims_kind{};
    uint8_t anims_allow{};
    int16_t anims_third{};
    int16_t anims_back{};
    uint32_t session_kind{};
    uint8_t local_host{};
    uint8_t other_host{};
    int32_t point_x{};
    int32_t point_z{};
    oa::test::Ref unit_seat{};
    int16_t origin_x{};
    int16_t origin_z{};
    uint16_t sprites_burn_count{};
    uint16_t sprites_burn_repeat{};
    uint16_t sprites_burn_duration{};
    uint16_t sprites_shadow_count{};
    uint16_t sprites_shadow_repeat{};
    uint16_t sprites_shadow_duration{};
    uint16_t sprites_die_count{};
    uint16_t sprites_die_repeat{};
    uint16_t sprites_die_duration{};
    uint16_t sprites_shade_count{};
    uint16_t sprites_shade_repeat{};
    uint16_t sprites_shade_duration{};
    uint16_t sprites_front_count{};
    uint16_t sprites_front_repeat{};
    uint16_t sprites_front_duration{};
    uint16_t sprites_back_count{};
    uint16_t sprites_back_repeat{};
    uint16_t sprites_back_duration{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into damage_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into damage_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DamageCalled : uint8_t {
    damage_calls_stamp,
    damage_calls_release,
    damage_calls_broadcast,
    damage_calls_directed,
    damage_calls_ignite
};

inline const auto& damage_cases = reference_file.cases<DamageCase, 28>("damage");
inline const auto& damage_changes = reference_file.changes<127>("damage");
inline const auto& damage_calls = reference_file.calls<DamageCalled, 4, 20>("damage");

enum FollowupBuffer : int8_t {
    followup_game,
    followup_defs,
    followup_plots,
    followup_anims,
    followup_session,
    followup_local,
    followup_other,
    followup_point,
    followup_unit,
    followup_origin,
    followup_sprites
};

struct FollowupCase {
    const char* name{};
    oa::test::Ref actor{};
    oa::test::Ref location{};
    oa::test::Ref game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_mission{};
    uint32_t game_suppress{};
    int32_t game_windx{};
    int32_t game_windz{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    oa::test::Ref game_local{};
    uint8_t game_status{};
    uint32_t game_other{};
    oa::test::Ref game_away{};
    uint8_t game_state{};
    uint32_t defs_first{};
    uint32_t defs_picture{};
    uint32_t defs_size{};
    oa::test::Ref defs_burn{};
    oa::test::Ref defs_shadow{};
    oa::test::Ref defs_die{};
    oa::test::Ref defs_shade{};
    oa::test::Ref defs_front{};
    oa::test::Ref defs_back{};
    uint32_t defs_effect{};
    uint16_t defs_timer{};
    uint16_t defs_damage{};
    uint16_t defs_dead{};
    uint16_t defs_burnt{};
    uint8_t defs_spread{};
    uint32_t defs_flags{};
    uint16_t plots_anchor{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_tail{};
    uint16_t plots_offset{};
    uint8_t plots_height{};
    uint16_t plots_near{};
    uint16_t plots_first{};
    uint16_t plots_next{};
    int16_t anims_link{};
    int16_t anims_prev{};
    uint8_t anims_bits{};
    int16_t anims_next{};
    int16_t anims_prior{};
    uint32_t anims_model{};
    int32_t anims_x{};
    int32_t anims_y{};
    int32_t anims_z{};
    uint16_t anims_damage{};
    int16_t anims_column{};
    int16_t anims_row{};
    uint16_t anims_kind{};
    uint8_t anims_allow{};
    int16_t anims_third{};
    int16_t anims_back{};
    uint32_t session_kind{};
    uint8_t local_host{};
    uint8_t other_host{};
    int32_t point_x{};
    int32_t point_z{};
    oa::test::Ref unit_seat{};
    int16_t origin_x{};
    int16_t origin_z{};
    uint16_t sprites_burn_count{};
    uint16_t sprites_burn_repeat{};
    uint16_t sprites_burn_duration{};
    uint16_t sprites_shadow_count{};
    uint16_t sprites_shadow_repeat{};
    uint16_t sprites_shadow_duration{};
    uint16_t sprites_die_count{};
    uint16_t sprites_die_repeat{};
    uint16_t sprites_die_duration{};
    uint16_t sprites_shade_count{};
    uint16_t sprites_shade_repeat{};
    uint16_t sprites_shade_duration{};
    uint16_t sprites_front_count{};
    uint16_t sprites_front_repeat{};
    uint16_t sprites_front_duration{};
    uint16_t sprites_back_count{};
    uint16_t sprites_back_repeat{};
    uint16_t sprites_back_duration{};
    oa::test::Ref match{};
    uint32_t seed{};
    uint32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into followup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into followup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FollowupCalled : uint8_t {
    followup_calls_stamp,
    followup_calls_release,
    followup_calls_broadcast,
    followup_calls_directed,
    followup_calls_ignite
};

inline const auto& followup_cases = reference_file.cases<FollowupCase, 13>("followup");
inline const auto& followup_changes = reference_file.changes<111>("followup");
inline const auto& followup_calls = reference_file.calls<FollowupCalled, 3, 5>("followup");

enum ReplaceBuffer : int8_t {
    replace_game,
    replace_defs,
    replace_plots,
    replace_anims,
    replace_session,
    replace_local,
    replace_other,
    replace_point,
    replace_unit,
    replace_origin,
    replace_sprites
};

struct ReplaceCase {
    const char* name{};
    int32_t x{};
    int32_t z{};
    uint8_t value{};
    oa::test::Ref game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_mission{};
    uint32_t game_suppress{};
    int32_t game_windx{};
    int32_t game_windz{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    oa::test::Ref game_local{};
    uint8_t game_status{};
    uint32_t game_other{};
    oa::test::Ref game_away{};
    uint8_t game_state{};
    uint32_t defs_first{};
    uint32_t defs_picture{};
    uint32_t defs_size{};
    oa::test::Ref defs_burn{};
    oa::test::Ref defs_shadow{};
    oa::test::Ref defs_die{};
    oa::test::Ref defs_shade{};
    oa::test::Ref defs_front{};
    oa::test::Ref defs_back{};
    uint32_t defs_effect{};
    uint16_t defs_timer{};
    uint16_t defs_damage{};
    uint16_t defs_dead{};
    uint16_t defs_burnt{};
    uint8_t defs_spread{};
    uint32_t defs_flags{};
    uint16_t plots_anchor{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_tail{};
    uint16_t plots_offset{};
    uint8_t plots_height{};
    uint16_t plots_near{};
    uint16_t plots_first{};
    uint16_t plots_next{};
    int16_t anims_link{};
    int16_t anims_prev{};
    uint8_t anims_bits{};
    int16_t anims_next{};
    int16_t anims_prior{};
    uint32_t anims_model{};
    int32_t anims_x{};
    int32_t anims_y{};
    int32_t anims_z{};
    uint16_t anims_damage{};
    int16_t anims_column{};
    int16_t anims_row{};
    uint16_t anims_kind{};
    uint8_t anims_allow{};
    int16_t anims_third{};
    int16_t anims_back{};
    uint32_t session_kind{};
    uint8_t local_host{};
    uint8_t other_host{};
    int32_t point_x{};
    int32_t point_z{};
    oa::test::Ref unit_seat{};
    int16_t origin_x{};
    int16_t origin_z{};
    uint16_t sprites_burn_count{};
    uint16_t sprites_burn_repeat{};
    uint16_t sprites_burn_duration{};
    uint16_t sprites_shadow_count{};
    uint16_t sprites_shadow_repeat{};
    uint16_t sprites_shadow_duration{};
    uint16_t sprites_die_count{};
    uint16_t sprites_die_repeat{};
    uint16_t sprites_die_duration{};
    uint16_t sprites_shade_count{};
    uint16_t sprites_shade_repeat{};
    uint16_t sprites_shade_duration{};
    uint16_t sprites_front_count{};
    uint16_t sprites_front_repeat{};
    uint16_t sprites_front_duration{};
    uint16_t sprites_back_count{};
    uint16_t sprites_back_repeat{};
    uint16_t sprites_back_duration{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into replace_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into replace_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReplaceCalled : uint8_t {
    replace_calls_stamp,
    replace_calls_release,
    replace_calls_broadcast,
    replace_calls_directed,
    replace_calls_ignite
};

inline const auto& replace_cases = reference_file.cases<ReplaceCase, 9>("replace");
inline const auto& replace_changes = reference_file.changes<41>("replace");
inline const auto& replace_calls = reference_file.calls<ReplaceCalled, 2, 10>("replace");

enum RestoreBuffer : int8_t {
    restore_game,
    restore_defs,
    restore_plots,
    restore_anims,
    restore_session,
    restore_local,
    restore_other,
    restore_point,
    restore_unit,
    restore_origin,
    restore_sprites
};

struct RestoreCase {
    const char* name{};
    oa::test::Ref animation{};
    oa::test::Ref game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_mission{};
    uint32_t game_suppress{};
    int32_t game_windx{};
    int32_t game_windz{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    oa::test::Ref game_local{};
    uint8_t game_status{};
    uint32_t game_other{};
    oa::test::Ref game_away{};
    uint8_t game_state{};
    uint32_t defs_first{};
    uint32_t defs_picture{};
    uint32_t defs_size{};
    oa::test::Ref defs_burn{};
    oa::test::Ref defs_shadow{};
    oa::test::Ref defs_die{};
    oa::test::Ref defs_shade{};
    oa::test::Ref defs_front{};
    oa::test::Ref defs_back{};
    uint32_t defs_effect{};
    uint16_t defs_timer{};
    uint16_t defs_damage{};
    uint16_t defs_dead{};
    uint16_t defs_burnt{};
    uint8_t defs_spread{};
    uint32_t defs_flags{};
    uint16_t plots_anchor{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_tail{};
    uint16_t plots_offset{};
    uint8_t plots_height{};
    uint16_t plots_near{};
    uint16_t plots_first{};
    uint16_t plots_next{};
    int16_t anims_link{};
    int16_t anims_prev{};
    uint8_t anims_bits{};
    int16_t anims_next{};
    int16_t anims_prior{};
    uint32_t anims_model{};
    int32_t anims_x{};
    int32_t anims_y{};
    int32_t anims_z{};
    uint16_t anims_damage{};
    int16_t anims_column{};
    int16_t anims_row{};
    uint16_t anims_kind{};
    uint8_t anims_allow{};
    int16_t anims_third{};
    int16_t anims_back{};
    uint32_t session_kind{};
    uint8_t local_host{};
    uint8_t other_host{};
    int32_t point_x{};
    int32_t point_z{};
    oa::test::Ref unit_seat{};
    int16_t origin_x{};
    int16_t origin_z{};
    uint16_t sprites_burn_count{};
    uint16_t sprites_burn_repeat{};
    uint16_t sprites_burn_duration{};
    uint16_t sprites_shadow_count{};
    uint16_t sprites_shadow_repeat{};
    uint16_t sprites_shadow_duration{};
    uint16_t sprites_die_count{};
    uint16_t sprites_die_repeat{};
    uint16_t sprites_die_duration{};
    uint16_t sprites_shade_count{};
    uint16_t sprites_shade_repeat{};
    uint16_t sprites_shade_duration{};
    uint16_t sprites_front_count{};
    uint16_t sprites_front_repeat{};
    uint16_t sprites_front_duration{};
    uint16_t sprites_back_count{};
    uint16_t sprites_back_repeat{};
    uint16_t sprites_back_duration{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into restore_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into restore_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RestoreCalled : uint8_t {
    restore_calls_stamp,
    restore_calls_release,
    restore_calls_broadcast,
    restore_calls_directed,
    restore_calls_ignite
};

inline const auto& restore_cases = reference_file.cases<RestoreCase, 5>("restore");
inline const auto& restore_changes = reference_file.changes<29>("restore");
inline const auto& restore_calls = reference_file.calls<RestoreCalled, 2, 5>("restore");

enum SpreadBuffer : int8_t {
    spread_game,
    spread_defs,
    spread_plots,
    spread_anims,
    spread_session,
    spread_local,
    spread_other,
    spread_point,
    spread_unit,
    spread_origin,
    spread_sprites
};

struct SpreadCase {
    const char* name{};
    oa::test::Ref definition{};
    oa::test::Ref origin_arg{};
    oa::test::Ref game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_mission{};
    uint32_t game_suppress{};
    int32_t game_windx{};
    int32_t game_windz{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    oa::test::Ref game_local{};
    uint8_t game_status{};
    uint32_t game_other{};
    oa::test::Ref game_away{};
    uint8_t game_state{};
    uint32_t defs_first{};
    uint32_t defs_picture{};
    uint32_t defs_size{};
    oa::test::Ref defs_burn{};
    oa::test::Ref defs_shadow{};
    oa::test::Ref defs_die{};
    oa::test::Ref defs_shade{};
    oa::test::Ref defs_front{};
    oa::test::Ref defs_back{};
    uint32_t defs_effect{};
    uint16_t defs_timer{};
    uint16_t defs_damage{};
    uint16_t defs_dead{};
    uint16_t defs_burnt{};
    uint8_t defs_spread{};
    uint32_t defs_flags{};
    uint16_t plots_anchor{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_tail{};
    uint16_t plots_offset{};
    uint8_t plots_height{};
    uint16_t plots_near{};
    uint16_t plots_first{};
    uint16_t plots_next{};
    uint16_t plots_south{};
    int16_t anims_link{};
    int16_t anims_prev{};
    uint8_t anims_bits{};
    int16_t anims_next{};
    int16_t anims_prior{};
    uint32_t anims_model{};
    int32_t anims_x{};
    int32_t anims_y{};
    int32_t anims_z{};
    uint16_t anims_damage{};
    int16_t anims_column{};
    int16_t anims_row{};
    uint16_t anims_kind{};
    uint8_t anims_allow{};
    int16_t anims_third{};
    int16_t anims_back{};
    uint32_t session_kind{};
    uint8_t local_host{};
    uint8_t other_host{};
    int32_t point_x{};
    int32_t point_z{};
    oa::test::Ref unit_seat{};
    int16_t origin_x{};
    int16_t origin_z{};
    uint16_t sprites_burn_count{};
    uint16_t sprites_burn_repeat{};
    uint16_t sprites_burn_duration{};
    uint16_t sprites_shadow_count{};
    uint16_t sprites_shadow_repeat{};
    uint16_t sprites_shadow_duration{};
    uint16_t sprites_die_count{};
    uint16_t sprites_die_repeat{};
    uint16_t sprites_die_duration{};
    uint16_t sprites_shade_count{};
    uint16_t sprites_shade_repeat{};
    uint16_t sprites_shade_duration{};
    uint16_t sprites_front_count{};
    uint16_t sprites_front_repeat{};
    uint16_t sprites_front_duration{};
    uint16_t sprites_back_count{};
    uint16_t sprites_back_repeat{};
    uint16_t sprites_back_duration{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into spread_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spread_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpreadCalled : uint8_t {
    spread_calls_stamp,
    spread_calls_release,
    spread_calls_broadcast,
    spread_calls_directed,
    spread_calls_ignite
};

inline const auto& spread_cases = reference_file.cases<SpreadCase, 16>("spread");
inline const auto& spread_changes = reference_file.changes<292>("spread");
inline const auto& spread_calls = reference_file.calls<SpreadCalled, 3, 13>("spread");

/// Bytes passed by address during one call, copied before the callback returns.
struct Payload {
    uint32_t call{};
    uint32_t size{};
    uint8_t bytes[12]{};
};

inline constexpr Payload burn_payloads[] = {
    {0, 6, {12, 2, 1, 0, 1, 0}},
    {1, 6, {12, 2, 1, 0, 1, 0}},
    {2, 6, {12, 2, 1, 0, 1, 0}},
    {3, 6, {12, 2, 1, 0, 1, 0}},
    {4, 6, {12, 2, 1, 0, 1, 0}},
    {5, 6, {12, 2, 4, 0, 1, 0}},
    {6, 6, {12, 2, 4, 0, 1, 0}},
};
inline constexpr Payload damage_payloads[] = {
    {0, 8, {13, 54, 1, 255, 255, 77, 1, 2}},
    {1, 8, {13, 1, 0, 1, 0, 4, 0, 0}},
    {3, 6, {12, 1, 1, 0, 1, 0}},
    {5, 6, {12, 1, 1, 0, 1, 0}},
    {6, 6, {12, 2, 1, 0, 1, 0}},
    {9, 6, {12, 1, 1, 0, 1, 0}},
    {11, 6, {12, 1, 1, 0, 1, 0}},
    {13, 6, {12, 1, 1, 0, 1, 0}},
    {15, 6, {12, 1, 1, 0, 1, 0}},
    {16, 6, {12, 1, 4, 0, 1, 0}},
    {17, 6, {12, 2, 4, 0, 1, 0}},
    {18, 8, {13, 54, 1, 255, 255, 77, 1, 2}},
    {19, 8, {13, 54, 1, 255, 255, 77, 1, 2}},
};
inline constexpr Payload followup_payloads[] = {
    {0, 6, {12, 3, 1, 0, 1, 0}},
    {1, 6, {12, 3, 2, 0, 2, 0}},
    {2, 6, {12, 3, 1, 0, 1, 0}},
    {3, 6, {12, 3, 0, 0, 0, 0}},
    {4, 6, {12, 3, 4, 0, 1, 0}},
};
inline constexpr Payload spread_payloads[] = {
    {0, 6, {12, 2, 4, 0, 1, 0}},
    {1, 6, {12, 2, 5, 0, 1, 0}},
    {2, 6, {12, 2, 4, 0, 1, 0}},
    {3, 6, {12, 2, 5, 0, 1, 0}},
    {4, 12, {0, 0, 32, 0, 0, 0, 41, 0, 0, 0, 32, 0}},
    {5, 6, {12, 2, 1, 0, 1, 0}},
    {6, 6, {12, 2, 4, 0, 1, 0}},
    {7, 6, {12, 2, 5, 0, 1, 0}},
    {8, 6, {12, 2, 1, 0, 1, 0}},
    {9, 6, {12, 2, 5, 0, 1, 0}},
    {10, 6, {12, 2, 4, 0, 1, 0}},
    {11, 6, {12, 2, 1, 0, 1, 0}},
    {12, 6, {12, 2, 1, 0, 4, 0}},
};

/// Buffers used by the match. A reclaim on an exhausted pool writes the
/// additional record just past the normal pool. A second spare record
/// exercises the path for a free head beyond that last usable index.
struct State {
    KingdomsGame game{};
    std::array<KingdomsFeature, 2> definitions{};
    std::array<map::MapPlot, 64> plots{};
    std::array<FeatureAnimation, OA_KINGDOMS_FEATURE_ANIM_COUNT + 2> animations{};
    KingdomsPlayerInfo local{};
    KingdomsPlayerInfo other{};
    KingdomsUnit unit{};
    map::CellPoint point{};
    map::CellIndex origin{};
    uint32_t session{};

    template <class Case>
    void fill(const Case& c) {
        game.feature_index = c.game_active;
        game.feature_slot = c.game_settled;
        game.feature_extra = static_cast<uint32_t>(c.game_free);
        game.map_tiles_x = c.game_width;
        game.map_tiles_y = c.game_height;
        game.feature_def_count = c.game_count;
        game.wind_x = c.game_windx;
        game.wind_y = c.game_windz;
        game.mission = static_cast<oa_ref32>(c.game_mission.buffer);
        game.feature_anim = static_cast<oa_ref32>(c.game_anims.buffer);
        game.feature_defs = static_cast<oa_ref32>(c.game_defs.buffer);
        game.plot_memory = static_cast<oa_ref32>(c.game_plots.buffer);
        game.players[0].occupied = c.game_occupied;
        game.players[0].directplay_id = c.game_sender;
        game.players[0].player_info = static_cast<oa_ref32>(c.game_local.buffer);
        game.players[0].status = c.game_status;
        game.players[1].directplay_id = c.game_other;
        game.players[1].player_info = static_cast<oa_ref32>(c.game_away.buffer);
        game.players[1].status = c.game_state;
        if constexpr (requires { c.game_periodic; }) {
            game.periodic_seat = c.game_periodic;
            const std::array others{
                c.game_setup2,
                c.game_setup3,
                c.game_setup4,
                c.game_setup5,
                c.game_setup6,
                c.game_setup7,
                c.game_setup8,
                c.game_setup9
            };
            for (size_t i = 0; i < others.size(); ++i) {
                if (others[i].buffer >= 0)
                    game.players[i + 2].player_info = static_cast<oa_ref32>(others[i].buffer);
            }
            game.players[10].status = c.game_limit_status;
            game.players[10].directplay_id = c.game_limit_id;
        }
        local.host = c.local_host;
        other.host = c.other_host;
        definitions[0].footprint_x = static_cast<uint16_t>(c.defs_first);
        definitions[0].footprint_z = static_cast<uint16_t>(c.defs_first >> 16);
        definitions[0].flags = c.defs_picture;
        auto& def = definitions[1];
        def.footprint_x = static_cast<uint16_t>(c.defs_size);
        def.footprint_z = static_cast<uint16_t>(c.defs_size >> 16);
        def.seq_name_burn = static_cast<oa_ref32>(c.defs_burn.offset);
        def.seq_name_burn_shadow = static_cast<oa_ref32>(c.defs_shadow.offset);
        def.seq_name_die = static_cast<oa_ref32>(c.defs_die.offset);
        def.seq_name_die_shadow = static_cast<oa_ref32>(c.defs_shade.offset);
        def.seq_name_front_flame = static_cast<oa_ref32>(c.defs_front.offset);
        def.seq_name_back_flame = static_cast<oa_ref32>(c.defs_back.offset);
        def.burn_weapon = c.defs_effect;
        def.spark_time = c.defs_timer;
        def.damage = c.defs_damage;
        def.dead_feature = c.defs_dead;
        def.burnt_feature = c.defs_burnt;
        def.spread_chance = c.defs_spread;
        def.flags = c.defs_flags;
        plots[9].feature = c.plots_anchor;
        plots[9].back_z = static_cast<uint8_t>(c.plots_slot);
        plots[9].back_x = static_cast<uint8_t>(c.plots_slot >> 8);
        plots[9].marks = c.plots_marks;
        plots[18].feature = c.plots_tail;
        plots[18].back_z = static_cast<uint8_t>(c.plots_offset);
        plots[18].back_x = static_cast<uint8_t>(c.plots_offset >> 8);
        plots[18].height = c.plots_height;
        plots[12].feature = c.plots_near;
        plots[13].feature = c.plots_first;
        plots[15].feature = c.plots_next;
        if constexpr (requires { c.plots_south; })
            plots[33].feature = c.plots_south;
        if constexpr (requires { c.anims_overflow_next; }) {
            animations[2049].next = c.anims_overflow_next;
            animations[2049].prev = c.anims_overflow_prev;
        }
        animations[0].next = c.anims_link;
        animations[0].prev = c.anims_prev;
        animations[0].allow = c.anims_bits;
        auto& old = animations[1];
        old.next = c.anims_next;
        old.prev = c.anims_prior;
        old.model = c.anims_model;
        old.pos_x = c.anims_x;
        old.pos_y = c.anims_y;
        old.pos_z = c.anims_z;
        old.damage = c.anims_damage;
        old.cell_x = c.anims_column;
        old.cell_z = c.anims_row;
        old.definition = c.anims_kind;
        old.allow = c.anims_allow;
        animations[2].next = c.anims_third;
        animations[2].prev = c.anims_back;
        session = c.session_kind;
        point = {c.point_x, 0, c.point_z};
        origin = {c.origin_x, c.origin_z};
        unit.seat = static_cast<oa_ref32>(c.unit_seat.offset);
    }

    template <class Change>
    void change(const Change& row) {
        auto set = [&](auto& record) {
            auto bytes = std::as_writable_bytes(std::span{&record, 1});
            OA_CHECK(row.offset < bytes.size());
            if (row.offset < bytes.size())
                bytes[row.offset] = static_cast<std::byte>(row.value);
        };
        switch (row.buffer) {
        case burn_game:
            set(game);
            break;
        case burn_plots:
            set(plots);
            break;
        case burn_anims:
            set(animations);
            break;
        default:
            OA_CHECK(false);
            break;
        }
    }
};

/// The same callback order and argument numbering apply across the seven sets.
struct Arg {
    int8_t buffer;
    int64_t offset;

    Arg(uint32_t value) : buffer(-1), offset(value) {}

    Arg(int8_t index, int64_t position) : buffer(index), offset(position) {}
};

template <class Call>
struct Fixture {
    State state{};
    std::unique_ptr<KingdomsFeature[]> extended{};
    std::array<oa::formats::gaf::Sequence, 6> sequences{};
    FeatureObjects objects{state.game, state.plots, state.definitions, state.animations};
    uint32_t seed{};
    FeatureEvents events{objects, seed};
    std::span<const Call> calls;
    std::span<const Payload> payloads;
    uint32_t at{};
    uint32_t end{};

    void observe(
        uint8_t kind,
        std::initializer_list<Arg> args,
        const void* bytes = nullptr,
        std::size_t size = 0
    ) {
        OA_CHECK(at < end);
        if (at >= end)
            return;
        const auto& call = calls[at];
        OA_CHECK(kind == call.called);
        OA_CHECK(args.size() == call.argument_count);
        OA_CHECK(call.argument_count <= std::size(call.arguments));
        if (args.size() == call.argument_count && args.size() <= std::size(call.arguments)) {
            std::size_t i = 0;
            for (auto arg : args) {
                OA_CHECK(arg.buffer == call.arguments[i].buffer);
                OA_CHECK(arg.offset == call.arguments[i].offset);
                ++i;
            }
        }
        bool found = false;
        for (const auto& payload : payloads) {
            if (payload.call == at) {
                found = true;
                OA_CHECK(
                    bytes && payload.size == size && std::memcmp(payload.bytes, bytes, size) == 0
                );
            }
        }
        OA_CHECK(found == (bytes != nullptr));
        ++at;
    }

    template <class Case>
    Fixture(const Case& c, std::span<const Call> expected, std::span<const Payload> data)
        : seed(c.seed), calls(expected), payloads(data), at(c.first_call),
          end(c.first_call + c.call_count) {
        state.fill(c);
        // Reserved plot words must ignore stale data beyond the live
        // definitions, even when a matching picture is still in storage.
        if (std::any_of(state.plots.begin(), state.plots.end(), [](const auto& plot) {
                return plot.feature == 65530;
            })) {
            extended = std::make_unique<KingdomsFeature[]>(65531);
            std::copy(state.definitions.begin(), state.definitions.end(), extended.get());
            extended[65530] = state.definitions[1];
            objects.definitions = {extended.get(), 65531};
        }
        objects.hooks.context = this;
        objects.hooks.stamp = [](void* p, uint32_t key, uint32_t footprint) {
            static_cast<Fixture*>(p)->observe(burn_calls_stamp, {key, footprint});
        };
        objects.hooks.release_model = [](void* p, oa_ref32 model) {
            static_cast<Fixture*>(p)->observe(burn_calls_release, {model});
        };
        events.suppress_damage = c.game_suppress;
        events.context = this;
        events.session_kind = [](void* p, oa_ref32 id) {
            OA_CHECK(id == burn_session);
            return static_cast<Fixture*>(p)->state.session;
        };
        events.info = [](void* p, oa_ref32 id) -> const KingdomsPlayerInfo* {
            auto& s = static_cast<Fixture*>(p)->state;
            OA_CHECK(id == burn_local || id == burn_other);
            return id == burn_local ? &s.local : &s.other;
        };
        events.player = [](void* p, oa_ref32 id) -> const KingdomsPlayer* {
            auto& s = static_cast<Fixture*>(p)->state;
            OA_CHECK(id == offsetof(KingdomsGame, players) + sizeof(KingdomsPlayer));
            return &s.game.players[1];
        };
        const auto setup = [&](size_t i, uint16_t count, uint16_t duration, uint16_t repeat) {
            auto& sequence = sequences[i];
            sequence.frames.resize(count);
            sequence.frames[0].duration = duration;
            sequence.repeat_flags = repeat;
        };
        setup(0, c.sprites_burn_count, c.sprites_burn_duration, c.sprites_burn_repeat);
        setup(1, c.sprites_shadow_count, c.sprites_shadow_duration, c.sprites_shadow_repeat);
        setup(2, c.sprites_die_count, c.sprites_die_duration, c.sprites_die_repeat);
        setup(3, c.sprites_shade_count, c.sprites_shade_duration, c.sprites_shade_repeat);
        setup(4, c.sprites_front_count, c.sprites_front_duration, c.sprites_front_repeat);
        setup(5, c.sprites_back_count, c.sprites_back_duration, c.sprites_back_repeat);
        events.sequence = [](void* p, oa_ref32 handle) -> const oa::formats::gaf::Sequence* {
            OA_CHECK(handle && (handle - 1) % 48 == 0);
            if (!handle || (handle - 1) / 48 >= 6)
                return nullptr;
            return &static_cast<Fixture*>(p)->sequences[(handle - 1) / 48];
        };
        events.broadcast = [](void* p, uint32_t sender, const FeatureEvent& event) {
            std::array<uint8_t, 6> bytes{};
            std::size_t length{};
            const auto error = records::encode_shaped(
                event,
                FeatureEvent::type,
                6,
                bytes.data(),
                bytes.size(),
                &length,
                [](auto& writer, auto& record) { records::visit_fields(writer, record); }
            );
            OA_CHECK(error == oa::netgame::WireError::ok);
            static_cast<Fixture*>(p)->observe(
                burn_calls_broadcast,
                {sender, {-2, 0}, static_cast<uint32_t>(length)},
                bytes.data(),
                length
            );
        };
        events.directed =
            [](void* p, uint32_t sender, uint32_t host, const FeatureDamageRequest& request) {
                static_cast<Fixture*>(p)->observe(
                    burn_calls_directed,
                    {sender, host, {-2, 0}, sizeof request},
                    &request,
                    sizeof request
                );
            };
        events.ignite = [](void* p, oa_ref32 effect, const map::CellPoint& point) {
            static_cast<Fixture*>(p)->observe(
                burn_calls_ignite, {effect, {-2, 0}}, &point, sizeof point
            );
        };
    }
};

/// Apply only the recorded changes to the initial buffers. Comparing whole
/// buffers also checks fields that were required to stay unchanged.
template <class Cases, class Changes, class Call, std::size_t N, class Invoke>
void check(
    const Cases& cases,
    const Changes& changes,
    const Call (&calls)[N],
    std::span<const Payload> payloads,
    Invoke invoke
) {
    for (const auto& c : cases) {
        auto fixture = std::make_unique<Fixture<Call>>(c, calls, payloads);
        auto expected = std::make_unique<State>();
        std::memcpy(expected.get(), &fixture->state, sizeof(State));
        for (uint32_t i = 0; i < c.change_count; ++i)
            expected->change(changes[c.first_change + i]);
        // The six sequences begin at distinct offsets within the first
        // page of their buffer. Match handles use those offsets. Preserve
        // every other byte, including unchanged model positions.
        for (auto& slot : expected->animations) {
            auto* bytes = reinterpret_cast<unsigned char*>(&slot);
            for (size_t offset : {12u, 24u, 77u, 89u}) {
                uint32_t sequence{};
                std::memcpy(&sequence, bytes + offset, sizeof sequence);
                if (sequence <= 255)
                    continue;
                sequence &= 255;
                OA_CHECK(sequence && (sequence - 1) % 48 == 0);
                std::memcpy(bytes + offset, &sequence, sizeof sequence);
            }
        }
        invoke(fixture->events, fixture->state, c);
        OA_CHECK(std::memcmp(expected.get(), &fixture->state, sizeof(State)) == 0);
        OA_CHECK(fixture->at == fixture->end);
        OA_CHECK(fixture->seed == (c.seed_written ? c.seed_after : c.seed));
    }
}
} // namespace

int main() {
    check(
        burn_cases,
        burn_changes,
        burn_calls,
        burn_payloads,
        [](auto& events, auto&, const auto& c) {
            net_send_map_tile_action(events, c.x, c.z, c.value);
        }
    );
    check(apply_cases, apply_changes, apply_calls, {}, [](auto& events, auto&, const auto& c) {
        net_apply_map_tile_action(events, c.x, c.z, c.value);
    });
    check(
        followup_cases,
        followup_changes,
        followup_calls,
        followup_payloads,
        [](auto& events, auto& state, const auto& c) {
            OA_CHECK(net_send_map_tile_followup(events, state.unit, state.point) == c.result);
        }
    );
    check(
        replace_cases, replace_changes, replace_calls, {}, [](auto& events, auto&, const auto& c) {
            sim_replace_feature(events, c.x, c.z, c.value);
        }
    );
    check(
        restore_cases,
        restore_changes,
        restore_calls,
        {},
        [](auto& events, auto& state, const auto& c) {
            sim_restore_burnt_feature(
                events,
                state.animations
                    [static_cast<std::size_t>(c.animation.offset) / sizeof(FeatureAnimation)]
            );
        }
    );
    check(
        spread_cases,
        spread_changes,
        spread_calls,
        spread_payloads,
        [](auto& events, auto& state, const auto& c) {
            sim_spread_feature_fire(
                events,
                state.definitions
                    [static_cast<std::size_t>(c.definition.offset) / sizeof(KingdomsFeature)],
                state.origin
            );
        }
    );
    check(
        damage_cases,
        damage_changes,
        damage_calls,
        damage_payloads,
        [](auto& events, auto& state, const auto& c) {
            auto* plot =
                c.target.buffer == damage_plots
                    ? &state.plots[static_cast<std::size_t>(c.target.offset) / sizeof(map::MapPlot)]
                    : nullptr;
            net_send_tile_damage(events, plot, c.x, c.z, c.amount, c.value);
        }
    );
    // The exhausted pool returns 2048. A caller with only the ordinary pool has no
    // record for that slot, so the feature goes at once.
    {
        auto state = std::make_unique<State>();
        state->game.map_tiles_x = 8;
        state->game.map_tiles_y = 8;
        state->game.feature_extra = UINT32_MAX;
        state->plots[9].feature = 1;
        FeatureObjects objects{
            state->game, state->plots, state->definitions, std::span{state->animations}.first(2048)
        };
        objects.hooks.stamp = [](void*, uint32_t, uint32_t) {};
        uint32_t seed{};
        FeatureEvents events{objects, seed};
        OA_CHECK(state->plots[9].feature == 1);
        net_apply_map_tile_action(events, 1, 1, 1);
        OA_CHECK(state->plots[9].feature != 1);
    }
    return oa::test::check_exit_status();
}

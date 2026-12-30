// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hail bursts, beam targets, ground launch and the three wandering pictures.
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::combat;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/combat/tests/cases/pulses_test.txt"
};

enum AreaBuffer : int8_t { area_hail, area_shot, area_game, area_weapon, area_child, area_stream };

struct AreaCase {
    const char* name{};
    oa::test::Ref arg_hail{};
    oa::test::Ref arg_shot{};
    int32_t hail_rate{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_child{};
    uint32_t shot_x{};
    uint32_t shot_y{};
    uint32_t shot_z{};
    uint32_t shot_first{};
    uint32_t shot_second{};
    uint32_t shot_end{};
    uint32_t game_tick{};
    uint16_t weapon_area{};
    uint32_t weapon_art{};
    uint32_t weapon_explosion{};
    uint32_t weapon_flags{};
    uint32_t weapon_delay{};
    uint32_t stream_seed{};
    oa::test::Ref match{};
    /// Index into area_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into area_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AreaCalled : uint8_t {
    area_calls_stream,
    area_calls_burst,
    area_calls_reap,
    area_calls_release,
    area_calls_impact
};

using AreaCall = oa::test::Call<AreaCalled, 6>;

inline const auto& area_cases = reference_file.cases<AreaCase, 10>("area");
inline const auto& area_changes = reference_file.changes<68>("area");
inline const auto& area_calls = reference_file.calls<AreaCalled, 6, 32>("area");

enum ArmBuffer : int8_t { arm_wander, arm_shot, arm_unit, arm_game, arm_weapon };

struct ArmCase {
    const char* name{};
    oa::test::Ref arg_wander{};
    oa::test::Ref arg_shot{};
    uint32_t wander_start{};
    uint32_t wander_loop{};
    uint32_t wander_end{};
    uint32_t wander_duration{};
    uint32_t wander_interval{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint32_t shot_x{};
    uint32_t shot_y{};
    uint32_t shot_z{};
    uint32_t shot_dx{};
    uint32_t shot_dy{};
    uint32_t shot_dz{};
    uint32_t shot_art{};
    uint32_t shot_ready{};
    uint32_t shot_due{};
    uint32_t shot_end{};
    uint32_t shot_seed{};
    /// Bit pattern.
    uint32_t shot_spread_x{};
    /// Bit pattern.
    uint32_t shot_spread_z{};
    uint32_t shot_base_x{};
    uint32_t shot_base_y{};
    uint32_t shot_base_z{};
    uint32_t unit_x{};
    uint32_t unit_y{};
    uint32_t unit_z{};
    uint32_t unit_flags{};
    uint32_t game_tick{};
    uint32_t weapon_steps{};
    oa::test::Ref match{};
    /// Index into arm_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into arm_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ArmCalled : uint8_t { arm_calls_start };

inline const auto& arm_cases = reference_file.cases<ArmCase, 3>("arm");
inline const auto& arm_changes = reference_file.changes<45>("arm");
inline const auto& arm_calls = reference_file.calls<ArmCalled, 3, 3>("arm");

enum AttachBuffer : int8_t {
    attach_hail,
    attach_shot,
    attach_unit,
    attach_slot,
    attach_game,
    attach_emitter,
    attach_nodes
};

struct AttachCase {
    const char* name{};
    oa::test::Ref arg_hail{};
    oa::test::Ref arg_shot{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_slot{};
    uint32_t hail_duration{};
    uint32_t shot_x{};
    uint32_t shot_y{};
    uint32_t shot_z{};
    uint32_t shot_first{};
    uint32_t shot_second{};
    uint32_t game_tick{};
    uint32_t emitter_count{};
    oa::test::Ref nodes_head{};
    oa::test::Ref match{};
    oa::test::Ref available{};
    /// Index into attach_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into attach_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AttachCalled : uint8_t {
    attach_calls_initialise,
    attach_calls_claim,
    attach_calls_page,
    attach_calls_register_page
};

inline const auto& attach_cases = reference_file.cases<AttachCase, 2>("attach");
inline const auto& attach_changes = reference_file.changes<33>("attach");
inline const auto& attach_calls = reference_file.calls<AttachCalled, 4, 4>("attach");

enum ChildDrawBuffer : int8_t { child_draw_hail, child_draw_shot, child_draw_child };

struct ChildDrawCase {
    const char* name{};
    oa::test::Ref arg_hail{};
    oa::test::Ref arg_shot{};
    oa::test::Ref shot_child{};
    /// Index into child_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChildDrawCalled : uint8_t { child_draw_calls_draw };

inline const auto& child_draw_cases = reference_file.cases<ChildDrawCase, 1>("child_draw");
inline const auto& child_draw_calls = reference_file.calls<ChildDrawCalled, 1, 1>("child_draw");

enum ConvertBuffer : int8_t {
    convert_bolt,
    convert_shot,
    convert_unit,
    convert_game,
    convert_weapon,
    convert_stream,
    convert_list
};

struct ConvertCase {
    const char* name{};
    oa::test::Ref arg_bolt{};
    oa::test::Ref arg_shot{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint32_t shot_due{};
    uint32_t shot_stamp{};
    uint32_t shot_index{};
    uint32_t unit_x{};
    uint32_t unit_y{};
    uint32_t unit_z{};
    uint32_t unit_flags{};
    uint32_t game_tick{};
    uint16_t weapon_area{};
    uint32_t stream_seed{};
    oa::test::Ref match{};
    /// Index into convert_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into convert_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ConvertCalled : uint8_t {
    convert_calls_release,
    convert_calls_impact,
    convert_calls_visit,
    convert_calls_stream,
    convert_calls_discard
};

inline const auto& convert_cases = reference_file.cases<ConvertCase, 8>("convert");
inline const auto& convert_changes = reference_file.changes<65>("convert");
inline const auto& convert_calls = reference_file.calls<ConvertCalled, 5, 20>("convert");

enum DispatchDrawBuffer : int8_t { dispatch_draw_hail, dispatch_draw_shot, dispatch_draw_child };

struct DispatchDrawCase {
    const char* name{};
    oa::test::Ref arg_hail{};
    oa::test::Ref arg_shot{};
    oa::test::Ref shot_child{};
    /// Index into dispatch_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DispatchDrawCalled : uint8_t { dispatch_draw_calls_draw };

inline const auto& dispatch_draw_cases = reference_file.cases<DispatchDrawCase, 1>("dispatch_draw");
inline const auto& dispatch_draw_calls =
    reference_file.calls<DispatchDrawCalled, 1, 1>("dispatch_draw");

enum DispatchPulseBuffer : int8_t {
    dispatch_pulse_hail,
    dispatch_pulse_shot,
    dispatch_pulse_game,
    dispatch_pulse_child,
    dispatch_pulse_weapon,
    dispatch_pulse_mission
};

struct DispatchPulseCase {
    const char* name{};
    oa::test::Ref arg_hail{};
    oa::test::Ref arg_shot{};
    int32_t hail_rate{};
    oa::test::Ref shot_child{};
    uint32_t shot_first{};
    uint32_t shot_second{};
    oa::test::Ref shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t game_tick{};
    oa::test::Ref game_mission{};
    uint32_t weapon_sound_class{};
    oa::test::Ref match{};
    /// Index into dispatch_pulse_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dispatch_pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DispatchPulseCalled : uint8_t {
    dispatch_pulse_calls_reap,
    dispatch_pulse_calls_plot,
    dispatch_pulse_calls_sound,
    dispatch_pulse_calls_wide
};

using DispatchPulseCall = oa::test::Call<DispatchPulseCalled, 3>;

inline const auto& dispatch_pulse_cases =
    reference_file.cases<DispatchPulseCase, 2>("dispatch_pulse");
inline const auto& dispatch_pulse_changes = reference_file.changes<4>("dispatch_pulse");
inline const auto& dispatch_pulse_calls =
    reference_file.calls<DispatchPulseCalled, 3, 5>("dispatch_pulse");

enum FreezeBuffer : int8_t {
    freeze_bolt,
    freeze_shot,
    freeze_unit,
    freeze_game,
    freeze_weapon,
    freeze_stream,
    freeze_list
};

struct FreezeCase {
    const char* name{};
    oa::test::Ref arg_bolt{};
    oa::test::Ref arg_shot{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint32_t shot_due{};
    uint32_t shot_stamp{};
    uint32_t shot_index{};
    uint32_t unit_x{};
    uint32_t unit_y{};
    uint32_t unit_z{};
    uint32_t unit_flags{};
    uint32_t game_tick{};
    uint16_t weapon_area{};
    uint32_t stream_seed{};
    oa::test::Ref match{};
    /// Index into freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FreezeCalled : uint8_t {
    freeze_calls_release,
    freeze_calls_impact,
    freeze_calls_visit,
    freeze_calls_stream,
    freeze_calls_discard
};

inline const auto& freeze_cases = reference_file.cases<FreezeCase, 8>("freeze");
inline const auto& freeze_changes = reference_file.changes<65>("freeze");
inline const auto& freeze_calls = reference_file.calls<FreezeCalled, 5, 20>("freeze");

enum GroundBuffer : int8_t {
    ground_wander,
    ground_shot,
    ground_unit,
    ground_slot,
    ground_weapon,
    ground_defn,
    ground_side,
    ground_machine,
    ground_game
};

struct GroundCase {
    const char* name{};
    oa::test::Ref arg_wander{};
    oa::test::Ref arg_shot{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_slot{};
    uint32_t wander_variation{};
    oa::test::Ref shot_weapon{};
    uint32_t shot_target_x{};
    uint32_t shot_target_z{};
    uint32_t shot_base_y{};
    uint32_t unit_x{};
    uint32_t unit_z{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_machine{};
    uint16_t slot_a{};
    uint16_t slot_b{};
    uint32_t weapon_step{};
    uint32_t weapon_count{};
    uint32_t weapon_flags{};
    uint32_t weapon_delay{};
    oa::test::Ref defn_side{};
    uint32_t side_nimbus{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    /// Index into ground_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ground_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GroundCalled : uint8_t { ground_calls_start };

inline const auto& ground_cases = reference_file.cases<GroundCase, 6>("ground");
inline const auto& ground_changes = reference_file.changes<160>("ground");
inline const auto& ground_calls = reference_file.calls<GroundCalled, 3, 1>("ground");

enum PhasedBuffer : int8_t { phased_wander, phased_shot, phased_unit, phased_game, phased_weapon };

struct PhasedCase {
    const char* name{};
    oa::test::Ref arg_wander{};
    oa::test::Ref arg_shot{};
    uint32_t wander_start{};
    uint32_t wander_loop{};
    uint32_t wander_end{};
    uint32_t wander_duration{};
    uint32_t wander_interval{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint32_t shot_x{};
    uint32_t shot_y{};
    uint32_t shot_z{};
    uint32_t shot_dx{};
    uint32_t shot_dy{};
    uint32_t shot_dz{};
    uint32_t shot_art{};
    uint32_t shot_ready{};
    uint32_t shot_due{};
    uint32_t shot_end{};
    uint32_t shot_seed{};
    /// Bit pattern.
    uint32_t shot_spread_x{};
    /// Bit pattern.
    uint32_t shot_spread_z{};
    uint32_t shot_base_x{};
    uint32_t shot_base_y{};
    uint32_t shot_base_z{};
    uint32_t unit_x{};
    uint32_t unit_y{};
    uint32_t unit_z{};
    uint32_t unit_flags{};
    uint32_t game_tick{};
    uint32_t weapon_steps{};
    oa::test::Ref match{};
    /// Index into phased_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into phased_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PhasedCalled : uint8_t {
    phased_calls_start,
    phased_calls_advance,
    phased_calls_impact,
    phased_calls_release
};

inline const auto& phased_cases = reference_file.cases<PhasedCase, 15>("phased");
inline const auto& phased_changes = reference_file.changes<137>("phased");
inline const auto& phased_calls = reference_file.calls<PhasedCalled, 5, 24>("phased");

enum PulseMarkBuffer : int8_t { pulse_mark_shot, pulse_mark_unit };

struct PulseMarkCase {
    const char* name{};
    oa::test::Ref shot_ptr{};
    int32_t second{};
    int32_t third{};
    oa::test::Ref shot_owner{};
    uint32_t shot_flags{};
    uint32_t unit_bits{};
    /// Index into pulse_mark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& pulse_mark_cases = reference_file.cases<PulseMarkCase, 2>("pulse_mark");
inline const auto& pulse_mark_changes = reference_file.changes<2>("pulse_mark");

enum ScoreMindBuffer : int8_t {
    score_mind_shot,
    score_mind_weapon,
    score_mind_owner,
    score_mind_unit,
    score_mind_definition,
    score_mind_game,
    score_mind_runtime
};

struct ScoreMindCase {
    const char* name{};
    oa::test::Ref input_shot{};
    oa::test::Ref input_unit{};
    /// Bit pattern.
    uint32_t scale{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint32_t unit_motion{};
    int32_t unit_xyz[3]{};
    oa::test::Ref unit_def{};
    uint8_t unit_seat{};
    uint32_t definition_capabilities{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    int32_t result{};
};

inline const auto& score_mind_cases = reference_file.cases<ScoreMindCase, 1>("score_mind");

enum ScoreFreezeBuffer : int8_t {
    score_freeze_shot,
    score_freeze_weapon,
    score_freeze_owner,
    score_freeze_unit,
    score_freeze_definition,
    score_freeze_game,
    score_freeze_runtime
};

struct ScoreFreezeCase {
    const char* name{};
    oa::test::Ref input_shot{};
    oa::test::Ref input_unit{};
    /// Bit pattern.
    uint32_t scale{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint32_t unit_motion{};
    int32_t unit_xyz[3]{};
    oa::test::Ref unit_def{};
    uint8_t unit_seat{};
    uint32_t definition_capabilities{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into score_freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into score_freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScoreFreezeCalled : uint8_t {
    score_freeze_calls_level,
    score_freeze_calls_state,
    score_freeze_calls_take,
    score_freeze_calls_hit,
    score_freeze_calls_emit
};

inline const auto& score_freeze_cases = reference_file.cases<ScoreFreezeCase, 1>("score_freeze");
inline const auto& score_freeze_changes = reference_file.changes<3>("score_freeze");
inline const auto& score_freeze_calls =
    reference_file.calls<ScoreFreezeCalled, 1, 2>("score_freeze");

enum StartRingsBuffer : int8_t {
    start_rings_remote,
    start_rings_shot,
    start_rings_art,
    start_rings_game,
    start_rings_weapon,
    start_rings_emitter,
    start_rings_sentinel
};

struct StartRingsCase {
    const char* name{};
    oa::test::Ref arg_remote{};
    oa::test::Ref arg_shot{};
    oa::test::Ref remote_radius_begin{};
    oa::test::Ref remote_radius_end{};
    int32_t remote_sprites{};
    int32_t remote_rings{};
    int32_t remote_duration{};
    int32_t remote_delay{};
    oa::test::Ref shot_emitter{};
    oa::test::Ref shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_remaining{};
    uint32_t shot_deadline{};
    uint32_t game_tick{};
    uint16_t weapon_area{};
    oa::test::Ref emitter_operations{};
    oa::test::Ref emitter_head{};
    uint32_t emitter_size{};
    uint32_t emitter_limit{};
    oa::test::Ref active{};
    /// Index into start_rings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_rings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StartRingsCalled : uint8_t {
    start_rings_calls_claim,
    start_rings_calls_head,
    start_rings_calls_emit
};

inline const auto& start_rings_cases = reference_file.cases<StartRingsCase, 10>("start_rings");
inline const auto& start_rings_changes = reference_file.changes<100>("start_rings");
inline const auto& start_rings_calls = reference_file.calls<StartRingsCalled, 6, 24>("start_rings");

enum StepRingsBuffer : int8_t {
    step_rings_remote,
    step_rings_shot,
    step_rings_art,
    step_rings_game,
    step_rings_weapon,
    step_rings_emitter
};

struct StepRingsCase {
    const char* name{};
    oa::test::Ref arg_remote{};
    oa::test::Ref arg_shot{};
    oa::test::Ref remote_radius_begin{};
    oa::test::Ref remote_radius_end{};
    int32_t remote_sprites{};
    int32_t remote_rings{};
    int32_t remote_duration{};
    int32_t remote_delay{};
    oa::test::Ref shot_emitter{};
    oa::test::Ref shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_remaining{};
    uint32_t shot_deadline{};
    uint32_t game_tick{};
    uint16_t weapon_area{};
    oa::test::Ref active{};
    /// Index into step_rings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_rings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StepRingsCalled : uint8_t { step_rings_calls_emit, step_rings_calls_step };

inline const auto& step_rings_cases = reference_file.cases<StepRingsCase, 9>("step_rings");
inline const auto& step_rings_changes = reference_file.changes<9>("step_rings");
inline const auto& step_rings_calls = reference_file.calls<StepRingsCalled, 6, 10>("step_rings");

enum DrawRingsBuffer : int8_t {
    draw_rings_remote,
    draw_rings_shot,
    draw_rings_art,
    draw_rings_emitter,
    draw_rings_holder,
    draw_rings_surface,
    draw_rings_ops
};

struct DrawRingsCase {
    const char* name{};
    oa::test::Ref arg_remote{};
    oa::test::Ref arg_shot{};
    oa::test::Ref remote_radius_begin{};
    oa::test::Ref remote_radius_end{};
    oa::test::Ref shot_emitter{};
    oa::test::Ref surface_operations{};
    /// Index into draw_rings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawRingsCalled : uint8_t {
    draw_rings_calls_current,
    draw_rings_calls_lock,
    draw_rings_calls_state,
    draw_rings_calls_draw,
    draw_rings_calls_unlock
};

inline const auto& draw_rings_cases = reference_file.cases<DrawRingsCase, 4>("draw_rings");
inline const auto& draw_rings_calls = reference_file.calls<DrawRingsCalled, 2, 12>("draw_rings");

enum WaveDrawBuffer : int8_t { wave_draw_game, wave_draw_behavior, wave_draw_shot };

struct WaveDrawCase {
    const char* name{};
    oa::test::Ref arg_behavior{};
    oa::test::Ref arg_shot{};
    uint32_t game_tick{};
    uint32_t shot_ready{};
    oa::test::Ref clock{};
    /// Index into wave_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WaveDrawCalled : uint8_t { wave_draw_calls_draw };

inline const auto& wave_draw_cases = reference_file.cases<WaveDrawCase, 3>("wave_draw");
inline const auto& wave_draw_calls = reference_file.calls<WaveDrawCalled, 2, 2>("wave_draw");

enum WaveLaunchBuffer : int8_t {
    wave_launch_game,
    wave_launch_behavior,
    wave_launch_shot,
    wave_launch_unit,
    wave_launch_slot,
    wave_launch_spell,
    wave_launch_kind,
    wave_launch_side,
    wave_launch_machine
};

struct WaveLaunchCase {
    const char* name{};
    oa::test::Ref arg_behavior{};
    oa::test::Ref arg_shot{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_slot{};
    uint32_t game_tick{};
    oa::test::Ref shot_weapon{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_machine{};
    uint32_t spell_flags{};
    int32_t spell_delay{};
    oa::test::Ref kind_side{};
    uint32_t side_nimbus{};
    oa::test::Ref clock{};
    /// Index into wave_launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wave_launch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WaveLaunchCalled : uint8_t { wave_launch_calls_start };

inline const auto& wave_launch_cases = reference_file.cases<WaveLaunchCase, 4>("wave_launch");
inline const auto& wave_launch_changes = reference_file.changes<61>("wave_launch");
inline const auto& wave_launch_calls = reference_file.calls<WaveLaunchCalled, 3, 2>("wave_launch");

enum WavePulseBuffer : int8_t { wave_pulse_game, wave_pulse_behavior, wave_pulse_shot };

struct WavePulseCase {
    const char* name{};
    oa::test::Ref arg_behavior{};
    oa::test::Ref arg_shot{};
    uint32_t game_tick{};
    uint32_t shot_strike{};
    oa::test::Ref clock{};
    /// Index into wave_pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WavePulseCalled : uint8_t { wave_pulse_calls_impact };

inline const auto& wave_pulse_cases = reference_file.cases<WavePulseCase, 3>("wave_pulse");
inline const auto& wave_pulse_calls = reference_file.calls<WavePulseCalled, 5, 1>("wave_pulse");

enum WaveStepBuffer : int8_t { wave_step_game, wave_step_behavior, wave_step_unit, wave_step_shot };

struct WaveStepCase {
    const char* name{};
    oa::test::Ref arg_behavior{};
    oa::test::Ref arg_shot{};
    uint32_t game_tick{};
    int32_t behavior_buildup{};
    int32_t behavior_decay{};
    uint32_t unit_flags{};
    uint32_t shot_ready{};
    oa::test::Ref shot_owner{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_a{};
    int32_t shot_b{};
    int32_t shot_c{};
    uint32_t shot_sequence{};
    uint32_t shot_first{};
    uint32_t shot_strike{};
    uint32_t shot_end{};
    oa::test::Ref clock{};
    /// Index into wave_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wave_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WaveStepCalled : uint8_t {
    wave_step_calls_release,
    wave_step_calls_begin,
    wave_step_calls_rings,
    wave_step_calls_impact
};

inline const auto& wave_step_cases = reference_file.cases<WaveStepCase, 9>("wave_step");
inline const auto& wave_step_changes = reference_file.changes<13>("wave_step");
inline const auto& wave_step_calls = reference_file.calls<WaveStepCalled, 5, 9>("wave_step");

enum QuakeDrawBuffer : int8_t { quake_draw_game, quake_draw_behavior, quake_draw_shot };

struct QuakeDrawCase {
    const char* name{};
    oa::test::Ref arg_behavior{};
    oa::test::Ref arg_shot{};
    uint32_t game_tick{};
    int32_t game_left{};
    int32_t game_top{};
    uint32_t shot_ready{};
    uint32_t shot_sequence{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    oa::test::Ref clock{};
    /// Index into quake_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum QuakeDrawCalled : uint8_t {
    quake_draw_calls_draw,
    quake_draw_calls_clip,
    quake_draw_calls_frame,
    quake_draw_calls_sprite
};

inline const auto& quake_draw_cases = reference_file.cases<QuakeDrawCase, 4>("quake_draw");
inline const auto& quake_draw_calls = reference_file.calls<QuakeDrawCalled, 6, 7>("quake_draw");

enum QuakePulseBuffer : int8_t {
    quake_pulse_game,
    quake_pulse_behavior,
    quake_pulse_shot,
    quake_pulse_spell
};

struct QuakePulseCase {
    const char* name{};
    oa::test::Ref arg_behavior{};
    oa::test::Ref arg_shot{};
    uint32_t game_tick{};
    oa::test::Ref shot_weapon{};
    uint32_t shot_first{};
    int32_t spell_period{};
    oa::test::Ref clock{};
    /// Index into quake_pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum QuakePulseCalled : uint8_t { quake_pulse_calls_impact };

inline const auto& quake_pulse_cases = reference_file.cases<QuakePulseCase, 7>("quake_pulse");
inline const auto& quake_pulse_calls = reference_file.calls<QuakePulseCalled, 5, 4>("quake_pulse");

enum QuakeStepBuffer : int8_t {
    quake_step_game,
    quake_step_behavior,
    quake_step_unit,
    quake_step_shot,
    quake_step_spell
};

struct QuakeStepCase {
    const char* name{};
    oa::test::Ref arg_behavior{};
    oa::test::Ref arg_shot{};
    uint32_t game_tick{};
    int32_t behavior_buildup{};
    int32_t behavior_decay{};
    uint32_t behavior_art{};
    uint32_t unit_flags{};
    uint32_t shot_ready{};
    oa::test::Ref shot_owner{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_a{};
    int32_t shot_b{};
    int32_t shot_c{};
    uint32_t shot_sequence{};
    uint32_t shot_first{};
    uint32_t shot_strike{};
    uint32_t shot_end{};
    oa::test::Ref shot_weapon{};
    int32_t shot_dx{};
    int32_t shot_dy{};
    int32_t shot_dz{};
    uint32_t shot_frame{};
    uint32_t spell_step{};
    int32_t spell_divisor{};
    int32_t spell_period{};
    oa::test::Ref clock{};
    /// Index into quake_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into quake_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum QuakeStepCalled : uint8_t {
    quake_step_calls_release,
    quake_step_calls_begin,
    quake_step_calls_rings,
    quake_step_calls_impact,
    quake_step_calls_start,
    quake_step_calls_advance
};

inline const auto& quake_step_cases = reference_file.cases<QuakeStepCase, 13>("quake_step");
inline const auto& quake_step_changes = reference_file.changes<102>("quake_step");
inline const auto& quake_step_calls = reference_file.calls<QuakeStepCalled, 5, 19>("quake_step");

/// Builds the complete expected record from the bytes that changed.
template <class Record>
Record after(Record initial, const auto& row, const auto& changes, int buffer, size_t start = 0) {
    auto bytes = std::as_writable_bytes(std::span{&initial, 1});
    for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
        if (change.buffer != buffer)
            continue;
        const auto index = change.offset - start;
        OA_CHECK(index < bytes.size());
        if (index < bytes.size())
            bytes[index] = std::byte{change.value};
    }
    return initial;
}

void compare(const char* name, const auto& expected, const auto& actual) {
    const auto a = std::as_bytes(std::span{&expected, 1});
    const auto b = std::as_bytes(std::span{&actual, 1});
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            std::fprintf(
                stderr, "%s byte %zu expected %u got %u\n", name, i, unsigned(a[i]), unsigned(b[i])
            );
            OA_CHECK(a[i] == b[i]);
        }
    }
}

void put(auto& block, auto value) {
    static_assert(sizeof(block) == sizeof(value));
    std::memcpy(block, &value, sizeof(value));
}

enum class Event {
    bolt,
    launch,
    burst,
    reap,
    draw,
    release,
    sound,
    impact,
    visit,
    start,
    advance,
    nimbus,
    shake
};

struct Fixture {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsUnit owner{};
    KingdomsUnitDef defs[3]{};
    KingdomsWeapon weapons[2]{};
    KingdomsShot shot{};
    ShotEnv env{};
    uint32_t seed{};
    std::vector<Event> events{};
    map::CellPoint point{};
    int32_t radius{};
    int32_t count{};
    oa_ref32 art{};
    int32_t explosion{};
    int32_t delay{};
    PulseTimes at_release{};
    uint8_t remain{1};
    bool clear{};
    map::ImpactScore score{};
    const DispatchPulseCall* expected_sound{};
    int32_t level{};
    int level_calls{};
    KingdomsUnit victim{};
    KingdomsUnit targets[5]{};
    const KingdomsUnit* storage[5]{};

    static Fixture& get(void* context) { return *static_cast<Fixture*>(context); }

    Fixture() {
        env.game = game.get();
        env.units = {&owner, &owner};
        env.weapons = {weapons, 2};
        env.definitions = {defs, 2};
        env.random_state = &seed;
        shot.owner = 1;
        shot.weapon = 1;
        weapons[1].sound_hit_class = 0xffffffff;
        env.calls.context = this;
        env.calls.release_shot = [](void* context, KingdomsShot& hit) {
            auto& f = get(context);
            OA_CHECK(&hit == &f.shot);
            f.events.push_back(Event::release);
            std::memcpy(&f.at_release, hit.block_after_tick, sizeof(f.at_release));
            hit.object_b = 0;
            hit.flags |= 2;
        };
        env.effects.play_sound =
            [](void* context, uint16_t sound, int32_t channel, const map::CellPoint& point) {
                auto& f = get(static_cast<ShotEnv*>(context)->calls.context);
                OA_CHECK(
                    point.x == f.shot.live_x && point.y == f.shot.live_y && point.z == f.shot.live_z
                );
                if (f.expected_sound) {
                    f.events.push_back(Event::sound);
                    const auto& args = f.expected_sound->arguments;
                    OA_CHECK(sound == args[0].offset && channel == args[1].offset);
                    OA_CHECK(
                        args[2].buffer == dispatch_pulse_shot &&
                        args[2].offset == offsetof(KingdomsShot, live_x)
                    );
                }
            };
        env.calls.veteran_level = [](void* context, const KingdomsUnit& unit) {
            auto& f = get(context);
            OA_CHECK(&unit == &f.victim);
            ++f.level_calls;
            return f.level;
        };
        env.effects.scatter_wide =
            [](const map::ImpactHooks& hooks, KingdomsShot& hit, map::ImpactScore score) {
                auto& f = get(static_cast<ShotEnv*>(hooks.context)->calls.context);
                OA_CHECK(&hit == &f.shot);
                f.events.push_back(Event::impact);
                f.score = score;
                OA_CHECK(hooks.scatter != nullptr && hooks.mark != nullptr);
                if (!hooks.mark)
                    return;
                const auto flags = hit.flags;
                const auto mark =
                    std::ranges::find(pulse_mark_cases, flags, &PulseMarkCase::shot_flags);
                OA_CHECK(mark != std::end(pulse_mark_cases));
                if (mark == std::end(pulse_mark_cases))
                    return;
                OA_CHECK(f.owner.dirty_bits == mark->unit_bits);
                const auto expected = after(f.owner, *mark, pulse_mark_changes, pulse_mark_unit);
                hooks.mark(hooks.context, 0, hit, mark->second, mark->third);
                compare(mark->name, expected, f.owner);
            };
        env.calls.start_art = [](void* context, uint8_t* state, oa_ref32 art, int32_t frame) {
            auto& f = get(context);
            OA_CHECK(state == f.shot.weapon_art_state);
            OA_CHECK(frame == 0);
            f.art = art;
            f.events.push_back(Event::start);
            put(f.shot.weapon_art_state, KingdomsFeatureCursor{0, 2, 0, {}, art});
        };
        env.calls.step_art = [](void* context, uint8_t* state) {
            auto& f = get(context);
            OA_CHECK(state == f.shot.weapon_art_state);
            f.events.push_back(Event::advance);
            if (f.clear)
                put(f.shot.weapon_art_state, KingdomsFeatureCursor{1, 0, 0, {}, 0});
        };
    }

    HailHooks hail_hooks() {
        HailHooks hooks{};
        hooks.context = this;
        hooks.launch = [](void* context,
                          const KingdomsHailBehavior&,
                          KingdomsShot& shot,
                          const KingdomsUnit& unit,
                          const KingdomsWeaponSlot&) {
            auto& f = get(context);
            OA_CHECK(&shot == &f.shot && &unit == &f.owner);
            f.events.push_back(Event::launch);
            shot.live_x = unit.pos_x;
            shot.live_y = unit.pos_y;
            shot.live_z = unit.pos_z;
            shot.ready_tick = f.game->sim_tick + 1;
            shot.smoke_due = static_cast<int32_t>(f.game->sim_tick);
        };
        hooks.burst = [](void* context,
                         oa_ref32 child,
                         int32_t count,
                         const map::CellPoint& point,
                         oa_ref32 art,
                         int32_t explosion,
                         int32_t delay) {
            auto& f = get(context);
            OA_CHECK(child == f.shot.object_b);
            f.events.push_back(Event::burst);
            f.point = point;
            f.count = count;
            f.art = art;
            f.explosion = explosion;
            f.delay = delay;
        };
        hooks.reap = [](void* context, oa_ref32 child) {
            auto& f = get(context);
            OA_CHECK(child == f.shot.object_b);
            f.events.push_back(Event::reap);
            return f.remain;
        };
        hooks.draw = [](void* context, oa_ref32 child) {
            auto& f = get(context);
            OA_CHECK(child == f.shot.object_b);
            f.events.push_back(Event::draw);
        };
        return hooks;
    }

    BeamHooks beam_hooks() {
        BeamHooks hooks{};
        hooks.context = this;
        hooks.storage = storage;
        hooks.visit = [](void* context,
                         const map::CellPoint& point,
                         int32_t radius,
                         void (*accept)(void*, const KingdomsUnit&),
                         void* data) {
            auto& f = get(context);
            f.events.push_back(Event::visit);
            OA_CHECK(
                point.x == f.owner.pos_x && point.y == f.owner.pos_y && point.z == f.owner.pos_z
            );
            f.radius = radius;
            accept(data, f.owner);
            for (int i = 0; i < f.count; ++i) {
                auto& target = f.targets[i];
                target.type_index = 3;
                target.seat_byte = 1;
                accept(data, target);
            }
        };
        return hooks;
    }
};

/// One match-owned emitter. Keep its slot distinct from the weapon and art references.
struct RingProbe {
    static constexpr oa_ref32 slot = 13;
    std::vector<Event> events{};
    uint32_t limit{};
    map::CellPoint point{};
    int32_t count{};
    int32_t duration{};
    int32_t speed{};

    RingHooks hooks() {
        RingHooks result{};
        result.context = this;
        result.create = [](void* context, uint32_t capacity) {
            auto& probe = *static_cast<RingProbe*>(context);
            probe.events.push_back(Event::launch);
            probe.limit = capacity;
            return slot;
        };
        result.emit = [](void* context,
                         oa_ref32 emitter,
                         int32_t sprites,
                         const map::CellPoint& centre,
                         int32_t life,
                         int32_t velocity) {
            auto& probe = *static_cast<RingProbe*>(context);
            OA_CHECK(emitter == slot);
            probe.events.push_back(Event::burst);
            probe.point = centre;
            probe.count = sprites;
            probe.duration = life;
            probe.speed = velocity;
        };
        result.step = [](void* context, oa_ref32 emitter) {
            OA_CHECK(emitter == slot);
            static_cast<RingProbe*>(context)->events.push_back(Event::reap);
        };
        result.draw = [](void* context, oa_ref32 emitter) {
            OA_CHECK(emitter == slot);
            static_cast<RingProbe*>(context)->events.push_back(Event::draw);
        };
        return result;
    }
};

/// Map a case's art range into the match's nonzero byte references.
KingdomsRemoteBehavior ring_art(const auto& c) {
    KingdomsRemoteBehavior remote{};
    if (c.remote_radius_begin.buffer >= 0) {
        remote.radius_begin = 1 + static_cast<oa_ref32>(c.remote_radius_begin.offset);
        remote.radius_end = 1 + static_cast<oa_ref32>(c.remote_radius_end.offset);
    }
    return remote;
}

KingdomsRemoteBehavior prepare_ring(Fixture& f, const auto& c) {
    auto remote = ring_art(c);
    remote.sprite_count = c.remote_sprites;
    remote.ring_count = c.remote_rings;
    remote.ring_duration = c.remote_duration;
    remote.ring_delay = c.remote_delay;
    f.game->sim_tick = c.game_tick;
    f.weapons[1].area_of_effect = c.weapon_area;
    f.shot.pos_a = c.shot_x;
    f.shot.pos_b = c.shot_y;
    f.shot.pos_c = c.shot_z;
    f.shot.object_c = c.shot_emitter.buffer >= 0 ? RingProbe::slot : 0;
    put(f.shot.block_after_wander_seed, RingSchedule{{}, c.shot_remaining, c.shot_deadline});
    return remote;
}

void check_burst(const RingProbe& probe, const auto& c, const auto& call) {
    OA_CHECK(probe.point.x == c.shot_x && probe.point.y == c.shot_y && probe.point.z == c.shot_z);
    OA_CHECK(static_cast<uint32_t>(probe.count) == call.arguments[1].offset);
    OA_CHECK(static_cast<uint32_t>(probe.duration) == call.arguments[3].offset);
    OA_CHECK(static_cast<uint32_t>(probe.speed) == call.arguments[4].offset);
}

void test_remote_rings() {
    for (const auto& c : start_rings_cases) {
        Fixture f;
        RingProbe probe;
        const auto remote = prepare_ring(f, c);
        auto expected = after(f.shot, c, start_rings_changes, start_rings_shot);
        sim_start_remote_rings(remote, f.shot, f.env, probe.hooks());
        if (c.call_count) {
            // The match claims the emitter and its list together.
            HailEmitter emitter{};
            emitter.count = c.emitter_size;
            emitter.limit = c.emitter_limit;
            const auto claimed = after(emitter, c, start_rings_changes, start_rings_emitter);
            OA_CHECK(expected.object_c != 0 && claimed.head != 0 && claimed.count == 0);
            OA_CHECK(probe.limit == claimed.limit);
            expected.object_c = RingProbe::slot;
            OA_CHECK((probe.events == std::vector{Event::launch, Event::burst}));
            check_burst(probe, c, start_rings_calls[c.first_call + c.call_count - 1]);
        } else {
            OA_CHECK(probe.events.empty());
        }
        compare(c.name, expected, f.shot);
    }
    for (const auto& c : step_rings_cases) {
        Fixture f;
        RingProbe probe;
        const auto remote = prepare_ring(f, c);
        const auto expected = after(f.shot, c, step_rings_changes, step_rings_shot);
        sim_step_remote_rings(remote, f.shot, f.env, probe.hooks());
        std::vector<Event> order;
        for (const auto& call : std::span{step_rings_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == step_rings_calls_emit) {
                order.push_back(Event::burst);
                check_burst(probe, c, call);
            } else {
                order.push_back(Event::reap);
            }
        }
        OA_CHECK(probe.events == order);
        compare(c.name, expected, f.shot);
    }
    for (const auto& c : draw_rings_cases) {
        RingProbe probe;
        KingdomsShot shot{};
        shot.object_c = RingProbe::slot;
        render_draw_remote_rings(ring_art(c), shot, probe.hooks());
        std::vector<Event> order;
        for (const auto& call : std::span{draw_rings_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == draw_rings_calls_draw)
                order.push_back(Event::draw);
        }
        OA_CHECK(probe.events == order);
    }
}

void test_attach() {
    for (const auto& c : attach_cases) {
        Fixture f;
        auto& s = f.shot;
        f.game->sim_tick = c.game_tick;
        s.pos_a = static_cast<int32_t>(c.shot_x);
        s.pos_b = static_cast<int32_t>(c.shot_y);
        s.pos_c = static_cast<int32_t>(c.shot_z);
        put(s.block_after_tick, PulseTimes{c.shot_first, c.shot_second});
        KingdomsHailBehavior hail{};
        hail.duration = static_cast<int32_t>(c.hail_duration);
        const auto& init = attach_calls[c.first_call];
        const auto& claim = attach_calls[c.first_call + 1];
        OA_CHECK(c.call_count == 2 && init.called == attach_calls_initialise);
        OA_CHECK(
            claim.called == attach_calls_claim && claim.arguments[0].offset == sizeof(HailEmitter)
        );
        const bool available = claim.result.buffer == attach_emitter;
        auto expected = after(s, c, attach_changes, attach_shot);
        HailEmitter emitter{};
        emitter.count = c.emitter_count;
        HailNode head{};
        auto expected_emitter = after(emitter, c, attach_changes, attach_emitter);
        head.next = expected_emitter.head + static_cast<uint32_t>(c.nodes_head.offset);
        const auto expected_head = after(head, c, attach_changes, attach_nodes);
        HailSlot slot{available ? &emitter : nullptr, &head, 9, 13, 17};
        sim_attach_hail_emitter(hail, s, f.owner, {}, slot, *f.game, f.hail_hooks());
        OA_CHECK(f.events == std::vector{Event::launch});
        if (available) {
            OA_CHECK(expected.object_b != 0 && expected_emitter.head != 0);
            OA_CHECK(
                expected_head.next == expected_emitter.head &&
                expected_head.previous == expected_emitter.head
            );
            expected.object_b = 9;
            expected_emitter.operations = 17;
            expected_emitter.head = 13;
            OA_CHECK(head.next == 13 && head.previous == 13);
        }
        compare(c.name, expected_emitter, emitter);
        compare(c.name, expected, s);
    }
}

void test_dispatch() {
    for (const auto& c : dispatch_pulse_cases) {
        Fixture f;
        KingdomsHailBehavior hail{};
        hail.particles_per_second = c.hail_rate;
        f.game->sim_tick = c.game_tick;
        f.weapons[1].sound_hit_class = c.weapon_sound_class;
        auto& shot = f.shot;
        shot.object_b = static_cast<oa_ref32>(c.shot_child.buffer);
        shot.live_x = c.shot_x;
        shot.live_y = c.shot_y;
        shot.live_z = c.shot_z;
        put(shot.block_after_tick, PulseTimes{c.shot_first, c.shot_second});
        const auto expected = after(shot, c, dispatch_pulse_changes, dispatch_pulse_shot);
        bool scored = false;
        std::vector<Event> order;
        for (const auto& call :
             std::span{dispatch_pulse_calls}.subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case dispatch_pulse_calls_reap:
                OA_CHECK(call.arguments[0].buffer == c.shot_child.buffer);
                f.remain = static_cast<uint8_t>(call.result.offset);
                order.push_back(Event::reap);
                break;
            case dispatch_pulse_calls_plot:
                OA_CHECK(call.result.offset == 0 && f.env.plots.empty());
                break;
            case dispatch_pulse_calls_sound:
                f.expected_sound = &call;
                order.push_back(Event::sound);
                break;
            case dispatch_pulse_calls_wide:
                OA_CHECK(call.arguments[0].buffer == dispatch_pulse_shot);
                scored = call.arguments[1].offset != 0;
                order.push_back(Event::impact);
                break;
            }
        }
        sim_forward_hail_slot_34(hail, shot, f.env, f.hail_hooks());
        compare(c.name, expected, shot);
        OA_CHECK(f.events == order);
        OA_CHECK((f.score != nullptr) == scored);
    }
    for (const auto& c : dispatch_draw_cases) {
        Fixture f;
        const auto& call = dispatch_draw_calls[c.first_call];
        OA_CHECK(c.call_count == 1 && call.called == dispatch_draw_calls_draw);
        f.shot.object_b = static_cast<oa_ref32>(c.shot_child.buffer);
        OA_CHECK(call.arguments[0].buffer == c.shot_child.buffer);
        sim_forward_hail_slot_38(f.shot, f.hail_hooks());
        OA_CHECK(f.events == std::vector{Event::draw});
    }
    for (const auto& c : child_draw_cases) {
        Fixture f;
        const auto& call = child_draw_calls[c.first_call];
        OA_CHECK(c.call_count == 1 && call.called == child_draw_calls_draw);
        f.shot.object_b = static_cast<oa_ref32>(c.shot_child.buffer);
        OA_CHECK(call.arguments[0].buffer == c.shot_child.buffer);
        sim_step_hail_child(f.shot, f.hail_hooks());
        OA_CHECK(f.events == std::vector{Event::draw});
    }
}

void test_hail() {
    constexpr map::CellPoint points[] = {
        {2144911368, 52, 2143925152},
        {2146559848, 52, 2143594296},
        {2147414952, 52, 2141913776},
        {2145389040, 52, 2147380744},
        {2145389040, 52, 2147380744}
    };
    // At release the burst clock has already changed but the impact clock has not.
    constexpr PulseTimes released[] = {{1, 0}, {3, 7}, {3, 30}};
    size_t releases = 0;
    size_t index = 0;
    for (const auto& c : area_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.seed = c.stream_seed;
        KingdomsHailBehavior hail{};
        hail.particles_per_second = c.hail_rate;
        auto& s = f.shot;
        s.pos_a = static_cast<int32_t>(c.shot_x);
        s.pos_b = static_cast<int32_t>(c.shot_y);
        s.pos_c = static_cast<int32_t>(c.shot_z);
        s.object_b = static_cast<oa_ref32>(c.shot_child.buffer);
        s.next_tick = c.shot_end;
        put(s.block_after_tick, PulseTimes{c.shot_first, c.shot_second});
        auto& w = f.weapons[1];
        w.area_of_effect = c.weapon_area;
        w.weapon_art = c.weapon_art;
        w.explosion_class = static_cast<int32_t>(c.weapon_explosion);
        w.smoke_delay = static_cast<int32_t>(c.weapon_delay);
        w.flags = c.weapon_flags;
        auto expected = after(s, c, area_changes, area_shot);
        std::vector<Event> order;
        const AreaCall* burst = nullptr;
        for (const auto& call : std::span{area_calls}.subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case area_calls_stream:
                break;
            case area_calls_burst:
                order.push_back(Event::burst);
                burst = &call;
                break;
            case area_calls_reap:
                order.push_back(Event::reap);
                f.remain = static_cast<uint8_t>(call.result.offset);
                break;
            case area_calls_release:
                order.push_back(Event::release);
                expected.object_b = 0;
                break;
            case area_calls_impact:
                order.push_back(Event::impact);
                break;
            }
        }
        sim_pulse_area_shot(hail, s, f.env, f.hail_hooks());
        compare(c.name, expected, s);
        OA_CHECK(f.events == order && !f.score);
        OA_CHECK(f.seed == after(c.stream_seed, c, area_changes, area_stream, 20));
        if (!f.remain)
            compare(c.name, released[releases++], f.at_release);
        if (burst) {
            const auto& a = burst->arguments;
            OA_CHECK(f.count == a[1].offset && f.art == a[3].offset);
            OA_CHECK(f.explosion == a[4].offset && static_cast<uint32_t>(f.delay) == a[5].offset);
            compare(c.name, points[index++], f.point);
        }
    }
    OA_CHECK(index == std::size(points));
    OA_CHECK(releases == std::size(released));
}

void check_score(Fixture& f, const auto& c) {
    auto& victim = f.victim;
    victim = {};
    victim.motion = c.unit_motion;
    victim.def = 1;
    victim.seat_byte = c.unit_seat;
    f.defs[1].capability_flags = c.definition_capabilities;
    OA_CHECK(f.shot.owner_byte == c.shot_seat);
    f.seed = c.runtime_seed;
    auto expected_seed = c.runtime_seed;
    if constexpr (requires { c.first_call; }) {
        const auto& level = score_freeze_calls[c.first_call];
        const auto& state = score_freeze_calls[c.first_call + 1];
        OA_CHECK(c.call_count == 2 && level.called == score_freeze_calls_level);
        OA_CHECK(level.arguments[0].buffer == c.input_unit.buffer);
        OA_CHECK(
            state.called == score_freeze_calls_state && state.result.buffer == score_freeze_runtime
        );
        f.level = static_cast<int32_t>(level.result.offset);
        expected_seed = after(c.runtime_seed, c, score_freeze_changes, score_freeze_runtime, 20);
    }
    f.level_calls = 0;
    const auto result = f.score(&f.env, f.shot, victim, std::bit_cast<float>(c.scale));
    OA_CHECK(result == c.result);
    OA_CHECK(f.seed == expected_seed);
    if constexpr (requires { c.first_call; })
        OA_CHECK(f.level_calls == 1);
    else
        OA_CHECK(f.level_calls == 0);
}

// clang-format off
enum BoltExpiryBuffer : int8_t { bolt_expiry_game, bolt_expiry_behavior, bolt_expiry_unit, bolt_expiry_shot, bolt_expiry_spell };

struct BoltExpiryCase {
    const char* name{};
    oa::test::Ref arg_behavior{};
    oa::test::Ref arg_shot{};
    uint32_t game_tick{};
    int32_t behavior_buildup{};
    int32_t behavior_decay{};
    uint32_t behavior_art{};
    uint32_t unit_flags{};
    uint32_t shot_ready{};
    oa::test::Ref shot_owner{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_a{};
    int32_t shot_b{};
    int32_t shot_c{};
    uint32_t shot_sequence{};
    uint32_t shot_first{};
    uint32_t shot_strike{};
    uint32_t shot_end{};
    oa::test::Ref shot_weapon{};
    int32_t shot_dx{};
    int32_t shot_dy{};
    int32_t shot_dz{};
    uint32_t shot_frame{};
    uint32_t spell_step{};
    int32_t spell_divisor{};
    int32_t spell_period{};
    oa::test::Ref clock{};
    /// Index into bolt_expiry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BoltExpiryCalled : uint8_t { bolt_expiry_calls_release, bolt_expiry_calls_begin, bolt_expiry_calls_rings, bolt_expiry_calls_impact, bolt_expiry_calls_start, bolt_expiry_calls_advance };

inline const auto& bolt_expiry_cases = reference_file.cases<BoltExpiryCase, 2>("bolt_expiry");
inline const auto& bolt_expiry_calls = reference_file.calls<BoltExpiryCalled, 1, 2>("bolt_expiry");

// clang-format on

/// A wrapped deadline expires the outer wave before either pulse can run.
void test_bolt_expiry() {
    for (const auto& c : bolt_expiry_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.owner.flags = c.unit_flags;
        f.shot.ready_tick = c.shot_ready;
        f.shot.next_tick = c.shot_end;
        put(f.shot.block_after_tick, PulseTimes{c.shot_first, c.shot_strike});
        const auto kind = c.name[0] == 'm' ? WaveImpact::convert : WaveImpact::freeze;
        auto area = f.beam_hooks();
        sim_step_wave({}, f.shot, f.env, {}, kind, &area);
        OA_CHECK(
            c.call_count == 1 && bolt_expiry_calls[c.first_call].called == bolt_expiry_calls_release
        );
        OA_CHECK(f.events == std::vector<Event>{Event::release});
    }
}

void test_beam(
    const auto& cases,
    const auto& calls,
    const auto& changes,
    WaveImpact schedule,
    const auto& scores
) {
    const auto replay = [&](const auto& c, bool through_wave) {
        Fixture f;
        f.owner.flags = c.unit_flags;
        f.owner.pos_x = static_cast<int32_t>(c.unit_x);
        f.owner.pos_y = static_cast<int32_t>(c.unit_y);
        f.owner.pos_z = static_cast<int32_t>(c.unit_z);
        f.game->sim_tick = c.game_tick;
        f.seed = c.stream_seed;
        f.weapons[1].area_of_effect = c.weapon_area;
        if (through_wave)
            f.shot.next_tick = c.game_tick + 1;
        put(f.shot.block_after_tick, PulseTimes{c.shot_due, c.shot_stamp});
        put(f.shot.block_after_objects, c.shot_index);
        const auto expected = after(f.shot, c, changes, c.arg_shot.buffer);
        std::vector<Event> order;
        bool struck = false;
        int64_t radius = 0;
        for (const auto& call : std::span{calls}.subspan(c.first_call, c.call_count)) {
            switch (static_cast<int>(call.called)) {
            case convert_calls_release:
                order.push_back(Event::release);
                break;
            case convert_calls_impact:
                order.push_back(Event::impact);
                struck = call.arguments[4].buffer == -3;
                break;
            case convert_calls_visit:
                order.push_back(Event::visit);
                radius = call.arguments[1].offset;
                break;
            case convert_calls_discard:
                if (call.arguments[0].buffer == convert_list)
                    f.count = 5;
                break;
            }
        }
        auto area = f.beam_hooks();
        if (through_wave)
            sim_step_wave({}, f.shot, f.env, {}, schedule, &area);
        else if (schedule == WaveImpact::convert)
            sim_pulse_convert_beam(f.shot, f.env, area);
        else
            sim_pulse_kind15_beam(f.shot, f.env, area);
        compare(c.name, expected, f.shot);
        OA_CHECK(f.events == order && f.radius == radius);
        OA_CHECK(f.seed == after(c.stream_seed, c, changes, convert_stream, 20));
        OA_CHECK((f.score != nullptr) == struck);
        if (f.score) {
            for (const auto& score : scores)
                check_score(f, score);
        }
    };
    for (const auto& c : cases) {
        replay(c, false);
        // A pulse can be reached through a live wave only with a later deadline.
        // At the last unsigned tick test_bolt_expiry checks the enclosing wave.
        if (c.game_tick < UINT32_MAX)
            replay(c, true);
    }
}

void test_missing_records() {
    Fixture f;
    KingdomsSide side{};
    LaunchSide entries[] = {{&side, 0}};
    LaunchSite site{};
    site.sides = entries;
    f.weapons[1].flags = 0x40000;
    const auto launch = [&] { sim_launch_ground_shot({}, f.shot, f.owner, {}, site, f.env, {}); };
    f.owner.def = 1;
    // Give both excluded slots a valid side so a bad definition cannot
    // be mistaken for a missing side. Only slot 1 belongs to the table.
    for (auto& def : f.defs)
        def.side = 1;
    for (auto ref : {0u, 2u}) {
        oa::test::expect_abort([&] {
            f.shot.weapon = ref;
            launch();
        });
        oa::test::expect_abort([&] {
            f.owner.def = ref;
            launch();
        });
        oa::test::expect_abort([&] {
            f.defs[1].side = ref;
            launch();
        });
    }
    oa::test::expect_abort([&] { sim_step_hail_child(f.shot, {}); });
    f.env.calls.start_art = nullptr;
    oa::test::expect_abort([&] { sim_arm_shot_effect({}, f.shot, f.env); });
}

void test_ground() {
    for (const auto& c : ground_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.owner.pos_x = static_cast<int32_t>(c.unit_x);
        f.owner.pos_z = static_cast<int32_t>(c.unit_z);
        f.owner.def = 1;
        f.owner.script_machine = 7;
        f.defs[1].side = 1;
        KingdomsSide side{};
        side.nimbus = c.side_nimbus;
        LaunchSide sides[] = {{&side, 0}};
        LaunchSite site{};
        site.sides = sides;
        auto& w = f.weapons[1];
        w.flags = c.weapon_flags;
        w.velocity_step = c.weapon_step;
        w.velocity_divisor = static_cast<int32_t>(c.weapon_count);
        w.nimbus_time = static_cast<int32_t>(c.weapon_delay);
        KingdomsWanderingBehavior wander{};
        wander.max_variation = static_cast<int32_t>(c.wander_variation);
        KingdomsWeaponSlot slot{};
        slot.aim_a = c.slot_a;
        slot.aim_b = c.slot_b;
        auto& s = f.shot;
        s.pos_a = static_cast<int32_t>(c.shot_target_x);
        s.pos_c = static_cast<int32_t>(c.shot_target_z);
        WanderPath path{};
        path.base_y = static_cast<int32_t>(c.shot_base_y);
        put(s.block_after_wander_seed, path);
        const auto expected = after(s, c, ground_changes, ground_shot);
        FlightHooks calls{};
        calls.context = &f;
        calls.start_nimbus = [](void* context, oa_ref32 machine, oa_ref32 art, int32_t frame) {
            auto& f = Fixture::get(context);
            OA_CHECK(machine == 7 && frame == 0);
            f.events.push_back(Event::nimbus);
            f.art = art;
        };
        sim_launch_ground_shot(wander, s, f.owner, slot, site, f.env, calls);
        compare(c.name, expected, s);
        OA_CHECK(f.events.size() == c.call_count);
        if (c.call_count)
            OA_CHECK(f.art == ground_calls[c.first_call].arguments[1].offset);
    }
}

void test_wander(const auto& cases, const auto& calls, const auto& changes, bool arm) {
    for (const auto& c : cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.owner.flags = c.unit_flags;
        f.weapons[1].velocity_divisor = static_cast<int32_t>(c.weapon_steps);
        f.clear = std::string_view(c.name) == "ready" || std::string_view(c.name) == "finished";
        KingdomsWanderingBehavior wander{};
        wander.wander_start_art = c.wander_start;
        wander.wander_loop_art = c.wander_loop;
        wander.wander_end_art = c.wander_end;
        wander.wander_duration = static_cast<int32_t>(c.wander_duration);
        wander.variation_time = static_cast<int32_t>(c.wander_interval);
        auto& s = f.shot;
        s.live_x = static_cast<int32_t>(c.shot_x);
        s.live_y = static_cast<int32_t>(c.shot_y);
        s.live_z = static_cast<int32_t>(c.shot_z);
        s.step_component_a = static_cast<int32_t>(c.shot_dx);
        s.step_y = static_cast<int32_t>(c.shot_dy);
        s.step_component_b = static_cast<int32_t>(c.shot_dz);
        s.tick = c.shot_due;
        s.next_tick = c.shot_end;
        s.ready_tick = c.shot_ready;
        s.wander_seed = c.shot_seed;
        put(s.weapon_art_state, KingdomsFeatureCursor{0, 0, 0, {}, c.shot_art});
        put(s.block_after_wander_seed,
            WanderPath{
                std::bit_cast<float>(c.shot_spread_x),
                std::bit_cast<float>(c.shot_spread_z),
                static_cast<int32_t>(c.shot_base_x),
                static_cast<int32_t>(c.shot_base_y),
                static_cast<int32_t>(c.shot_base_z),
                {}
            });
        const auto expected = after(s, c, changes, c.arg_shot.buffer);
        std::vector<Event> order;
        int64_t art = 0;
        for (const auto& call : std::span{calls}.subspan(c.first_call, c.call_count)) {
            switch (static_cast<int>(call.called)) {
            case phased_calls_start:
                order.push_back(Event::start);
                art = call.arguments[1].offset;
                break;
            case phased_calls_advance:
                order.push_back(Event::advance);
                break;
            case phased_calls_release:
                order.push_back(Event::release);
                break;
            case phased_calls_impact:
                order.push_back(Event::impact);
                break;
            }
        }
        if (arm)
            sim_arm_shot_effect(wander, s, f.env);
        else
            sim_step_phased_shot(wander, s, f.env);
        compare(c.name, expected, s);
        OA_CHECK(order == f.events && f.art == art && !f.score);
    }
}

void test_wave_launch() {
    for (const auto& c : wave_launch_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.owner.pos_x = c.unit_x;
        f.owner.pos_y = c.unit_y;
        f.owner.pos_z = c.unit_z;
        f.owner.def = 1;
        f.owner.script_machine = 7;
        f.defs[1].side = 1;
        f.weapons[1].flags = c.spell_flags;
        f.weapons[1].nimbus_time = c.spell_delay;
        KingdomsSide side{};
        side.nimbus = c.side_nimbus;
        LaunchSide sides[] = {{&side, 29}};
        LaunchSite site{};
        site.sides = sides;
        auto expected = after(f.shot, c, wave_launch_changes, wave_launch_shot);
        // The match uses a palette reference instead of the case's side pointer.
        OA_CHECK(expected.palette != 0);
        expected.palette = 29;
        FlightHooks hooks{};
        hooks.context = &f;
        hooks.start_nimbus = [](void* context, oa_ref32 machine, oa_ref32 art, int32_t frame) {
            auto& f = Fixture::get(context);
            OA_CHECK(machine == 7);
            f.events.push_back(Event::nimbus);
            f.art = art;
            f.delay = frame;
        };
        sim_launch_remote_shot(f.shot, f.owner, site, f.env, hooks);
        compare(c.name, expected, f.shot);
        OA_CHECK(f.events.size() == c.call_count);
        if (c.call_count) {
            const auto& args = wave_launch_calls[c.first_call].arguments;
            OA_CHECK(args[0].buffer == wave_launch_machine && args[0].offset == 420);
            OA_CHECK(f.art == args[1].offset && f.delay == args[2].offset);
        }
    }
}

/// Observe the explosion and damage separately through the actual map resolver.
void wave_impacts(Fixture& f) {
    f.weapons[1].explosion_class = 37;
    f.env.effects.spawn_effect =
        [](void* context, const map::CellPoint& point, int32_t kind, int32_t) {
            auto& f = Fixture::get(static_cast<ShotEnv*>(context)->calls.context);
            OA_CHECK(
                kind == 37 && point.x == f.shot.live_x && point.y == f.shot.live_y &&
                point.z == f.shot.live_z
            );
            f.events.push_back(Event::burst);
        };
    f.env.effects.scatter_wide =
        [](const map::ImpactHooks& hooks, KingdomsShot& shot, map::ImpactScore score) {
            auto& f = Fixture::get(static_cast<ShotEnv*>(hooks.context)->calls.context);
            OA_CHECK(&shot == &f.shot && !score);
            f.events.push_back(Event::impact);
        };
    f.env.calls.release_shot = [](void* context, KingdomsShot& shot) {
        auto& f = Fixture::get(context);
        OA_CHECK(&shot == &f.shot);
        f.events.push_back(Event::release);
    };
}

void expect_wave_hit(std::vector<Event>& events, const auto& args) {
    OA_CHECK(args[1].offset == 0 && args[2].offset == 0 && args[4].offset == 0);
    if (args[3].offset == 1)
        events.push_back(Event::burst);
    events.push_back(Event::impact);
}

// clang-format off
enum BoltDrawBuffer : int8_t { bolt_draw_game, bolt_draw_behavior, bolt_draw_shot };

struct BoltDrawCase {
    const char* name{};
    oa::test::Ref arg_behavior{};
    oa::test::Ref arg_shot{};
    uint32_t game_tick{};
    int32_t game_left{};
    int32_t game_top{};
    uint32_t shot_ready{};
    uint32_t shot_sequence{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    oa::test::Ref clock{};
    /// Index into bolt_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BoltDrawCalled : uint8_t { bolt_draw_calls_draw, bolt_draw_calls_clip, bolt_draw_calls_frame, bolt_draw_calls_sprite, bolt_draw_calls_mind, bolt_draw_calls_freeze };

inline const auto& bolt_draw_cases = reference_file.cases<BoltDrawCase, 8>("bolt_draw");
inline const auto& bolt_draw_calls = reference_file.calls<BoltDrawCalled, 6, 14>("bolt_draw");

// clang-format on

/// Check the order of the bolt and ring pictures, including the travelling phase.
void test_bolt_draw() {
    for (const auto& c : bolt_draw_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.shot.ready_tick = c.shot_ready;
        put(f.shot.weapon_art_state, KingdomsFeatureCursor{0, 0, 0, {}, c.shot_sequence});
        KingdomsRemoteBehavior remote{};
        remote.radius_begin = 1;
        remote.radius_end = 5;
        RingHooks hooks{};
        hooks.context = &f;
        hooks.picture = [](void* context, map::CellPoint, KingdomsFeatureCursor) {
            Fixture::get(context).events.push_back(Event::advance);
        };
        hooks.bolt = [](void* context) { Fixture::get(context).events.push_back(Event::bolt); };
        hooks.draw = [](void* context, oa_ref32) {
            Fixture::get(context).events.push_back(Event::draw);
        };
        const auto kind = c.name[0] == 'm' ? WaveImpact::convert : WaveImpact::freeze;
        render_draw_wave(remote, f.shot, f.env, hooks, kind);
        std::vector<Event> events;
        for (const auto& call : std::span{bolt_draw_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == bolt_draw_calls_mind || call.called == bolt_draw_calls_freeze)
                events.push_back(Event::bolt);
            if (call.called == bolt_draw_calls_draw)
                events.push_back(Event::draw);
            if (call.called == bolt_draw_calls_sprite)
                events.push_back(Event::advance);
        }
        OA_CHECK(f.events == events);
    }
}

/// Records the first ring and subsequent advances alongside the shot events.
RingHooks wave_hooks(Fixture& f) {
    RingHooks hooks{};
    hooks.context = &f;
    hooks.create = [](void*, uint32_t) -> oa_ref32 { return 19; };
    hooks.emit =
        [](void* context, oa_ref32 link, int32_t, const map::CellPoint&, int32_t, int32_t) {
            OA_CHECK(link == 19);
            Fixture::get(context).events.push_back(Event::launch);
        };
    hooks.step = [](void* context, oa_ref32 link) {
        OA_CHECK(link == 19);
        Fixture::get(context).events.push_back(Event::reap);
    };
    return hooks;
}

/// Observe the camera request before the impact effects.
void quake_impacts(Fixture& f) {
    wave_impacts(f);
    f.env.effects.shake_visible = [](void* context, const map::CellPoint& point) -> int32_t {
        const auto& hit = Fixture::get(static_cast<ShotEnv*>(context)->calls.context).shot;
        OA_CHECK(point.x == hit.live_x && point.y == hit.live_y && point.z == hit.live_z);
        return 1;
    };
    f.env.effects.shake = [](void* context, int32_t, int32_t duration) {
        auto& fixture = Fixture::get(static_cast<ShotEnv*>(context)->calls.context);
        fixture.delay = duration;
        fixture.events.push_back(Event::shake);
    };
}

/// Checks the repeated shock independently of the flight and ring lifetime.
void test_earthquake() {
    for (const auto& c : quake_pulse_cases) {
        Fixture f;
        quake_impacts(f);
        f.game->sim_tick = c.game_tick;
        f.weapons[1].shake_duration = c.spell_period;
        put(f.shot.block_after_tick, PulseTimes{c.shot_first, 0});
        const auto initial = f.shot;
        sim_pulse_earthquake(f.shot, f.env);
        compare(c.name, initial, f.shot);
        std::vector<Event> events;
        for (const auto& call : std::span{quake_pulse_calls}.subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.arguments[0].buffer == quake_pulse_shot);
            OA_CHECK(f.delay == c.spell_period);
            events.push_back(Event::shake);
            expect_wave_hit(events, call.arguments);
        }
        OA_CHECK(f.events == events);
    }
    for (const auto& c : quake_step_cases) {
        Fixture f;
        f.clear = std::string_view(c.name) == "last_frame";
        quake_impacts(f);
        f.game->sim_tick = c.game_tick;
        f.owner.flags = c.unit_flags;
        auto& weapon = f.weapons[1];
        weapon.velocity_step = c.spell_step;
        weapon.velocity_divisor = c.spell_divisor;
        weapon.shake_duration = c.spell_period;
        auto& s = f.shot;
        s.live_x = c.shot_x;
        s.live_y = c.shot_y;
        s.live_z = c.shot_z;
        s.pos_a = c.shot_a;
        s.pos_b = c.shot_b;
        s.pos_c = c.shot_c;
        s.step_component_a = c.shot_dx;
        s.step_y = c.shot_dy;
        s.step_component_b = c.shot_dz;
        s.ready_tick = c.shot_ready;
        s.next_tick = c.shot_end;
        put(s.block_after_tick, PulseTimes{c.shot_first, c.shot_strike});
        put(s.weapon_art_state,
            KingdomsFeatureCursor{static_cast<uint16_t>(c.shot_frame), 0, 0, {}, c.shot_sequence});
        KingdomsRemoteBehavior remote{};
        remote.shot_art = c.behavior_art;
        remote.buildup_time = c.behavior_buildup;
        remote.decay_time = c.behavior_decay;
        const auto initial = s;
        const auto expected = after(s, c, quake_step_changes, quake_step_shot);
        sim_step_wave(remote, s, f.env, {}, WaveImpact::earthquake);
        compare(c.name, expected, s);
        // Replay with the emitter attached to check the order of picture, ring and hit calls.
        s = initial;
        s.object_c = 19;
        f.events.clear();
        remote.radius_begin = 1;
        remote.radius_end = 5;
        sim_step_wave(remote, s, f.env, wave_hooks(f), WaveImpact::earthquake);
        std::vector<Event> events;
        for (const auto& call : std::span{quake_step_calls}.subspan(c.first_call, c.call_count)) {
            const auto& args = call.arguments;
            switch (call.called) {
            case quake_step_calls_start:
                OA_CHECK(
                    args[0].buffer == quake_step_shot && args[1].offset == f.art &&
                    args[2].offset == 0
                );
                events.push_back(Event::start);
                break;
            case quake_step_calls_advance:
                OA_CHECK(args[0].buffer == quake_step_shot);
                events.push_back(Event::advance);
                break;
            case quake_step_calls_release:
                events.push_back(Event::release);
                break;
            case quake_step_calls_begin:
                events.push_back(Event::launch);
                break;
            case quake_step_calls_rings:
                events.push_back(Event::reap);
                break;
            case quake_step_calls_impact:
                OA_CHECK(f.delay == c.spell_period);
                events.push_back(Event::shake);
                expect_wave_hit(events, args);
                break;
            }
        }
        OA_CHECK(f.events == events);
    }
    for (const auto& c : quake_draw_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.shot.ready_tick = c.shot_ready;
        f.shot.live_x = c.shot_x;
        f.shot.live_y = c.shot_y;
        f.shot.live_z = c.shot_z;
        put(f.shot.weapon_art_state, KingdomsFeatureCursor{0, 0, 0, {}, c.shot_sequence});
        KingdomsRemoteBehavior remote{};
        remote.radius_begin = 1;
        remote.radius_end = 5;
        auto hooks = wave_hooks(f);
        hooks.picture = [](void* context, map::CellPoint point, KingdomsFeatureCursor cursor) {
            auto& f = Fixture::get(context);
            f.point = point;
            f.art = cursor.sequence;
            f.events.push_back(Event::advance);
        };
        hooks.draw = [](void* context, oa_ref32) {
            Fixture::get(context).events.push_back(Event::draw);
        };
        render_draw_wave(remote, f.shot, f.env, hooks);
        std::vector<Event> events;
        for (const auto& call : std::span{quake_draw_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == quake_draw_calls_draw)
                events.push_back(Event::draw);
            if (call.called == quake_draw_calls_sprite) {
                events.push_back(Event::advance);
                OA_CHECK(f.art == c.shot_sequence);
                OA_CHECK(f.point.x == c.shot_x && f.point.y == c.shot_y && f.point.z == c.shot_z);
            }
        }
        OA_CHECK(f.events == events);
    }
}

void test_wave() {
    for (const auto& c : wave_pulse_cases) {
        Fixture f;
        wave_impacts(f);
        f.game->sim_tick = c.game_tick;
        put(f.shot.block_after_tick, PulseTimes{0, c.shot_strike});
        const auto initial = f.shot;
        sim_pulse_wave(f.shot, f.env);
        compare(c.name, initial, f.shot);
        std::vector<Event> events;
        for (const auto& call : std::span{wave_pulse_calls}.subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.arguments[0].buffer == wave_pulse_shot);
            expect_wave_hit(events, call.arguments);
        }
        OA_CHECK(f.events == events);
    }
    for (const auto& c : wave_step_cases) {
        Fixture f;
        wave_impacts(f);
        f.game->sim_tick = c.game_tick;
        f.owner.flags = c.unit_flags;
        auto& s = f.shot;
        s.live_x = c.shot_x;
        s.live_y = c.shot_y;
        s.live_z = c.shot_z;
        s.pos_a = c.shot_a;
        s.pos_b = c.shot_b;
        s.pos_c = c.shot_c;
        s.ready_tick = c.shot_ready;
        s.next_tick = c.shot_end;
        put(s.block_after_tick, PulseTimes{c.shot_first, c.shot_strike});
        put(s.weapon_art_state, KingdomsFeatureCursor{0, 0, 0, {}, c.shot_sequence});
        KingdomsRemoteBehavior remote{};
        remote.buildup_time = c.behavior_buildup;
        remote.decay_time = c.behavior_decay;
        const auto expected = after(s, c, wave_step_changes, wave_step_shot);
        sim_step_wave(remote, s, f.env, {});
        compare(c.name, expected, s);
        std::vector<Event> events;
        for (const auto& call : std::span{wave_step_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == wave_step_calls_release)
                events.push_back(Event::release);
            else if (call.called == wave_step_calls_impact)
                expect_wave_hit(events, call.arguments);
        }
        OA_CHECK(f.events == events);
        // With pictures attached, the ring must advance before the impact.
        remote.radius_begin = 1;
        remote.radius_end = 5;
        const auto hooks = wave_hooks(f);
        s.object_c = 19;
        f.events.clear();
        events.clear();
        sim_step_wave(remote, s, f.env, hooks);
        for (const auto& call : std::span{wave_step_calls}.subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case wave_step_calls_release:
                events.push_back(Event::release);
                break;
            case wave_step_calls_begin:
                events.push_back(Event::launch);
                break;
            case wave_step_calls_rings:
                events.push_back(Event::reap);
                break;
            case wave_step_calls_impact:
                expect_wave_hit(events, call.arguments);
                break;
            }
        }
        OA_CHECK(f.events == events);
    }
    for (const auto& c : wave_draw_cases) {
        Fixture f;
        RingProbe probe;
        f.game->sim_tick = c.game_tick;
        f.shot.ready_tick = c.shot_ready;
        f.shot.object_c = RingProbe::slot;
        KingdomsRemoteBehavior remote{};
        remote.radius_begin = 1;
        remote.radius_end = 5;
        render_draw_wave(remote, f.shot, f.env, probe.hooks());
        OA_CHECK(probe.events.size() == c.call_count);
        if (c.call_count) {
            const auto& call = wave_draw_calls[c.first_call];
            OA_CHECK(call.arguments[1].buffer == wave_draw_shot);
            OA_CHECK(probe.events == std::vector{Event::draw});
        }
    }
}

} // namespace

int main() {
    test_missing_records();
    test_wave_launch();
    test_wave();
    test_earthquake();
    test_bolt_draw();
    test_bolt_expiry();
    test_remote_rings();
    test_attach();
    test_dispatch();
    test_hail();
    test_beam(convert_cases, convert_calls, convert_changes, WaveImpact::convert, score_mind_cases);
    test_beam(freeze_cases, freeze_calls, freeze_changes, WaveImpact::freeze, score_freeze_cases);
    test_ground();
    test_wander(arm_cases, arm_calls, arm_changes, true);
    test_wander(phased_cases, phased_calls, phased_changes, false);
    return oa::test::check_exit_status();
}

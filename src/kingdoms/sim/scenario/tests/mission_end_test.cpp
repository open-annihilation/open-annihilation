// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission outcomes, defeat accounts, unit events and the two campaign seats.
#include "oa/kingdoms/sim/scenario/mission_end.hpp"

#include "oa/base/text.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstring>
#include <source_location>
#include <string>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::scenario::mission_end;
namespace io = oa::data::save_bank;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/scenario/tests/cases/mission_end_test.txt"
};

enum AllPassBuffer : int8_t { all_pass_state, all_pass_items, all_pass_table, all_pass_game };

struct AllPassCase {
    oa::test::Ref self{};
    int32_t state_wins{};
    int32_t state_losses{};
    oa::test::Ref state_victory[3]{};
    oa::test::Ref state_defeat[3]{};
    uint8_t game_seat{};
    uint32_t game_present{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into all_pass_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AllPassCalled : uint8_t { all_pass_calls_query };

inline const auto& all_pass_cases = reference_file.cases<AllPassCase, 9>("all_pass");
inline const auto& all_pass_calls = reference_file.calls<AllPassCalled, 1, 9>("all_pass");

enum AnyLossBuffer : int8_t { any_loss_state, any_loss_items, any_loss_table, any_loss_game };

struct AnyLossCase {
    oa::test::Ref self{};
    int32_t state_wins{};
    int32_t state_losses{};
    oa::test::Ref state_victory[3]{};
    oa::test::Ref state_defeat[3]{};
    uint8_t game_seat{};
    uint32_t game_present{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into any_loss_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AnyLossCalled : uint8_t { any_loss_calls_query };

inline const auto& any_loss_cases = reference_file.cases<AnyLossCase, 8>("any_loss");
inline const auto& any_loss_calls = reference_file.calls<AnyLossCalled, 1, 9>("any_loss");

enum ClearBuffer : int8_t { clear_state, clear_unit, clear_parent };

struct ClearCase {
    oa::test::Ref self{};
    oa::test::Ref subject{};
    int32_t state_met{};
    uint32_t unit_flags{};
    /// Bit pattern.
    uint32_t unit_remaining{};
    uint32_t unit_follow{};
    oa::test::Ref unit_carrier{};
    uint32_t parent_flags{};
    uint32_t result{};
    /// Index into clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_cases = reference_file.cases<ClearCase, 12>("clear");
inline const auto& clear_changes = reference_file.changes<5>("clear");

enum ClearedBuffer : int8_t { cleared_state, cleared_game, cleared_units };

struct ClearedCase {
    oa::test::Ref self{};
    int32_t state_met{};
    uint16_t state_id{};
    uint8_t state_found{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    oa::test::Ref game_next{};
    oa::test::Ref game_end{};
    uint32_t units_f0{};
    uint32_t units_f1{};
    uint32_t units_f2{};
    uint32_t units_f3{};
    uint32_t units_f4{};
    uint32_t units_f5{};
    uint16_t units_t0{};
    uint16_t units_t1{};
    uint16_t units_t2{};
    uint16_t units_t3{};
    uint16_t units_t4{};
    uint16_t units_t5{};
    int16_t units_x0{};
    int16_t units_x1{};
    int16_t units_x2{};
    int16_t units_x3{};
    int16_t units_x4{};
    int16_t units_x5{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into cleared_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& cleared_cases = reference_file.cases<ClearedCase, 10>("cleared");
inline const auto& cleared_changes = reference_file.changes<8>("cleared");

enum CommanderBuffer : int8_t {
    commander_state,
    commander_unit,
    commander_definition,
    commander_player,
    commander_info,
    commander_game
};

struct CommanderCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref subject{};
    int32_t state_met{};
    int32_t state_cue{};
    uint8_t unit_owner{};
    oa::test::Ref unit_player{};
    oa::test::Ref unit_definition{};
    oa::test::Ref player_info{};
    uint8_t info_side{};
    oa::test::Ref match{};
    /// Index into commander_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& commander_cases = reference_file.cases<CommanderCase, 6>("commander");
inline const auto& commander_changes = reference_file.changes<3>("commander");

enum CountDeathsBuffer : int8_t { count_deaths_state, count_deaths_unit, count_deaths_definition };

struct CountDeathsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref subject{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    oa::test::Ref unit_definition{};
    /// Index into count_deaths_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& count_deaths_cases = reference_file.cases<CountDeathsCase, 6>("count_deaths");
inline const auto& count_deaths_changes = reference_file.changes<14>("count_deaths");

enum CrossXBuffer : int8_t { cross_x_state, cross_x_unit };

struct CrossXCase {
    oa::test::Ref self{};
    oa::test::Ref subject{};
    int32_t state_met{};
    int32_t state_line{};
    uint32_t unit_flags{};
    int16_t unit_x{};
    int16_t unit_z{};
    uint32_t result{};
    /// Index into cross_x_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& cross_x_cases = reference_file.cases<CrossXCase, 10>("cross_x");
inline const auto& cross_x_changes = reference_file.changes<5>("cross_x");

enum CrossZBuffer : int8_t { cross_z_state, cross_z_unit };

struct CrossZCase {
    oa::test::Ref self{};
    oa::test::Ref subject{};
    int32_t state_met{};
    int32_t state_line{};
    uint32_t unit_flags{};
    int16_t unit_x{};
    int16_t unit_z{};
    uint32_t result{};
    /// Index into cross_z_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& cross_z_cases = reference_file.cases<CrossZCase, 10>("cross_z");
inline const auto& cross_z_changes = reference_file.changes<5>("cross_z");

enum DeathBuffer : int8_t { death_state, death_items, death_table, death_payload };

struct DeathCase {
    oa::test::Ref self{};
    oa::test::Ref arg{};
    int32_t state_wins{};
    int32_t state_losses{};
    oa::test::Ref state_victory[3]{};
    oa::test::Ref state_defeat[3]{};
    /// Index into death_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DeathCalled : uint8_t {
    death_calls_first,
    death_calls_second,
    death_calls_third,
    death_calls_save,
    death_calls_load
};

inline const auto& death_cases = reference_file.cases<DeathCase, 4>("death");
inline const auto& death_calls = reference_file.calls<DeathCalled, 2, 8>("death");

enum DefaultLossBuffer : int8_t { default_loss_state, default_loss_game, default_loss_created };

struct DefaultLossCase {
    oa::test::Ref self{};
    uint32_t game_present{};
    uint32_t game_first{};
    uint32_t game_last{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into default_loss_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into default_loss_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DefaultLossCalled : uint8_t { default_loss_calls_create };

inline const auto& default_loss_cases = reference_file.cases<DefaultLossCase, 2>("default_loss");
inline const auto& default_loss_changes = reference_file.changes<38>("default_loss");
inline const auto& default_loss_calls =
    reference_file.calls<DefaultLossCalled, 1, 2>("default_loss");

enum DisableBuffer : int8_t { disable_state };

struct DisableCase {
    oa::test::Ref self{};
    uint32_t state_enabled{};
    uint32_t state_scripted{};
    uint32_t state_win{};
    /// Index into disable_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& disable_cases = reference_file.cases<DisableCase, 1>("disable");
inline const auto& disable_changes = reference_file.changes<4>("disable");

enum EnemyBuffer : int8_t {
    enemy_state,
    enemy_unit,
    enemy_definition,
    enemy_player,
    enemy_info,
    enemy_game
};

struct EnemyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref subject{};
    int32_t state_met{};
    int32_t state_cue{};
    uint8_t unit_owner{};
    oa::test::Ref unit_player{};
    oa::test::Ref unit_definition{};
    oa::test::Ref player_info{};
    uint8_t info_side{};
    oa::test::Ref match{};
    /// Index into enemy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into enemy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EnemyCalled : uint8_t { enemy_calls_play };

inline const auto& enemy_cases = reference_file.cases<EnemyCase, 6>("enemy");
inline const auto& enemy_changes = reference_file.changes<5>("enemy");
inline const auto& enemy_calls = reference_file.calls<EnemyCalled, 4, 2>("enemy");

enum EventThreeBuffer : int8_t {
    event_three_state,
    event_three_items,
    event_three_table,
    event_three_payload
};

struct EventThreeCase {
    oa::test::Ref self{};
    oa::test::Ref arg{};
    int32_t state_wins{};
    int32_t state_losses{};
    oa::test::Ref state_victory[3]{};
    oa::test::Ref state_defeat[3]{};
    /// Index into event_three_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EventThreeCalled : uint8_t {
    event_three_calls_first,
    event_three_calls_second,
    event_three_calls_third,
    event_three_calls_save,
    event_three_calls_load
};

inline const auto& event_three_cases = reference_file.cases<EventThreeCase, 4>("event_three");
inline const auto& event_three_calls = reference_file.calls<EventThreeCalled, 2, 8>("event_three");

enum EventTwoBuffer : int8_t {
    event_two_state,
    event_two_items,
    event_two_table,
    event_two_payload
};

struct EventTwoCase {
    oa::test::Ref self{};
    oa::test::Ref arg{};
    int32_t state_wins{};
    int32_t state_losses{};
    oa::test::Ref state_victory[3]{};
    oa::test::Ref state_defeat[3]{};
    /// Index into event_two_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EventTwoCalled : uint8_t {
    event_two_calls_first,
    event_two_calls_second,
    event_two_calls_third,
    event_two_calls_save,
    event_two_calls_load
};

inline const auto& event_two_cases = reference_file.cases<EventTwoCase, 4>("event_two");
inline const auto& event_two_calls = reference_file.calls<EventTwoCalled, 2, 8>("event_two");

enum LatchBuffer : int8_t { latch_state };

struct LatchCase {
    oa::test::Ref self{};
    uint32_t value{};
    uint32_t state_scripted{};
    uint32_t state_win{};
    /// Index into latch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& latch_cases = reference_file.cases<LatchCase, 2>("latch");
inline const auto& latch_changes = reference_file.changes<7>("latch");

enum LoadListsBuffer : int8_t {
    load_lists_state,
    load_lists_items,
    load_lists_table,
    load_lists_payload,
    load_lists_game,
    load_lists_mission
};

struct LoadListsCase {
    oa::test::Ref self{};
    oa::test::Ref arg{};
    int32_t state_wins{};
    int32_t state_losses{};
    oa::test::Ref state_victory[3]{};
    oa::test::Ref state_defeat[3]{};
    oa::test::Ref game_mission{};
    uint32_t mission_kind{};
    oa::test::Ref match{};
    /// Index into load_lists_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadListsCalled : uint8_t {
    load_lists_calls_first,
    load_lists_calls_second,
    load_lists_calls_third,
    load_lists_calls_save,
    load_lists_calls_load
};

inline const auto& load_lists_cases = reference_file.cases<LoadListsCase, 6>("load_lists");
inline const auto& load_lists_calls = reference_file.calls<LoadListsCalled, 2, 8>("load_lists");

enum MarkBuffer : int8_t { mark_state, mark_unit };

struct MarkCase {
    oa::test::Ref self{};
    oa::test::Ref subject{};
    uint16_t state_id{};
    uint8_t state_found{};
    uint32_t unit_flags{};
    uint16_t unit_id{};
    uint32_t result{};
    /// Index into mark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& mark_cases = reference_file.cases<MarkCase, 5>("mark");
inline const auto& mark_changes = reference_file.changes<1>("mark");

enum PollBuffer : int8_t { poll_state, poll_game, poll_mission, poll_rng, poll_loss };

struct PollCase {
    oa::test::Ref self{};
    uint32_t state_enabled{};
    uint32_t state_scripted{};
    uint32_t state_win{};
    int32_t state_losses{};
    oa::test::Ref state_defeat{};
    uint32_t game_tick{};
    oa::test::Ref game_mission{};
    uint32_t game_present{};
    uint16_t game_limit{};
    int32_t mission_kind{};
    uint32_t rng_seed{};
    int32_t loss_met{};
    oa::test::Ref match{};
    uint8_t timed{};
    uint32_t deadline{};
    uint32_t result{};
    bool deadline_written{};
    uint32_t deadline_after{};
    /// Index into poll_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into poll_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PollCalled : uint8_t { poll_calls_flag, poll_calls_random_data };

inline const auto& poll_cases = reference_file.cases<PollCase, 20>("poll");
inline const auto& poll_changes = reference_file.changes<22>("poll");
inline const auto& poll_calls = reference_file.calls<PollCalled, 1, 24>("poll");

enum ReadAllBuffer : int8_t { read_all_state, read_all_bank };

struct ReadAllCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_all_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_all_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadAllCalled : uint8_t { read_all_calls_open, read_all_calls_fetch };

inline const auto& read_all_cases = reference_file.cases<ReadAllCase, 2>("read_all");
inline const auto& read_all_changes = reference_file.changes<16>("read_all");
inline const auto& read_all_calls = reference_file.calls<ReadAllCalled, 3, 6>("read_all");

enum ReadColumnBuffer : int8_t { read_column_state, read_column_bank };

struct ReadColumnCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_column_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_column_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadColumnCalled : uint8_t { read_column_calls_open, read_column_calls_fetch };

inline const auto& read_column_cases = reference_file.cases<ReadColumnCase, 2>("read_column");
inline const auto& read_column_changes = reference_file.changes<16>("read_column");
inline const auto& read_column_calls = reference_file.calls<ReadColumnCalled, 3, 6>("read_column");

enum ReadLeaderBuffer : int8_t { read_leader_state, read_leader_bank };

struct ReadLeaderCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_leader_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_leader_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadLeaderCalled : uint8_t { read_leader_calls_open, read_leader_calls_fetch };

inline const auto& read_leader_cases = reference_file.cases<ReadLeaderCase, 2>("read_leader");
inline const auto& read_leader_changes = reference_file.changes<16>("read_leader");
inline const auto& read_leader_calls = reference_file.calls<ReadLeaderCalled, 3, 6>("read_leader");

enum ReadQuotaBuffer : int8_t { read_quota_state, read_quota_bank };

struct ReadQuotaCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_quota_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_quota_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadQuotaCalled : uint8_t { read_quota_calls_open, read_quota_calls_fetch };

inline const auto& read_quota_cases = reference_file.cases<ReadQuotaCase, 2>("read_quota");
inline const auto& read_quota_changes = reference_file.changes<24>("read_quota");
inline const auto& read_quota_calls = reference_file.calls<ReadQuotaCalled, 3, 8>("read_quota");

enum ReadRowBuffer : int8_t { read_row_state, read_row_bank };

struct ReadRowCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_row_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadRowCalled : uint8_t { read_row_calls_open, read_row_calls_fetch };

inline const auto& read_row_cases = reference_file.cases<ReadRowCase, 2>("read_row");
inline const auto& read_row_changes = reference_file.changes<16>("read_row");
inline const auto& read_row_calls = reference_file.calls<ReadRowCalled, 3, 6>("read_row");

enum ReadTimerBuffer : int8_t { read_timer_state, read_timer_bank };

struct ReadTimerCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_timer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadTimerCalled : uint8_t { read_timer_calls_open, read_timer_calls_fetch };

inline const auto& read_timer_cases = reference_file.cases<ReadTimerCase, 2>("read_timer");
inline const auto& read_timer_changes = reference_file.changes<16>("read_timer");
inline const auto& read_timer_calls = reference_file.calls<ReadTimerCalled, 3, 6>("read_timer");

enum ReadWipeBuffer : int8_t { read_wipe_state, read_wipe_bank };

struct ReadWipeCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_wipe_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_wipe_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadWipeCalled : uint8_t { read_wipe_calls_open, read_wipe_calls_fetch };

inline const auto& read_wipe_cases = reference_file.cases<ReadWipeCase, 2>("read_wipe");
inline const auto& read_wipe_changes = reference_file.changes<16>("read_wipe");
inline const auto& read_wipe_calls = reference_file.calls<ReadWipeCalled, 3, 6>("read_wipe");

enum SaveListsBuffer : int8_t {
    save_lists_state,
    save_lists_items,
    save_lists_table,
    save_lists_payload,
    save_lists_game,
    save_lists_mission
};

struct SaveListsCase {
    oa::test::Ref self{};
    oa::test::Ref arg{};
    int32_t state_wins{};
    int32_t state_losses{};
    oa::test::Ref state_victory[3]{};
    oa::test::Ref state_defeat[3]{};
    oa::test::Ref game_mission{};
    uint32_t mission_kind{};
    oa::test::Ref match{};
    /// Index into save_lists_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveListsCalled : uint8_t {
    save_lists_calls_first,
    save_lists_calls_second,
    save_lists_calls_third,
    save_lists_calls_save,
    save_lists_calls_load
};

inline const auto& save_lists_cases = reference_file.cases<SaveListsCase, 6>("save_lists");
inline const auto& save_lists_calls = reference_file.calls<SaveListsCalled, 2, 8>("save_lists");

enum SecondScanBuffer : int8_t { second_scan_state, second_scan_game, second_scan_units };

struct SecondScanCase {
    oa::test::Ref self{};
    int32_t state_met{};
    uint16_t state_id{};
    uint8_t state_found{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    oa::test::Ref game_next{};
    oa::test::Ref game_end{};
    uint32_t units_f0{};
    uint32_t units_f1{};
    uint32_t units_f2{};
    uint32_t units_f3{};
    uint32_t units_f4{};
    uint32_t units_f5{};
    uint16_t units_t0{};
    uint16_t units_t1{};
    uint16_t units_t2{};
    uint16_t units_t3{};
    uint16_t units_t4{};
    uint16_t units_t5{};
    int16_t units_x0{};
    int16_t units_x1{};
    int16_t units_x2{};
    int16_t units_x3{};
    int16_t units_x4{};
    int16_t units_x5{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into second_scan_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& second_scan_cases = reference_file.cases<SecondScanCase, 10>("second_scan");
inline const auto& second_scan_changes = reference_file.changes<2>("second_scan");

enum WipedBuffer : int8_t { wiped_state, wiped_game, wiped_units, wiped_unit, wiped_definition };

struct WipedCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref subject{};
    int32_t state_met{};
    uint16_t state_id{};
    uint8_t state_found{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    oa::test::Ref game_next{};
    oa::test::Ref game_end{};
    uint32_t units_f0{};
    uint32_t units_f1{};
    uint32_t units_f2{};
    uint32_t units_f3{};
    uint32_t units_f4{};
    uint32_t units_f5{};
    uint16_t units_t0{};
    uint16_t units_t1{};
    uint16_t units_t2{};
    uint16_t units_t3{};
    uint16_t units_t4{};
    uint16_t units_t5{};
    int16_t units_x0{};
    int16_t units_x1{};
    int16_t units_x2{};
    int16_t units_x3{};
    int16_t units_x4{};
    int16_t units_x5{};
    oa::test::Ref unit_definition{};
    oa::test::Ref match{};
    /// Index into wiped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wiped_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WipedCalled : uint8_t { wiped_calls_lookup };

inline const auto& wiped_cases = reference_file.cases<WipedCase, 10>("wiped");
inline const auto& wiped_changes = reference_file.changes<31>("wiped");
inline const auto& wiped_calls = reference_file.calls<WipedCalled, 1, 9>("wiped");

enum WriteAllBuffer : int8_t { write_all_state, write_all_bank };

struct WriteAllCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_all_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WriteAllCalled : uint8_t { write_all_calls_open, write_all_calls_store };

inline const auto& write_all_cases = reference_file.cases<WriteAllCase, 1>("write_all");
inline const auto& write_all_calls = reference_file.calls<WriteAllCalled, 3, 3>("write_all");

enum WriteColumnBuffer : int8_t { write_column_state, write_column_bank };

struct WriteColumnCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_column_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WriteColumnCalled : uint8_t { write_column_calls_open, write_column_calls_store };

inline const auto& write_column_cases = reference_file.cases<WriteColumnCase, 1>("write_column");
inline const auto& write_column_calls =
    reference_file.calls<WriteColumnCalled, 3, 3>("write_column");

enum WriteLeaderBuffer : int8_t { write_leader_state, write_leader_bank };

struct WriteLeaderCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_leader_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WriteLeaderCalled : uint8_t { write_leader_calls_open, write_leader_calls_store };

inline const auto& write_leader_cases = reference_file.cases<WriteLeaderCase, 1>("write_leader");
inline const auto& write_leader_calls =
    reference_file.calls<WriteLeaderCalled, 3, 3>("write_leader");

enum WriteQuotaBuffer : int8_t { write_quota_state, write_quota_bank };

struct WriteQuotaCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_quota_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WriteQuotaCalled : uint8_t { write_quota_calls_open, write_quota_calls_store };

inline const auto& write_quota_cases = reference_file.cases<WriteQuotaCase, 1>("write_quota");
inline const auto& write_quota_calls = reference_file.calls<WriteQuotaCalled, 3, 4>("write_quota");

enum WriteRowBuffer : int8_t { write_row_state, write_row_bank };

struct WriteRowCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WriteRowCalled : uint8_t { write_row_calls_open, write_row_calls_store };

inline const auto& write_row_cases = reference_file.cases<WriteRowCase, 1>("write_row");
inline const auto& write_row_calls = reference_file.calls<WriteRowCalled, 3, 3>("write_row");

enum WriteTimerBuffer : int8_t { write_timer_state, write_timer_bank };

struct WriteTimerCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WriteTimerCalled : uint8_t { write_timer_calls_open, write_timer_calls_store };

inline const auto& write_timer_cases = reference_file.cases<WriteTimerCase, 1>("write_timer");
inline const auto& write_timer_calls = reference_file.calls<WriteTimerCalled, 3, 3>("write_timer");

enum WriteWipeBuffer : int8_t { write_wipe_state, write_wipe_bank };

struct WriteWipeCase {
    oa::test::Ref self{};
    oa::test::Ref account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_wipe_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WriteWipeCalled : uint8_t { write_wipe_calls_open, write_wipe_calls_store };

inline const auto& write_wipe_cases = reference_file.cases<WriteWipeCase, 1>("write_wipe");
inline const auto& write_wipe_calls = reference_file.calls<WriteWipeCalled, 3, 3>("write_wipe");

enum SingleBuffer : int8_t { single_state, single_game, single_units };

struct SingleCase {
    oa::test::Ref self{};
    int32_t state_met{};
    uint16_t state_id{};
    uint8_t state_found{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    oa::test::Ref game_next{};
    oa::test::Ref game_end{};
    uint32_t units_f0{};
    uint32_t units_f1{};
    uint32_t units_f2{};
    uint32_t units_f3{};
    uint32_t units_f4{};
    uint32_t units_f5{};
    uint16_t units_t0{};
    uint16_t units_t1{};
    uint16_t units_t2{};
    uint16_t units_t3{};
    uint16_t units_t4{};
    uint16_t units_t5{};
    int16_t units_x0{};
    int16_t units_x1{};
    int16_t units_x2{};
    int16_t units_x3{};
    int16_t units_x4{};
    int16_t units_x5{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into single_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& single_cases = reference_file.cases<SingleCase, 2>("single");
inline const auto& single_changes = reference_file.changes<1>("single");

enum SecondRowBuffer : int8_t { second_row_state, second_row_game, second_row_units };

struct SecondRowCase {
    oa::test::Ref self{};
    int32_t state_met{};
    uint16_t state_id{};
    uint8_t state_found{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    oa::test::Ref game_next{};
    oa::test::Ref game_end{};
    uint32_t units_f0{};
    uint32_t units_f1{};
    uint32_t units_f2{};
    uint32_t units_f3{};
    uint32_t units_f4{};
    uint32_t units_f5{};
    uint16_t units_t0{};
    uint16_t units_t1{};
    uint16_t units_t2{};
    uint16_t units_t3{};
    uint16_t units_t4{};
    uint16_t units_t5{};
    int16_t units_z0{};
    int16_t units_z1{};
    int16_t units_z2{};
    int16_t units_z3{};
    int16_t units_z4{};
    int16_t units_z5{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into second_row_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& second_row_cases = reference_file.cases<SecondRowCase, 3>("second_row");
inline const auto& second_row_changes = reference_file.changes<2>("second_row");

/// Applies the recorded edits to a copy. Every other byte must remain intact.
template <typename T, typename Case, typename Change>
T changed(T before, const Case& c, const Change* changes, int buffer = 0) {
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& edit = changes[c.first_change + i];
        if (edit.buffer == buffer) {
            OA_CHECK(edit.offset < bytes.size());
            bytes.at(edit.offset) = edit.value;
        }
    }
    return std::bit_cast<T>(bytes);
}

template <typename T>
void same(const T& actual, const T& expected) {
    OA_CHECK(std::memcmp(&actual, &expected, sizeof(T)) == 0);
}

void flags() {
    for (const auto& c : latch_cases) {
        EndLists lists{};
        lists.scripted = c.state_scripted;
        lists.win = c.state_win;
        const auto expected = changed(lists, c, latch_changes);
        sim_latch_scripted_end(lists, c.value);
        same(lists, expected);
    }
    for (const auto& c : disable_cases) {
        EndLists lists{};
        lists.enabled = c.state_enabled;
        lists.scripted = c.state_scripted;
        lists.win = c.state_win;
        const auto expected = changed(lists, c, disable_changes);
        sim_disable_mission_end(lists);
        same(lists, expected);
    }
}

template <typename Cases, typename Changes, typename Cross>
void lines(const Cases& cases, const Changes& changes, Cross cross) {
    for (const auto& c : cases) {
        Line line{};
        line.line = c.state_line;
        line.check.state.satisfied = c.state_met;
        const auto expected = changed(line, c, changes);
        KingdomsUnit unit{};
        unit.flags = c.unit_flags;
        unit.cell[0] = c.unit_x;
        unit.cell[1] = c.unit_z;
        OA_CHECK(cross(line, unit) == c.result);
        same(line, expected);
    }
}

void survivors() {
    for (const auto& c : mark_cases) {
        TypeSearch search{};
        search.type_index = c.state_id;
        search.found = c.state_found;
        const auto expected = changed(search, c, mark_changes);
        KingdomsUnit unit{};
        unit.type_index = c.unit_id;
        unit.flags = c.unit_flags;
        OA_CHECK(sim_mark_live_type(search, unit) == c.result);
        same(search, expected);
    }
    for (const auto& c : clear_cases) {
        UnitCheck check{};
        check.state.satisfied = c.state_met;
        const auto expected = changed(check, c, clear_changes);
        KingdomsUnit unit{}, parent{};
        unit.flags = c.unit_flags;
        unit.build_remaining = std::bit_cast<float>(c.unit_remaining);
        unit.occupy_follow = c.unit_follow;
        unit.carrier = c.unit_carrier.buffer == clear_parent ? 31 : 0;
        parent.flags = c.parent_flags;
        EndHooks hooks{};
        hooks.context = &parent;
        hooks.carrier = [](void* context, oa_ref32 id) -> const KingdomsUnit* {
            OA_CHECK(id == 31);
            return static_cast<KingdomsUnit*>(context);
        };
        OA_CHECK(sim_clear_if_unit_lives(check, unit, hooks) == c.result);
        same(check, expected);
    }
}

struct World {
    KingdomsGame game{};
    KingdomsUnit units[6]{};
    UnitEnv env{};
    KingdomsUnitDef def{};
    KingdomsPlayerInfo info{};
    MapScriptHooks hooks{};
    std::string cue;
    int32_t kind{}, pan{}, volume{};
    uint32_t sounds{}, lookups{}, resolved{};
    const char* query{};

    World() {
        env.game = &game;
        env.units = units;
        env.unit_count = 6;
        hooks.units = &env;
        hooks.context = this;
        hooks.unit_def = [](void* p, const KingdomsUnit&) -> const KingdomsUnitDef* {
            return &static_cast<World*>(p)->def;
        };
        hooks.unit_seat = [](void* p, const KingdomsUnit& u) {
            OA_CHECK(u.seat == 3);
            return &static_cast<World*>(p)->game.players[2];
        };
        hooks.player_info = [](void* p, const KingdomsPlayer& player) -> const KingdomsPlayerInfo* {
            auto& w = *static_cast<World*>(p);
            OA_CHECK(&player == &w.game.players[2]);
            return &w.info;
        };
        hooks.play_named_sound =
            [](void* p, const char* name, int32_t k, int32_t pan_value, int32_t level) {
                auto& w = *static_cast<World*>(p);
                ++w.sounds;
                w.cue = name;
                w.kind = k;
                w.pan = pan_value;
                w.volume = level;
            };
        hooks.type_id = [](void* p, const char* name) {
            auto& w = *static_cast<World*>(p);
            ++w.lookups;
            OA_CHECK(w.query == name);
            OA_CHECK(std::strcmp(name, "Guard") == 0);
            return w.resolved;
        };
    }

    template <typename Case>
    void seats(const Case& c) {
        game.players[0].units_begin = static_cast<uint32_t>(c.game_first.offset / 312);
        game.players[0].units_end = static_cast<uint32_t>(c.game_last.offset / 312);
        game.players[1].units_begin = static_cast<uint32_t>(c.game_next.offset / 312);
        game.players[1].units_end = static_cast<uint32_t>(c.game_end.offset / 312);
        const uint32_t masks[] = {
            c.units_f0, c.units_f1, c.units_f2, c.units_f3, c.units_f4, c.units_f5
        };
        const uint16_t types[] = {
            c.units_t0, c.units_t1, c.units_t2, c.units_t3, c.units_t4, c.units_t5
        };
        const int16_t cells[] = {
            c.units_x0, c.units_x1, c.units_x2, c.units_x3, c.units_x4, c.units_x5
        };
        for (int i = 0; i < 6; ++i) {
            units[i].flags = masks[i];
            units[i].type_index = types[i];
            units[i].cell[0] = cells[i];
        }
    }
};

// These errors concern the host bindings. A bad slot must stop the scan
// with a diagnostic before it can read a unit from another seat.
template <typename Run>
void binding_error(
    const char* expected, Run run, std::source_location where = std::source_location::current()
) {
    oa::test::expect_abort(
        expected,
        [&] {
            World world;
            run(world);
        },
        where
    );
}

void invalid_bindings() {
    constexpr auto slot_error = "mission end: invalid or missing condition unit slot\n";
    binding_error(slot_error, [](World& w) {
        w.env.units = nullptr;
        UnitCheck check{};
        (void)sim_test_seat_cleared(check, w.env, {});
    });
    for (int count : {-1, 0, 3}) {
        binding_error(slot_error, [count](World& w) {
            w.env.unit_count = count;
            w.game.players[0].units_end = 3;
            UnitCheck check{};
            (void)sim_test_seat_cleared(check, w.env, {});
        });
    }
    binding_error("mission end: invalid or missing commander side\n", [](World& w) {
        w.info.side = 16;
        w.units[0].seat = 3;
        Condition check{Kind::commander};
        sim_note_commander_dead(check, w.units[0], w.hooks);
    });
    binding_error("mission end: invalid or missing timed\n", [](World& w) {
        EndState state{};
        state.lists.enabled = 1;
        (void)sim_poll_mission_end(state, w.env, {});
    });
}

template <typename Cases, typename Changes, typename Note>
void commanders(const Cases& cases, const Changes& changes, Note note) {
    for (const auto& c : cases) {
        World world;
        world.info.side = c.info_side;
        oa::base::text::copy_terminated(world.game.sides[c.info_side].commander, "king");
        oa::base::text::copy_terminated(world.def.unitname, c.name);
        KingdomsUnit unit{};
        unit.seat_byte = c.unit_owner;
        unit.seat = 3;
        Condition condition{Kind::commander, c.state_met, c.state_cue};
        const auto expected = changed(condition, c, changes);
        note(condition, unit, world.hooks);
        same(condition, expected);
        if constexpr (requires { c.call_count; }) {
            OA_CHECK(world.sounds == c.call_count);
            if (c.call_count) {
                const auto& call = enemy_calls[c.first_call];
                OA_CHECK(call.called == enemy_calls_play && call.argument_count == 4);
                OA_CHECK(call.arguments[0].buffer == -3 && world.cue == "Victory Condition");
                OA_CHECK(world.kind == call.arguments[1].offset);
                OA_CHECK(world.pan == call.arguments[2].offset);
                OA_CHECK(world.volume == call.arguments[3].offset);
            }
        } else
            OA_CHECK(world.sounds == 0);
    }
}

void casualties() {
    for (const auto& c : count_deaths_cases) {
        World w;
        oa::base::text::copy_terminated(w.def.unitname, c.name);
        Quota quota{};
        quota.kills_left = c.state_left;
        quota.satisfied = c.state_met;
        quota.celebrated = c.state_cue;
        oa::base::text::copy_terminated(quota.type_name, "Scout");
        const auto expected = changed(quota, c, count_deaths_changes);
        sim_note_type_killed(quota, {}, w.hooks);
        same(quota, expected);
        OA_CHECK(w.sounds == 0);
    }
    for (const auto& c : wiped_cases) {
        World w;
        w.seats(c);
        oa::base::text::copy_terminated(w.def.unitname, c.name);
        TypeSearch search{};
        search.check.state.satisfied = c.state_met;
        search.type_index = c.state_id;
        search.found = c.state_found;
        oa::base::text::copy_terminated(search.type_name, "Guard");
        w.query = search.type_name;
        if (c.call_count) {
            const auto& call = wiped_calls[c.first_call];
            OA_CHECK(call.called == wiped_calls_lookup && call.argument_count == 1);
            OA_CHECK(call.arguments[0].buffer == wiped_state && call.arguments[0].offset == 16);
            w.resolved = static_cast<uint32_t>(call.result.offset);
        }
        const auto expected = changed(search, c, wiped_changes);
        sim_note_type_wiped(search, {}, w.hooks);
        same(search, expected);
        OA_CHECK(w.lookups == c.call_count);
    }
}

void scans() {
    for (const auto& c : single_cases) {
        World w;
        w.env.unit_count = 1;
        w.game.players[0].units_begin = static_cast<uint32_t>(c.game_first.offset / 312);
        w.game.players[0].units_end = static_cast<uint32_t>(c.game_last.offset / 312);
        w.units[0].flags = c.units_f0;
        UnitCheck check{};
        check.state.satisfied = c.state_met;
        const auto expected = changed(check, c, single_changes);
        OA_CHECK(sim_test_seat_cleared(check, w.env, {}) == c.result);
        same(check, expected);
    }
    for (const auto& c : second_row_cases) {
        World w;
        auto& player = w.game.players[1];
        player.units_begin = static_cast<uint32_t>(c.game_next.offset / 312);
        player.units_end = static_cast<uint32_t>(c.game_end.offset / 312);
        w.units[3].flags = c.units_f3;
        w.units[4].flags = c.units_f4;
        w.units[5].flags = c.units_f5;
        w.units[3].cell[1] = c.units_z3;
        w.units[4].cell[1] = c.units_z4;
        w.units[5].cell[1] = c.units_z5;
        Line line{};
        line.check.state = {Kind::pass_z, c.state_met};
        const auto expected = changed(line, c, second_row_changes);
        OA_CHECK(sim_scan_second_seat(line, w.env) == c.result);
        same(line, expected);
    }

    for (const auto& c : cleared_cases) {
        World w;
        w.seats(c);
        UnitCheck check{};
        check.state.satisfied = c.state_met;
        const auto expected = changed(check, c, cleared_changes);
        OA_CHECK(sim_test_seat_cleared(check, w.env, {}) == c.result);
        same(check, expected);
    }
    for (const auto& c : second_scan_cases) {
        World w;
        w.seats(c);
        Line line{};
        line.check.state = {Kind::pass_x, c.state_met};
        const auto expected = changed(line, c, second_scan_changes);
        OA_CHECK(sim_scan_second_seat(line, w.env) == c.result);
        same(line, expected);
    }
}

template <
    typename Record,
    typename Writes,
    typename Stores,
    typename Reads,
    typename Fetches,
    typename Edits>
void account(
    Kind kind,
    const char* name,
    const Writes& writes,
    const Stores& stores,
    const Reads& reads,
    const Fetches& fetches,
    const Edits& edits
) {
    constexpr bool quota = std::is_same_v<Record, Quota>;
    const char* keys[] = {"NumLeftToKill", "Satisfied", "Celebrated"};
    for (const auto& c : writes) {
        Bank bank{};
        OA_CHECK(io::bank_reset(&bank));
        Record state{kind, c.state_met, c.state_cue};
        if constexpr (quota)
            state.kills_left = c.state_left;
        const auto before = state;
        save_defeat(state, bank);
        same(state, before);
        OA_CHECK(bank.accounts->count == 1 && bank.accounts->open == 0);
        if (bank.accounts->count == 1) {
            const auto& row = bank.accounts->items[0];
            OA_CHECK(std::strcmp(row.name, name) == 0);
            OA_CHECK(row.field_count == static_cast<int32_t>(c.call_count) - 1);
            const auto& open = stores[c.first_call];
            OA_CHECK(
                open.called == 0 && open.argument_count == 2 &&
                open.arguments[0].buffer == c.account.buffer && open.arguments[1].buffer == -3
            );
            for (int i = 0; i < row.field_count && i < (quota ? 3 : 2); ++i) {
                const auto& call = stores[c.first_call + 1 + i];
                OA_CHECK(
                    call.called == 1 && call.argument_count == 3 &&
                    call.arguments[0].buffer == c.account.buffer && call.arguments[1].buffer == -3
                );
                const auto& field = row.fields[i];
                OA_CHECK(std::strcmp(field.name, keys[i + (quota ? 0 : 1)]) == 0);
                OA_CHECK(static_cast<int32_t>(field.type) == 1);
                OA_CHECK(static_cast<uint32_t>(field.integer) == call.arguments[2].offset);
            }
        }
        io::bank_destroy(&bank);
    }
    for (const auto& c : reads) {
        Bank bank{};
        OA_CHECK(io::bank_reset(&bank));
        const auto& open = fetches[c.first_call];
        OA_CHECK(
            open.called == 0 && open.argument_count == 2 &&
            open.arguments[0].buffer == c.account.buffer && open.arguments[1].buffer == -3
        );
        if (open.result.offset != 0)
            io::bank_open_account(&bank, name);
        for (uint32_t i = 1; i < c.call_count; ++i) {
            const auto& call = fetches[c.first_call + i];
            OA_CHECK(
                call.called == 1 && call.argument_count == 3 &&
                call.arguments[0].buffer == c.account.buffer && call.arguments[1].buffer == -3
            );
            OA_CHECK(call.arguments[2].offset == 0);
            if (open.result.offset != 0)
                OA_CHECK(
                    io::bank_set_int(
                        &bank, keys[i - (quota ? 1 : 0)], static_cast<int32_t>(call.result.offset)
                    )
                );
        }
        Record state{kind, c.state_met, c.state_cue};
        if constexpr (quota)
            state.kills_left = c.state_left;
        const auto expected = changed(state, c, edits);
        load_defeat(state, bank);
        same(state, expected);
        OA_CHECK(bank.accounts->count == 1 && bank.accounts->open == 0);
        if (bank.accounts->count == 1)
            OA_CHECK(std::strcmp(bank.accounts->items[0].name, name) == 0);
        io::bank_destroy(&bank);
    }
}

void accounts() {
    account<Condition>(
        Kind::commander,
        "DefeatCondition_CommanderKilled",
        write_leader_cases,
        write_leader_calls,
        read_leader_cases,
        read_leader_calls,
        read_leader_changes
    );
    account<Condition>(
        Kind::all_killed,
        "DefeatCondition_AllUnitsKilled",
        write_all_cases,
        write_all_calls,
        read_all_cases,
        read_all_calls,
        read_all_changes
    );
    account<Quota>(
        Kind::quota,
        "DefeatCondition_UnitTypeKilled",
        write_quota_cases,
        write_quota_calls,
        read_quota_cases,
        read_quota_calls,
        read_quota_changes
    );
    account<Condition>(
        Kind::wiped,
        "DefeatCondition_AllUnitsKilledOfType",
        write_wipe_cases,
        write_wipe_calls,
        read_wipe_cases,
        read_wipe_calls,
        read_wipe_changes
    );
    account<Condition>(
        Kind::pass_x,
        "DefeatCondition_AnyUnitPassesX",
        write_column_cases,
        write_column_calls,
        read_column_cases,
        read_column_calls,
        read_column_changes
    );
    account<Condition>(
        Kind::pass_z,
        "DefeatCondition_AnyUnitPassesZ",
        write_row_cases,
        write_row_calls,
        read_row_cases,
        read_row_calls,
        read_row_changes
    );
    account<Condition>(
        Kind::timer,
        "DefeatCondition_DeathTimerRunsOut",
        write_timer_cases,
        write_timer_calls,
        read_timer_cases,
        read_timer_calls,
        read_timer_changes
    );
}

struct Events {
    struct Event {
        int slot{};
        oa_ref32 condition{};
        const void* payload{};
    };

    std::vector<Event> log;
    std::vector<uint32_t> answers;
    uint8_t timed{};
    std::array<uint32_t, 6> random_data{};
    std::vector<uint32_t> seeds_at_flag;
    EndHooks hooks{};

    Events() {
        hooks.context = this;
        hooks.destroyed = [](void* p, oa_ref32 id, const KingdomsUnit& u) {
            static_cast<Events*>(p)->log.push_back({0, id, &u});
        };
        hooks.second = [](void* p, oa_ref32 id, const KingdomsUnit& u) {
            static_cast<Events*>(p)->log.push_back({1, id, &u});
        };
        hooks.third = [](void* p, oa_ref32 id, const KingdomsUnit& u) {
            static_cast<Events*>(p)->log.push_back({2, id, &u});
        };
        hooks.save = [](void* p, oa_ref32 id, Bank& b) {
            static_cast<Events*>(p)->log.push_back({3, id, &b});
        };
        hooks.load = [](void* p, oa_ref32 id, Bank& b) {
            static_cast<Events*>(p)->log.push_back({4, id, &b});
        };
        hooks.query = [](void* p, oa_ref32 id) {
            auto& e = *static_cast<Events*>(p);
            auto i = e.log.size();
            e.log.push_back({0, id, nullptr});
            OA_CHECK(i < e.answers.size());
            return i < e.answers.size() ? e.answers[i] : 0u;
        };
        hooks.timed = [](void* p) {
            auto& e = *static_cast<Events*>(p);
            OA_CHECK(e.log.empty());
            e.seeds_at_flag.push_back(e.random_data.back());
            return e.timed;
        };
    }
};

template <typename Case>
EndState registered(const Case& c) {
    EndState state{};
    state.lists.victory_count = c.state_wins;
    state.lists.defeat_count = c.state_losses;
    for (int i = 0; i < 3; ++i) {
        state.lists.victory[i] = static_cast<oa_ref32>(c.state_victory[i].offset);
        state.lists.defeat[i] = static_cast<oa_ref32>(c.state_defeat[i].offset);
    }
    return state;
}

template <typename Cases, typename Calls, typename Run>
void events(const Cases& cases, const Calls& calls, Run run) {
    for (const auto& c : cases) {
        auto state = registered(c);
        const auto before = state.lists;
        Events event;
        KingdomsUnit unit{};
        Bank bank{};
        const void* payload{};
        if constexpr (requires { c.mission_kind; }) {
            payload = &bank;
            run(state, MissionHeader{static_cast<int32_t>(c.mission_kind)}, bank, event.hooks);
        } else {
            payload = &unit;
            run(state.lists, unit, event.hooks);
        }
        same(state.lists, before);
        OA_CHECK(event.log.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count && i < event.log.size(); ++i) {
            const auto& call = calls[c.first_call + i];
            const auto& seen = event.log[i];
            OA_CHECK(call.argument_count == 2 && call.called == seen.slot);
            OA_CHECK(call.arguments[0].buffer == 1 && call.arguments[0].offset == seen.condition);
            OA_CHECK(
                call.arguments[1].buffer == c.arg.buffer && call.arguments[1].offset == c.arg.offset
            );
            OA_CHECK(seen.payload == payload);
        }
    }
}

template <typename Cases, typename Calls>
void queries(const Cases& cases, const Calls& calls, bool victory) {
    for (const auto& c : cases) {
        World w;
        w.game.local_seat = c.game_seat;
        w.game.players[c.game_seat].units_built = c.game_present;
        auto state = registered(c);
        const auto before = state.lists;
        Events event;
        for (uint32_t i = 0; i < c.call_count; ++i)
            event.answers.push_back(static_cast<uint32_t>(calls[c.first_call + i].result.offset));
        const auto result = victory ? sim_end_list_all_pass(state.lists, w.game, event.hooks)
                                    : sim_ensure_all_killed(state, w.env, event.hooks);
        OA_CHECK(result == c.result);
        same(state.lists, before);
        OA_CHECK(event.log.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count && i < event.log.size(); ++i) {
            const auto& call = calls[c.first_call + i];
            OA_CHECK(call.called == 0 && call.argument_count == 1 && call.arguments[0].buffer == 1);
            OA_CHECK(event.log[i].condition == call.arguments[0].offset);
        }
    }
}

void defaults() {
    for (const auto& c : default_loss_cases) {
        World w;
        w.game.players[0].units_built = c.game_present;
        w.game.players[0].units_begin = c.game_first;
        w.game.players[0].units_end = c.game_last;
        EndState state{};
        state.fallback.state = {Kind::timer, 42, 43};
        const auto& create = default_loss_calls[c.first_call];
        OA_CHECK(
            c.call_count == 1 && create.called == default_loss_calls_create &&
            create.argument_count == 1
        );
        OA_CHECK(
            create.arguments[0].offset == sizeof(UnitCheck) &&
            create.result.buffer == default_loss_created
        );
        OA_CHECK(sim_ensure_all_killed(state, w.env, {}) == c.result);
        auto lists = changed(EndLists{}, c, default_loss_changes, default_loss_state);
        // The built-in record occupies a reserved slot in the controller.
        OA_CHECK(lists.defeat[0] != 0);
        lists.defeat[0] = UINT32_MAX;
        same(state.lists, lists);
        std::array<uint8_t, 16> fill{};
        fill.fill(0x55);
        auto check =
            changed(std::bit_cast<UnitCheck>(fill), c, default_loss_changes, default_loss_created);
        OA_CHECK(check.visit != 0);
        check.state.kind = Kind::all_killed;
        check.visit = UINT32_MAX;
        same(state.fallback, check);

        Bank bank{};
        OA_CHECK(io::bank_reset(&bank));
        sim_save_end_lists(state, {1}, bank, {});
        OA_CHECK(bank.accounts->count == 1);
        state.fallback.state.satisfied = 23;
        sim_load_end_lists(state, {1}, bank, {});
        same(state.fallback, check);
        io::bank_destroy(&bank);
        sim_fanout_end_slot1(state.lists, {}, {});
        sim_fanout_end_slot2(state.lists, {}, {});
        sim_fanout_end_slot3(state.lists, {}, {});
        OA_CHECK(sim_ensure_all_killed(state, w.env, {}) == c.result);
        same(state.lists, lists);
    }
}

void polling() {
    for (const auto& c : poll_cases) {
        World w;
        w.game.sim_tick = c.game_tick;
        w.game.players[0].units_built = c.game_present;
        w.game.players[0].unit_limit = c.game_limit;
        MissionHeader mission{c.mission_kind};
        w.env.mission = &mission;
        EndState state{};
        state.lists.enabled = c.state_enabled;
        state.lists.scripted = c.state_scripted;
        state.lists.win = c.state_win;
        state.lists.defeat_count = c.state_losses;
        Events event;
        event.timed = c.timed;
        event.random_data.back() = c.rng_seed;
        w.env.slot_seed = &event.random_data.back();
        const auto expected = changed(event.random_data, c, poll_changes, poll_rng);
        if (c.state_defeat.buffer == poll_loss) {
            state.lists.defeat[0] = 12;
            event.answers.push_back(static_cast<uint32_t>(c.loss_met));
        }
        state.deadline = c.deadline;
        const auto before = state.lists;
        OA_CHECK(sim_poll_mission_end(state, w.env, event.hooks) == c.result);
        same(state.lists, before);
        OA_CHECK(event.log.size() == event.answers.size());
        OA_CHECK(state.deadline == (c.deadline_written ? c.deadline_after : c.deadline));
        same(event.random_data, expected);

        // A draw changes the seed in place. Check the seed at each flag read
        // as well as on return, so a draw before the read cannot go unnoticed.
        std::size_t flags_seen = 0;
        bool drew = false;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = poll_calls[c.first_call + i];
            OA_CHECK(call.argument_count == 0);
            if (call.called == poll_calls_flag) {
                OA_CHECK(call.result.buffer == -1 && call.result.offset == event.timed);
                OA_CHECK(flags_seen < event.seeds_at_flag.size());
                if (flags_seen < event.seeds_at_flag.size())
                    OA_CHECK(
                        event.seeds_at_flag[flags_seen] == (drew ? expected.back() : c.rng_seed)
                    );
                ++flags_seen;
            } else {
                OA_CHECK(call.called == poll_calls_random_data);
                OA_CHECK(call.result.buffer == poll_rng && call.result.offset == 0);
                OA_CHECK(!drew);
                drew = true;
            }
        }
        OA_CHECK(flags_seen == event.seeds_at_flag.size());
        OA_CHECK(drew == (event.random_data.back() != c.rng_seed));
    }
}

} // namespace

int main() {
    flags();
    lines(cross_x_cases, cross_x_changes, sim_note_unit_crosses_x);
    lines(cross_z_cases, cross_z_changes, sim_note_unit_crosses_z);
    survivors();
    commanders(enemy_cases, enemy_changes, sim_note_enemy_commander);
    commanders(commander_cases, commander_changes, sim_note_commander_dead);
    casualties();
    scans();
    accounts();
    events(death_cases, death_calls, sim_fanout_end_slot1);
    events(event_two_cases, event_two_calls, sim_fanout_end_slot2);
    events(event_three_cases, event_three_calls, sim_fanout_end_slot3);
    events(save_lists_cases, save_lists_calls, sim_save_end_lists);
    events(load_lists_cases, load_lists_calls, sim_load_end_lists);
    queries(all_pass_cases, all_pass_calls, true);
    queries(any_loss_cases, any_loss_calls, false);
    defaults();
    polling();
    invalid_bindings();
    return oa::test::check_exit_status();
}

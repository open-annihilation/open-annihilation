// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Console token storage, command lookup, scripts and command effects.
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/console/message_ring.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/ui/services/commands.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::console;
namespace settings = oa::kingdoms::ui::frontend::messages;
namespace records = oa::kingdoms::netgame::records;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/console/tests/cases/commands_test.txt"};

enum ClearChatBuffer : int8_t { clear_chat_game };

struct ClearChatCase {
    uint16_t game_write{};
    uint16_t game_read{};
    oa::test::Ref match_ref{};
    /// Index into clear_chat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_chat_cases = reference_file.cases<ClearChatCase, 3>("clear_chat");
inline const auto& clear_chat_changes = reference_file.changes<6>("clear_chat");

enum ChatLineBuffer : int8_t { chat_line_game, chat_line_prefs, chat_line_options, chat_line_source };

struct ChatLineCase {
    const char* name{};
    oa::test::Ref text{};
    uint8_t channel{};
    uint16_t extra{};
    uint8_t sender{};
    uint16_t game_write{};
    uint16_t game_read{};
    uint8_t game_local{};
    uint32_t game_tick{};
    int32_t game_phase{};
    oa::test::Ref prefs_interface_ref{};
    int32_t options_lines{};
    uint8_t source_first{};
    oa::test::Ref match_ref{};
    oa::test::Ref settings_ref{};
    oa::test::Ref copy_proc{};
    /// Index into chat_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into chat_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChatLineCalled : uint8_t { chat_line_calls_copy, chat_line_calls_sound, chat_line_calls_lock, chat_line_calls_enter, chat_line_calls_find, chat_line_calls_present, chat_line_calls_leave };
using ChatLineCall = oa::test::Call<ChatLineCalled, 4>;

inline const auto& chat_line_cases = reference_file.cases<ChatLineCase, 10>("chat_line");
inline const auto& chat_line_changes = reference_file.changes<397>("chat_line");
inline const auto& chat_line_calls = reference_file.calls<ChatLineCalled, 4, 35>("chat_line");

enum VisitsBuffer : int8_t { visits_line, visits_game, visits_defs };

struct VisitsCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_count{};
    oa::test::Ref game_types{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    int32_t game_edge{};
    int32_t defs_right{};
    int32_t defs_left{};
    int32_t defs_tail{};
    int32_t defs_third{};
    oa::test::Ref match_ref{};
    /// Index into visits_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum VisitsCalled : uint8_t { visits_calls_height, visits_calls_place, visits_calls_open_file, visits_calls_match };
using VisitsCall = oa::test::Call<VisitsCalled, 10>;

inline const auto& visits_cases = reference_file.cases<VisitsCase, 7>("visits");
inline const auto& visits_calls = reference_file.calls<VisitsCalled, 10, 53>("visits");

enum AnnouncementsBuffer : int8_t { announcements_line, announcements_selected, announcements_seat, announcements_names };

struct AnnouncementsCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref selected_units[2]{};
    uint16_t selected_first{};
    uint16_t selected_second{};
    oa::test::Ref selected_owner{};
    oa::test::Ref selected_another{};
    uint32_t seat_id{};
    /// Index into announcements_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into announcements_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AnnouncementsCalled : uint8_t { announcements_calls_collect, announcements_calls_allocate, announcements_calls_release, announcements_calls_broadcast };

inline const auto& announcements_cases = reference_file.cases<AnnouncementsCase, 3>("announcements");
inline const auto& announcements_changes = reference_file.changes<38>("announcements");
inline const auto& announcements_calls = reference_file.calls<AnnouncementsCalled, 3, 18>("announcements");

enum AiLimitBuffer : int8_t { ai_limit_line, ai_limit_game };

struct AiLimitCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_start{};
    int32_t game_squad{};
    uint8_t game_kind{};
    int32_t game_last{};
    int32_t game_last_group{};
    uint8_t game_last_kind{};
    int32_t game_middle{};
    int32_t game_middle_group{};
    uint8_t game_middle_kind{};
    oa::test::Ref match_ref{};
    int32_t enabled{};
    bool enabled_written{};
    int32_t enabled_after{};
    /// Index into ai_limit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AiLimitCalled : uint8_t { ai_limit_calls_parse, ai_limit_calls_apply };

inline const auto& ai_limit_cases = reference_file.cases<AiLimitCase, 4>("ai_limit");
inline const auto& ai_limit_calls = reference_file.calls<AiLimitCalled, 4, 8>("ai_limit");

enum InitialWeightBuffer : int8_t { initial_weight_line, initial_weight_game };

struct InitialWeightCase {
    const char* name{};
    oa::test::Ref command{};
    oa::test::Ref line_words[3]{};
    int32_t line_count{};
    int32_t game_start{};
    int32_t game_squad{};
    uint8_t game_kind{};
    int32_t game_middle{};
    int32_t game_middle_group{};
    uint8_t game_middle_kind{};
    int32_t game_last{};
    int32_t game_last_group{};
    uint8_t game_last_kind{};
    oa::test::Ref match_ref{};
    /// Index into initial_weight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InitialWeightCalled : uint8_t { initial_weight_calls_parse, initial_weight_calls_apply };

inline const auto& initial_weight_cases = reference_file.cases<InitialWeightCase, 1>("initial_weight");
inline const auto& initial_weight_calls = reference_file.calls<InitialWeightCalled, 4, 2>("initial_weight");

enum InitialLimitBuffer : int8_t { initial_limit_line, initial_limit_game };

struct InitialLimitCase {
    const char* name{};
    oa::test::Ref command{};
    oa::test::Ref line_words[3]{};
    int32_t line_count{};
    int32_t game_start{};
    int32_t game_squad{};
    uint8_t game_kind{};
    int32_t game_middle{};
    int32_t game_middle_group{};
    uint8_t game_middle_kind{};
    int32_t game_last{};
    int32_t game_last_group{};
    uint8_t game_last_kind{};
    oa::test::Ref match_ref{};
    /// Index into initial_limit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InitialLimitCalled : uint8_t { initial_limit_calls_parse, initial_limit_calls_apply };

inline const auto& initial_limit_cases = reference_file.cases<InitialLimitCase, 1>("initial_limit");
inline const auto& initial_limit_calls = reference_file.calls<InitialLimitCalled, 4, 2>("initial_limit");

enum AiWeightBuffer : int8_t { ai_weight_line, ai_weight_game };

struct AiWeightCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_start{};
    int32_t game_squad{};
    uint8_t game_kind{};
    int32_t game_last{};
    int32_t game_last_group{};
    uint8_t game_last_kind{};
    int32_t game_middle{};
    int32_t game_middle_group{};
    uint8_t game_middle_kind{};
    oa::test::Ref match_ref{};
    int32_t enabled{};
    bool enabled_written{};
    int32_t enabled_after{};
    /// Index into ai_weight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AiWeightCalled : uint8_t { ai_weight_calls_parse, ai_weight_calls_apply };

inline const auto& ai_weight_cases = reference_file.cases<AiWeightCase, 4>("ai_weight");
inline const auto& ai_weight_calls = reference_file.calls<AiWeightCalled, 4, 8>("ai_weight");

enum AltBuffer : int8_t { alt_line, alt_root, alt_prefs };

struct AltCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref root_settings{};
    oa::test::Ref prefs_table{};
    uint8_t prefs_flag{};
    oa::test::Ref options{};
    /// Index into alt_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into alt_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AltCalled : uint8_t { alt_calls_apply };

inline const auto& alt_cases = reference_file.cases<AltCase, 7>("alt");
inline const auto& alt_changes = reference_file.changes<5>("alt");
inline const auto& alt_calls = reference_file.calls<AltCalled, 3, 7>("alt");

enum BindBuffer : int8_t { bind_rows, bind_source, bind_storage };

struct BindCase {
    const char* name{};
    oa::test::Ref key{};
    int32_t handler{};
    int32_t mask{};
    oa::test::Ref rows_key{};
    oa::test::Ref rows_handler{};
    int32_t rows_mask{};
    oa::test::Ref begin{};
    oa::test::Ref end{};
    /// Index into bind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BindCalled : uint8_t { bind_calls_allocate, bind_calls_insert, bind_calls_release };

inline const auto& bind_cases = reference_file.cases<BindCase, 4>("bind");
inline const auto& bind_changes = reference_file.changes<8>("bind");
inline const auto& bind_calls = reference_file.calls<BindCalled, 3, 11>("bind");

enum ClearBuffer : int8_t { clear_line };

struct ClearCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    /// Index into clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_cases = reference_file.cases<ClearCase, 2>("clear");
inline const auto& clear_changes = reference_file.changes<1>("clear");

enum ColorKeyBuffer : int8_t { color_key_line };

struct ColorKeyCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    uint8_t enabled{};
    bool enabled_written{};
    uint8_t enabled_after{};
    /// Index into color_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ColorKeyCalled : uint8_t { color_key_calls_chat };

inline const auto& color_key_cases = reference_file.cases<ColorKeyCase, 6>("color_key");
inline const auto& color_key_calls = reference_file.calls<ColorKeyCalled, 4, 1>("color_key");

enum CompressionBuffer : int8_t { compression_line, compression_game };

struct CompressionCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    uint8_t game_flags{};
    int32_t game_off{};
    oa::test::Ref match_ref{};
    /// Index into compression_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into compression_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CompressionCalled : uint8_t { compression_calls_chat };

inline const auto& compression_cases = reference_file.cases<CompressionCase, 4>("compression");
inline const auto& compression_changes = reference_file.changes<2>("compression");
inline const auto& compression_calls = reference_file.calls<CompressionCalled, 4, 2>("compression");

enum ContourBuffer : int8_t { contour_line };

struct ContourCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t first{};
    int32_t second{};
    bool first_written{};
    int32_t first_after{};
    bool second_written{};
    int32_t second_after{};
};

inline const auto& contour_cases = reference_file.cases<ContourCase, 5>("contour");

enum DebugBuffer : int8_t { debug_line, debug_root, debug_prefs };

struct DebugCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref root_settings{};
    uint8_t prefs_developer{};
    uint8_t prefs_breaks{};
    oa::test::Ref options{};
};

inline const auto& debug_cases = reference_file.cases<DebugCase, 4>("debug");

enum DecimalBuffer : int8_t { decimal_line };

struct DecimalCase {
    const char* name{};
    oa::test::Ref input{};
    int32_t index{};
    /// Bit pattern.
    uint32_t fallback{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
};

inline const auto& decimal_cases = reference_file.cases<DecimalCase, 6>("decimal");

enum DirectoryBuffer : int8_t { directory_line, directory_game };

struct DirectoryCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref match_ref{};
    /// Index into directory_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& directory_cases = reference_file.cases<DirectoryCase, 6>("directory");
inline const auto& directory_changes = reference_file.changes<18>("directory");

enum DispatchBuffer : int8_t { dispatch_line, dispatch_rows, dispatch_storage };

struct DispatchCase {
    const char* name{};
    oa::test::Ref input{};
    int32_t mask{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref rows_key{};
    int32_t rows_mask{};
    oa::test::Ref begin{};
    oa::test::Ref end{};
    uint32_t classes{};
    uint32_t result{};
    bool classes_written{};
    uint32_t classes_after{};
    /// Index into dispatch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DispatchCalled : uint8_t { dispatch_calls_allocate, dispatch_calls_action, dispatch_calls_other, dispatch_calls_release };

inline const auto& dispatch_cases = reference_file.cases<DispatchCase, 8>("dispatch");
inline const auto& dispatch_calls = reference_file.calls<DispatchCalled, 1, 19>("dispatch");

enum EdgeBuffer : int8_t { edge_line, edge_game };

struct EdgeCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref match_ref{};
    /// Index into edge_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& edge_cases = reference_file.cases<EdgeCase, 4>("edge");
inline const auto& edge_changes = reference_file.changes<25>("edge");

enum EndWordBuffer : int8_t { end_word_line };

struct EndWordCase {
    oa::test::Ref input{};
    int32_t index{};
    oa::test::Ref fallback{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref result{};
};

inline const auto& end_word_cases = reference_file.cases<EndWordCase, 1>("end_word");

enum ErrorRateBuffer : int8_t { error_rate_line, error_rate_root, error_rate_prefs };

struct ErrorRateCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref root_settings{};
    oa::test::Ref options{};
    /// Index into error_rate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ErrorRateCalled : uint8_t { error_rate_calls_clamp_error };

inline const auto& error_rate_cases = reference_file.cases<ErrorRateCase, 8>("error_rate");
inline const auto& error_rate_calls = reference_file.calls<ErrorRateCalled, 2, 6>("error_rate");

enum ExpandBuffer : int8_t { expand_line, expand_outer };

struct ExpandCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref caller{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref outer_words[5]{};
    int32_t outer_count{};
    /// Index into expand_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& expand_cases = reference_file.cases<ExpandCase, 3>("expand");
inline const auto& expand_changes = reference_file.changes<9>("expand");

struct FallbackCase {
    uint32_t handler{};
    uint32_t mask{};
    uint32_t callback{};
    uint32_t classes{};
    bool callback_written{};
    uint32_t callback_after{};
    bool classes_written{};
    uint32_t classes_after{};
};

inline const auto& fallback_cases = reference_file.cases<FallbackCase, 2>("fallback");

enum FaultBuffer : int8_t { fault_line, fault_root, fault_prefs };

struct FaultCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref root_settings{};
    uint8_t prefs_developer{};
    uint8_t prefs_breaks{};
    oa::test::Ref options{};
    /// Index into fault_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FaultCalled : uint8_t { fault_calls_value, fault_calls_trap };

inline const auto& fault_cases = reference_file.cases<FaultCase, 2>("fault");
inline const auto& fault_calls = reference_file.calls<FaultCalled, 3, 10>("fault");

enum GiveBuffer : int8_t { give_line, give_game };

struct GiveCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_present{};
    uint8_t game_status{};
    uint8_t game_seat{};
    oa::test::Ref match_ref{};
    /// Index into give_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GiveCalled : uint8_t { give_calls_transfer };

inline const auto& give_cases = reference_file.cases<GiveCase, 10>("give");
inline const auto& give_calls = reference_file.calls<GiveCalled, 3, 3>("give");

enum HistoryBuffer : int8_t { history_root, history_prefs, history_source };

struct HistoryCase {
    const char* name{};
    oa::test::Ref start{};
    int32_t save{};
    oa::test::Ref root_debug{};
    uint8_t prefs_enabled{};
    oa::test::Ref options{};
    uint32_t result{};
    /// Index into history_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HistoryCalled : uint8_t { history_calls_split_text, history_calls_cmp_text, history_calls_save_text, history_calls_cheats, history_calls_dispatch };

inline const auto& history_cases = reference_file.cases<HistoryCase, 5>("history");
inline const auto& history_calls = reference_file.calls<HistoryCalled, 3, 20>("history");

enum IgnoreBuffer : int8_t { ignore_line, ignore_game };

struct IgnoreCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref match_ref{};
    /// Index into ignore_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& ignore_cases = reference_file.cases<IgnoreCase, 5>("ignore");
inline const auto& ignore_changes = reference_file.changes<8>("ignore");

enum IncludeScriptBuffer : int8_t { include_script_line, include_script_game, include_script_source };

struct IncludeScriptCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    oa::test::Ref match_ref{};
    /// Index into include_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum IncludeScriptCalled : uint8_t { include_script_calls_open_file, include_script_calls_read_file, include_script_calls_execute, include_script_calls_release, include_script_calls_close_file };

inline const auto& include_script_cases = reference_file.cases<IncludeScriptCase, 3>("include_script");
inline const auto& include_script_calls = reference_file.calls<IncludeScriptCalled, 4, 9>("include_script");

enum IntegerBuffer : int8_t { integer_line };

struct IntegerCase {
    const char* name{};
    oa::test::Ref input{};
    int32_t index{};
    int32_t fallback{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t result{};
};

inline const auto& integer_cases = reference_file.cases<IntegerCase, 6>("integer");

enum IntervalBuffer : int8_t { interval_line };

struct IntervalCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t interval{};
    bool interval_written{};
    uint32_t interval_after{};
};

inline const auto& interval_cases = reference_file.cases<IntervalCase, 8>("interval");

enum KennyBuffer : int8_t { kenny_line, kenny_root, kenny_prefs };

struct KennyCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref root_settings{};
    int32_t prefs_level{};
    oa::test::Ref options{};
    /// Index into kenny_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& kenny_cases = reference_file.cases<KennyCase, 8>("kenny");
inline const auto& kenny_changes = reference_file.changes<8>("kenny");

enum KeyBuffer : int8_t { key_game };

struct KeyCase {
    const char* name{};
    uint8_t game_mode{};
    oa::test::Ref match_ref{};
    /// Index into key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum KeyCalled : uint8_t { key_calls_pop, key_calls_show, key_calls_clear, key_calls_refresh, key_calls_cancel, key_calls_bind };

inline const auto& key_cases = reference_file.cases<KeyCase, 25>("key");
inline const auto& key_calls = reference_file.calls<KeyCalled, 1, 39>("key");

enum EscapeKeyBuffer : int8_t { escape_key_game, escape_key_unit };

struct EscapeKeyCase {
    const char* name{};
    uint8_t game_mode{};
    uint32_t game_model{};
    uint32_t game_flags{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t unit_flags{};
    oa::test::Ref match_ref{};
    /// Index into escape_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into escape_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EscapeKeyCalled : uint8_t { escape_key_calls_pop, escape_key_calls_lock, escape_key_calls_enter, escape_key_calls_leave, escape_key_calls_find, escape_key_calls_cast_panel, escape_key_calls_reset, escape_key_calls_release };
using EscapeKeyCall = oa::test::Call<EscapeKeyCalled, 5>;

inline const auto& escape_key_cases = reference_file.cases<EscapeKeyCase, 3>("escape_key");
inline const auto& escape_key_changes = reference_file.changes<13>("escape_key");
inline const auto& escape_key_calls = reference_file.calls<EscapeKeyCalled, 5, 12>("escape_key");

enum LockStepBuffer : int8_t { lock_step_line };

struct LockStepCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    uint8_t locked{};
    int32_t step{};
    bool locked_written{};
    uint8_t locked_after{};
    bool step_written{};
    int32_t step_after{};
};

inline const auto& lock_step_cases = reference_file.cases<LockStepCase, 9>("lock_step");

enum MaximumBuffer : int8_t { maximum_line };

struct MaximumCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t maximum{};
    bool maximum_written{};
    int32_t maximum_after{};
};

inline const auto& maximum_cases = reference_file.cases<MaximumCase, 4>("maximum");

enum MinimumBuffer : int8_t { minimum_line };

struct MinimumCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t minimum{};
    bool minimum_written{};
    uint32_t minimum_after{};
};

inline const auto& minimum_cases = reference_file.cases<MinimumCase, 5>("minimum");

enum MoveBuffer : int8_t { move_line, move_game };

struct MoveCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_x{};
    int32_t game_y{};
    oa::test::Ref match_ref{};
    /// Index into move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& move_cases = reference_file.cases<MoveCase, 5>("move");
inline const auto& move_changes = reference_file.changes<7>("move");

enum MultiplierBuffer : int8_t { multiplier_line };

struct MultiplierCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t multiplier{};
    bool multiplier_written{};
    uint32_t multiplier_after{};
};

inline const auto& multiplier_cases = reference_file.cases<MultiplierCase, 4>("multiplier");

enum NameUnitBuffer : int8_t { name_unit_line, name_unit_selected };

struct NameUnitCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref selected_units[2]{};
    /// Index into name_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NameUnitCalled : uint8_t { name_unit_calls_collect, name_unit_calls_send, name_unit_calls_release };

inline const auto& name_unit_cases = reference_file.cases<NameUnitCase, 3>("name_unit");
inline const auto& name_unit_calls = reference_file.calls<NameUnitCalled, 3, 12>("name_unit");

enum PlacementBuffer : int8_t { placement_line, placement_game, placement_defs };

struct PlacementCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_count{};
    oa::test::Ref game_types{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    int32_t game_edge{};
    int32_t defs_right{};
    int32_t defs_left{};
    int32_t defs_tail{};
    int32_t defs_third{};
    oa::test::Ref match_ref{};
    /// Index into placement_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlacementCalled : uint8_t { placement_calls_height, placement_calls_place, placement_calls_open_file };
using PlacementCall = oa::test::Call<PlacementCalled, 10>;

inline const auto& placement_cases = reference_file.cases<PlacementCase, 7>("placement");
inline const auto& placement_calls = reference_file.calls<PlacementCalled, 10, 32>("placement");

enum ProfileBuffer : int8_t { profile_line, profile_game };

struct ProfileCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_marks{};
    int32_t game_samples{};
    int32_t game_index{};
    oa::test::Ref match_ref{};
    /// Index into profile_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& profile_cases = reference_file.cases<ProfileCase, 6>("profile");
inline const auto& profile_changes = reference_file.changes<16>("profile");

enum RegisterListBuffer : int8_t { register_list_rows };

struct RegisterListCase {
    oa::test::Ref input{};
    oa::test::Ref rows_first{};
    int32_t rows_start{};
    int32_t rows_left{};
    oa::test::Ref rows_second{};
    int32_t rows_finish{};
    int32_t rows_right{};
    /// Index into register_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RegisterListCalled : uint8_t { register_list_calls_bind };

inline const auto& register_list_cases = reference_file.cases<RegisterListCase, 2>("register_list");
inline const auto& register_list_calls = reference_file.calls<RegisterListCalled, 3, 2>("register_list");

enum ScriptBuffer : int8_t { script_source, script_outer };

struct ScriptCase {
    const char* name{};
    oa::test::Ref start{};
    int32_t length{};
    oa::test::Ref params{};
    int32_t mask{};
    oa::test::Ref outer_words[5]{};
    int32_t outer_count{};
    uint32_t result{};
    /// Index into script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScriptCalled : uint8_t { script_calls_dispatch };

inline const auto& script_cases = reference_file.cases<ScriptCase, 6>("script");
inline const auto& script_calls = reference_file.calls<ScriptCalled, 2, 6>("script");

enum ScrollValueBuffer : int8_t { scroll_value_line, scroll_value_root, scroll_value_prefs };

struct ScrollValueCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref root_settings{};
    oa::test::Ref options{};
    /// Index into scroll_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& scroll_value_cases = reference_file.cases<ScrollValueCase, 5>("scroll_value");
inline const auto& scroll_value_changes = reference_file.changes<5>("scroll_value");

enum ShareLimitBuffer : int8_t { share_limit_line };

struct ShareLimitCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t share_limit{};
    bool share_limit_written{};
    uint32_t share_limit_after{};
};

inline const auto& share_limit_cases = reference_file.cases<ShareLimitCase, 7>("share_limit");

enum SharePctBuffer : int8_t { share_pct_line };

struct SharePctCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t share_pct{};
    bool share_pct_written{};
    uint32_t share_pct_after{};
};

inline const auto& share_pct_cases = reference_file.cases<SharePctCase, 7>("share_pct");

enum SpawnBuffer : int8_t { spawn_line, spawn_game, spawn_source };

struct SpawnCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    oa::test::Ref match_ref{};
    /// Index into spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpawnCalled : uint8_t { spawn_calls_open_file, spawn_calls_read_file, spawn_calls_execute, spawn_calls_release, spawn_calls_close_file };

inline const auto& spawn_cases = reference_file.cases<SpawnCase, 3>("spawn");
inline const auto& spawn_calls = reference_file.calls<SpawnCalled, 4, 9>("spawn");

enum SpeedBuffer : int8_t { speed_line, speed_game };

struct SpeedCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref match_ref{};
    /// Index into speed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& speed_cases = reference_file.cases<SpeedCase, 5>("speed");
inline const auto& speed_changes = reference_file.changes<4>("speed");

enum SplitBuffer : int8_t { split_line, split_source };

struct SplitCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref start{};
    oa::test::Ref end{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    /// Index into split_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& split_cases = reference_file.cases<SplitCase, 10>("split");
inline const auto& split_changes = reference_file.changes<273>("split");

enum StatsBuffer : int8_t { stats_line };

struct StatsCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    uint8_t enabled{};
    bool enabled_written{};
    uint8_t enabled_after{};
    /// Index into stats_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StatsCalled : uint8_t { stats_calls_chat };

inline const auto& stats_cases = reference_file.cases<StatsCase, 6>("stats");
inline const auto& stats_calls = reference_file.calls<StatsCalled, 4, 1>("stats");

enum TargetBuffer : int8_t { target_line };

struct TargetCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint32_t target{};
    bool target_written{};
    uint32_t target_after{};
};

inline const auto& target_cases = reference_file.cases<TargetCase, 5>("target");

enum TypedBuffer : int8_t { typed_root, typed_prefs, typed_source };

struct TypedCase {
    const char* name{};
    oa::test::Ref start{};
    int32_t save{};
    oa::test::Ref root_debug{};
    uint8_t prefs_enabled{};
    oa::test::Ref options{};
    uint32_t result{};
    /// Index into typed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TypedCalled : uint8_t { typed_calls_cheats, typed_calls_dispatch };

inline const auto& typed_cases = reference_file.cases<TypedCase, 6>("typed");
inline const auto& typed_calls = reference_file.calls<TypedCalled, 2, 10>("typed");

enum ViewDefaultBuffer : int8_t { view_default_line, view_default_game };

struct ViewDefaultCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    uint8_t game_start{};
    int32_t game_occupied{};
    uint8_t game_status{};
    int32_t game_extra{};
    uint8_t game_extra_status{};
    oa::test::Ref match_ref{};
    /// Index into view_default_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& view_default_cases = reference_file.cases<ViewDefaultCase, 4>("view_default");
inline const auto& view_default_changes = reference_file.changes<2>("view_default");

enum ViewSeatBuffer : int8_t { view_seat_line, view_seat_game };

struct ViewSeatCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_present{};
    uint8_t game_status{};
    uint8_t game_seat{};
    oa::test::Ref match_ref{};
    /// Index into view_seat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& view_seat_cases = reference_file.cases<ViewSeatCase, 9>("view_seat");
inline const auto& view_seat_changes = reference_file.changes<3>("view_seat");

enum WaterBuffer : int8_t { water_line };

struct WaterCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    /// Bit pattern.
    uint64_t frequency{};
    int32_t amplitude{};
    uint8_t enabled{};
    bool frequency_written{};
    uint64_t frequency_after{};
    bool amplitude_written{};
    int32_t amplitude_after{};
    bool enabled_written{};
    uint8_t enabled_after{};
};

inline const auto& water_cases = reference_file.cases<WaterCase, 6>("water");

enum WeightsBuffer : int8_t { weights_line, weights_game };

struct WeightsCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    int32_t game_present{};
    uint8_t game_status{};
    uint8_t game_seat{};
    oa::test::Ref match_ref{};
    /// Index into weights_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WeightsCalled : uint8_t { weights_calls_open_file, weights_calls_log_weights, weights_calls_close_file };

inline const auto& weights_cases = reference_file.cases<WeightsCase, 11>("weights");
inline const auto& weights_calls = reference_file.calls<WeightsCalled, 2, 10>("weights");

enum WordBuffer : int8_t { word_line };

struct WordCase {
    const char* name{};
    oa::test::Ref input{};
    int32_t index{};
    oa::test::Ref fallback{};
    oa::test::Ref line_words[5]{};
    int32_t line_count{};
    oa::test::Ref result{};
};

inline const auto& word_cases = reference_file.cases<WordCase, 6>("word");

// clang-format on

/// Replays the changed bytes on a copy and checks every byte, including untouched fields.
template <class Record, class Case, class Change>
void check_changes(
    Record before, const Record& after, const Case& c, const Change& changes, int buffer
) {
    auto* data = reinterpret_cast<unsigned char*>(&before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        auto change = changes[c.first_change + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < sizeof(Record));
        if (change.offset < sizeof(Record))
            data[change.offset] = change.value;
    }
    OA_CHECK(std::memcmp(&before, &after, sizeof(Record)) == 0);
}

CommandLine parse(const char* text) {
    CommandLine line{};
    console_tokenize_line(line, text);
    return line;
}

CommandLine input(const auto& c) {
    auto line = parse(c.line_count ? c.name : "");
    OA_CHECK(line.tokens.count == c.line_count);
    for (int32_t i = 0; i < c.line_count; ++i) {
        OA_CHECK(c.line_words[i].offset == 511 + line.tokens.words[i]);
    }
    return line;
}

/// Places each word in its fixture buffer for the byte comparison.
TokenRecord fixture_words(const CommandLine& line) {
    TokenRecord record = line.tokens;
    constexpr uint32_t local_text = 0x38001200, outer_text = 0x38001500;
    for (int32_t i = 0; i < record.count; ++i) {
        const char* word = console_get_token(line, i, nullptr);
        record.words[i] = line.caller && record.words[i] > 128
                              ? outer_text + static_cast<uint32_t>(word - line.caller->tokens.text)
                              : local_text + static_cast<uint32_t>(word - line.tokens.text);
    }
    return record;
}

void check_tokens() {
    for (const auto& c : clear_cases) {
        auto line = input(c);
        auto before = line.tokens;
        console_clear_tokens(line);
        check_changes(before, line.tokens, c, clear_changes, clear_line);
    }
    for (const auto& c : end_word_cases) {
        CommandLine line{};
        line.tokens.count = c.line_count;
        line.tokens.words[0] = static_cast<oa_ref32>(c.line_words[0].offset - 511);
        OA_CHECK(
            console_get_token(line, c.index, line.tokens.text + (c.fallback.offset - 512)) ==
            line.tokens.text + (c.result.offset - 512)
        );
    }
    for (const auto& c : word_cases) {
        const auto line = input(c);
        OA_CHECK(
            console_get_token(line, c.index, line.tokens.text + (c.fallback.offset - 512)) ==
            line.tokens.text + (c.result.offset - 512)
        );
    }
    for (const auto& c : integer_cases)
        OA_CHECK(console_get_token_int(input(c), c.index, c.fallback) == c.result);
    for (const auto& c : decimal_cases) {
        const double value =
            console_get_token_float(input(c), c.index, std::bit_cast<float>(c.fallback));
        const double expected =
            std::ldexp(static_cast<double>(c.result_low), (c.result_high & 32767) - 16383 - 63);
        OA_CHECK(value == ((c.result_high & 32768) ? -expected : expected));
    }
    for (const auto& c : split_cases) {
        CommandLine line{};
        line.tokens.count = c.line_count;
        auto before = line.tokens;
        const char* text = &c == split_cases ? "" : c.name;
        console_tokenize_line(
            line, text, c.end.buffer == split_source ? text + c.end.offset : nullptr
        );
        check_changes(before, fixture_words(line), c, split_changes, split_line);
    }
    namespace services = ::oa::ui::services;
    // The shared helper uses a negative sentinel for words that stay in place.
    OA_CHECK(services::token_argument_index("a", 3) == -1);
    OA_CHECK(services::token_argument_index("%3", 3) == -1);
    services::TokenLine no_caller{};
    services::token_line_parse(&no_caller, "%0", nullptr);
    services::token_line_expand_arguments(&no_caller, nullptr);
    OA_CHECK(no_caller.count == 1 && std::string_view(no_caller.tokens[0]) == "%0");
    const auto caller = parse("test xy z");
    services::TokenLine shared_caller{};
    services::token_line_parse(&shared_caller, "test xy z", nullptr);
    for (const auto& c : expand_cases) {
        auto line = input(c);
        const auto before = fixture_words(line);
        console_substitute_percent_args(line, caller);
        check_changes(before, fixture_words(line), c, expand_changes, expand_line);
        services::TokenLine shared{};
        services::token_line_parse(&shared, c.line_count ? c.name : "", nullptr);
        services::token_line_expand_arguments(&shared, &shared_caller);
        OA_CHECK(shared.count == c.line_count);
        for (int32_t i = 0; i < shared.count; ++i)
            OA_CHECK(std::string_view(shared.tokens[i]) == console_get_token(line, i, ""));
    }
    // A smaller pointer array still leaves the caller's next slot untouched.
    for (const auto& c : split_cases) {
        const char* words[3]{};
        char text[128]{};
        const char* source = &c == split_cases ? "" : c.name;
        const auto count = services::split_token_line(
            std::span(words).first<2>(),
            text,
            source,
            c.end.buffer == split_source ? source + c.end.offset : nullptr
        );
        uint32_t total = 0;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            auto change = split_changes[c.first_change + i];
            if (change.offset == 640)
                total = change.value;
        }
        OA_CHECK(count == static_cast<int32_t>(std::min(2u, total)));
        OA_CHECK(words[2] == nullptr);
    }
}

struct Log {
    std::vector<std::string> commands{};
    std::vector<int64_t> values{};
    std::vector<uint32_t> seats{};
    std::vector<uint32_t> flags{};
    std::string text{};
    uint32_t off{};
    int32_t key{};
    int32_t file{};
    bool readable{};
    KingdomsUnit* selected[2]{};
};

Log& log_of(void* context) {
    return *static_cast<Log*>(context);
}

void action(CommandContext& state, const CommandLine& line) {
    auto& log = log_of(state.hooks.context);
    log.commands.emplace_back(console_get_token(line, 0, ""));
    state.game.point_y = 916;
    state.game.point_x = 45;
    state.game.point_z = -12;
}

void other(CommandContext& state, const CommandLine&) {
    log_of(state.hooks.context).commands.emplace_back("fallback");
}

struct Fixture {
    std::unique_ptr<KingdomsGame> storage = std::make_unique<KingdomsGame>();
    KingdomsGame& game = *storage;
    CommandContext state{game};
    Log log{};
    settings::VisualSettings visual{};
    settings::InterfaceSettings interface_options{};
    settings::ExtraGameSettings extra{};
    KingdomsMatchSettings match{};
    CommandBinding rows[12]{};
    CommandHandler handlers[2]{action, other};

    Fixture() {
        state.visual = &visual;
        state.interface_options = &interface_options;
        state.extra = &extra;
        state.match = &match;
        state.table.rows = rows;
        state.table.handlers = handlers;
        auto& h = state.hooks;
        h.context = &log;
        h.film_directory = [](void* p, KingdomsGame&) { log_of(p).flags.push_back(1); };
        h.film_speed = [](void* p, KingdomsGame&) { log_of(p).flags.push_back(2); };
        h.stored_only = [](void* p, const KingdomsGame&) { return log_of(p).off; };
        h.set_stored_only = [](void* p, KingdomsGame&, uint32_t value) { log_of(p).off = value; };
        h.apply = [](void* p, settings::InterfaceSettings& options, int32_t a, int32_t b) {
            log_of(p).values = {options.use_default_alt, a, b};
        };
        h.send_error = [](void* p, settings::ExtraGameSettings& options, int32_t value) {
            options.carried_value = value;
            log_of(p).values.push_back(value);
        };
        h.fault = [](void* p, DebugFault kind, uint32_t size) {
            log_of(p).values = {static_cast<int>(kind), size};
        };
        h.parse_mask = [](void* p, UnitMask& mask, const char* text) -> int32_t {
            log_of(p).text = text;
            for (auto word : mask.word)
                OA_CHECK(word == 0);
            mask.word[0] = 64;
            return 1;
        };
        h.weight = [](void* p, int32_t seat, const UnitMask& mask, float value, int32_t single) {
            auto& l = log_of(p);
            OA_CHECK(mask.word[0] == 64);
            l.seats.push_back(seat);
            l.values.push_back(std::bit_cast<uint32_t>(value));
            l.flags.push_back(single);
        };
        h.limit = [](void* p, int32_t seat, const UnitMask& mask, int32_t value, int32_t single) {
            auto& l = log_of(p);
            OA_CHECK(mask.word[0] == 64);
            l.seats.push_back(seat);
            l.values.push_back(static_cast<uint32_t>(value));
            l.flags.push_back(single);
        };
    }
};

void check_table() {
    Fixture invalid;
    const char* catalog[] = {"Alpha", "Beta"};
    invalid.state.table.names = std::span(catalog).first<1>();
    invalid.state.table.handlers = std::span(invalid.handlers).first<1>();
    oa::test::expect_abort([&] { console_register_command(invalid.state.table, {2, 1, 1}); });
    console_register_command(invalid.state.table, {1, 2, 1});
    oa::test::expect_abort([&] {
        (void)console_dispatch_command(invalid.state, parse("Alpha"), 1);
    });
    for (const auto& c : fallback_cases) {
        CommandTable table{};
        table.fallback = c.callback;
        table.fallback_mask = c.classes;
        console_set_fallback_handler(table, c.handler, c.mask);
        OA_CHECK(table.fallback == c.callback_after);
        OA_CHECK(table.fallback_mask == c.classes_after);
    }
    for (const auto& c : bind_cases) {
        Fixture f;
        const char* names[] = {"Alpha", c.name};
        auto& table = f.state.table;
        table.names = names;
        f.rows[0] = {
            1, static_cast<uint32_t>(c.rows_handler.offset), static_cast<uint32_t>(c.rows_mask)
        };
        table.count = 1;
        console_register_command(
            table, {2, static_cast<uint32_t>(c.handler), static_cast<uint32_t>(c.mask)}
        );
        const auto& call = bind_calls[c.first_call + 1];
        const bool inserted = call.called == bind_calls_insert;
        const size_t pos = inserted ? static_cast<size_t>(call.arguments[0].offset) / 12 : 0;
        OA_CHECK(table.count == (inserted ? 2u : 1u));
        OA_CHECK(f.rows[pos].name == (inserted ? 2u : 1u));
        if (inserted)
            OA_CHECK(
                f.rows[1 - pos].name == 1 && f.rows[1 - pos].handler == 15 &&
                f.rows[1 - pos].mask == 19
            );
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = bind_changes[c.first_change + i];
            OA_CHECK(change.offset / 12 == pos);
            OA_CHECK(reinterpret_cast<const unsigned char*>(f.rows)[change.offset] == change.value);
        }
    }
    for (const auto& c : register_list_cases) {
        Fixture f;
        const char* names[] = {"Alpha", "Beta"};
        auto& table = f.state.table;
        table.names = names;
        const CommandBinding list[] = {
            {c.rows_first.offset ? 1u : 0u,
             static_cast<uint32_t>(c.rows_start),
             static_cast<uint32_t>(c.rows_left)},
            {2, static_cast<uint32_t>(c.rows_finish), static_cast<uint32_t>(c.rows_right)},
            {},
            {1, 6, 22}
        };
        console_register_command_list(table, list);
        OA_CHECK(table.count == c.call_count);
        for (size_t i = 0; i < c.call_count; ++i) {
            const auto& call = register_list_calls[c.first_call + i];
            OA_CHECK(call.arguments[0].offset == (f.rows[i].name == 1 ? 48 : 54));
            OA_CHECK(f.rows[i].handler == call.arguments[1].offset);
            OA_CHECK(f.rows[i].mask == call.arguments[2].offset);
        }
    }
    for (const auto& c : dispatch_cases) {
        Fixture f;
        const char* names[] = {"Alpha"};
        auto& table = f.state.table;
        table.names = names;
        console_register_command(table, {1, 1, static_cast<uint32_t>(c.rows_mask)});
        console_set_fallback_handler(table, 2, c.classes);
        OA_CHECK(console_dispatch_command(f.state, input(c), c.mask) == c.result);
        std::vector<std::string> expected;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto type = dispatch_calls[c.first_call + i].called;
            if (type == dispatch_calls_action)
                expected.emplace_back(std::string(c.name).substr(0, std::string(c.name).find(' ')));
            if (type == dispatch_calls_other)
                expected.emplace_back("fallback");
        }
        OA_CHECK(f.log.commands == expected);
    }
}

void check_scripts() {
    for (const auto& c : script_cases) {
        Fixture f;
        const char* names[] = {"abc", "next", "/a", "test", "%2"};
        auto& table = f.state.table;
        table.names = names;
        const auto caller = parse("test abc");
        const auto text = std::string_view(c.name, c.length);
        const bool multi = text.starts_with("%0");
        console_register_command(table, {1, 1, multi ? 2u : 1u});
        console_register_command(table, {2, 1, 2});
        console_register_command(table, {3, 1, 1});
        console_register_command(table, {4, 1, 1});
        console_register_command(table, {5, 1, 8});
        console_set_fallback_handler(table, 2, 8);
        OA_CHECK(console_exec_script(f.state, text, caller, c.mask) == c.result);
        OA_CHECK(f.log.commands.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count && i < f.log.commands.size(); ++i) {
            const auto& call = script_calls[c.first_call + i];
            const auto& name = f.log.commands[i];
            const auto found = std::find(std::begin(names), std::end(names), name);
            OA_CHECK(found != std::end(names));
            for (size_t j = 0; j < table.count; ++j)
                if (name == names[f.rows[j].name - 1])
                    OA_CHECK(f.rows[j].mask == call.result.offset);
        }
    }
    for (const auto& c : history_cases) {
        Fixture f;
        f.state.developer = c.prefs_enabled;
        f.state.hooks.cheats = [](void*, const KingdomsMatchSettings&) -> uint8_t { return 0; };
        const char* names[] = {"echo", "DebugRepeatLast"};
        f.state.table.names = names;
        console_register_command(f.state.table, {1, 1, 5});
        console_register_command(f.state.table, {2, 1, 5});
        std::memcpy(f.state.previous, "last", 5);
        OA_CHECK(console_exec_typed_line(f.state, c.name, c.save) == c.result);
        std::string_view saved = "last";
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = history_calls[c.first_call + i];
            if (call.called == history_calls_save_text) {
                OA_CHECK(call.arguments[1].buffer == history_source);
                saved = std::string_view(c.name).substr(0, call.arguments[2].offset - 1);
            }
        }
        OA_CHECK(saved == f.state.previous);
    }
    for (const auto& c : typed_cases) {
        Fixture f;
        f.state.developer = c.prefs_enabled;
        f.state.hooks.cheats = [](void* p, const KingdomsMatchSettings&) -> uint8_t {
            return static_cast<uint8_t>(log_of(p).key);
        };
        const char* names[] = {"echo", "other", "last", "DebugRepeatLast"};
        f.state.table.names = names;
        for (uint32_t i = 1; i <= 4; ++i)
            console_register_command(f.state.table, {i, 1, 5});
        std::memcpy(f.state.previous, "last", 5);
        const auto* text = c.start.buffer == typed_source ? c.name : nullptr;
        if (c.call_count)
            f.log.key = static_cast<int32_t>(typed_calls[c.first_call].result.offset);
        OA_CHECK(console_exec_typed_line(f.state, text, c.save) == c.result);
        OA_CHECK(f.log.commands.size() == (c.call_count ? 1u : 0u));
        if (!c.call_count)
            continue;
        const auto mask = typed_calls[c.first_call + 1].arguments[1].offset;
        for (uint32_t bit : {1u, 2u, 4u, 8u, 16u, 32u}) {
            for (auto& row : f.rows)
                row.mask = bit;
            OA_CHECK(console_exec_typed_line(f.state, text, c.save) == (mask & bit));
        }
    }
}

template <typename Case, typename Call>
void check_include(const Case& c, const Call& calls, CommandHandler routine) {
    Fixture f;
    f.game.point_x = c.game_x;
    f.game.point_z = c.game_z;
    f.game.point_y = c.game_y;
    auto& h = f.state.hooks;
    f.log.file = static_cast<int32_t>(calls[c.first_call].result.offset);
    f.log.readable = c.call_count > 1 && calls[c.first_call + 1].result.buffer >= 0;
    h.open = [](void* p, const char* path) -> oa_ref32 {
        auto& l = log_of(p);
        l.text = path;
        l.values.push_back(1);
        return l.file;
    };
    h.read = [](void* p, const char* path, oa_ref32 file) -> std::string_view {
        auto& l = log_of(p);
        OA_CHECK(l.text == path);
        l.values.push_back(file);
        return l.readable ? "test" : "";
    };
    h.close = [](void* p, oa_ref32 file) { log_of(p).values.push_back(file); };
    const char* names[] = {"test"};
    f.state.table.names = names;
    console_register_command(f.state.table, {1, 1, 0x80000000u});
    routine(f.state, input(c));
    OA_CHECK(f.log.text == "debugdat\\foo.txt");
    OA_CHECK(f.log.values.size() == (f.log.file ? 3u : 1u));
    if (f.log.file) {
        OA_CHECK(f.log.values[1] == calls[c.first_call + 1].arguments[1].offset);
        OA_CHECK(f.log.values[2] == calls[c.first_call + c.call_count - 1].arguments[0].offset);
    }
    OA_CHECK(f.log.commands.size() == (f.log.readable ? 1u : 0u));
    OA_CHECK(
        f.game.point_x == c.game_x && f.game.point_y == c.game_y && f.game.point_z == c.game_z
    );
}

/// The full sequence includes the wildcard comparisons. The other sequence
/// checks the effects when the game resolves the pattern itself.
struct PlacementTrace {
    std::span<const VisitsCall> visits;
    std::span<const PlacementCall> effects;
    std::span<const KingdomsUnitDef> defs;
    const CommandLine& line;
    std::string_view pattern;
    float storage{};

    VisitsCall next(VisitsCalled kind) {
        OA_CHECK(!visits.empty());
        if (visits.empty())
            return {};
        const auto call = visits.front();
        visits = visits.subspan(1);
        OA_CHECK(call.called == kind);
        if (call.called != kind)
            return {};
        if (kind != visits_calls_match) {
            OA_CHECK(!effects.empty());
            if (effects.empty())
                return call;
            const auto& effect = effects.front();
            effects = effects.subspan(1);
            OA_CHECK(
                (kind == visits_calls_height && effect.called == placement_calls_height) ||
                (kind == visits_calls_place && effect.called == placement_calls_place) ||
                (kind == visits_calls_open_file && effect.called == placement_calls_open_file)
            );
            OA_CHECK(effect.argument_count == call.argument_count);
            for (uint8_t i = 0; i < effect.argument_count; ++i) {
                OA_CHECK(effect.arguments[i].buffer == call.arguments[i].buffer);
                OA_CHECK(effect.arguments[i].offset == call.arguments[i].offset);
            }
            OA_CHECK(effect.result.offset == call.result.offset);
        }
        return call;
    }
};

void check_placement() {
    static_assert(
        oa::test::row_count<decltype(visits_cases)> ==
        oa::test::row_count<decltype(placement_cases)>
    );
    for (size_t index = 0; index < std::size(placement_cases); ++index) {
        const auto& c = placement_cases[index];
        const auto& v = visits_cases[index];
        OA_CHECK(std::string_view(v.name) == c.name);
        const auto line = input(c);
        Fixture f;
        KingdomsUnitDef defs[4]{};
        PlacementTrace trace{
            std::span(visits_calls).subspan(v.first_call, v.call_count),
            std::span(placement_calls).subspan(c.first_call, c.call_count),
            defs,
            line,
            std::string_view(c.name).substr(0, std::string_view(c.name).find(' '))
        };
        for (int i = 1; i < 4; ++i) {
            std::memcpy(defs[i].unitname, "abc", 4);
            defs[i].trait_flags = OA_KINGDOMS_TRAIT_ACCEPTED;
            defs[i].total_allowed = 0xffffffffu;
            defs[i].mogrium_storage = 1;
        }
        defs[1].extent_max_x = c.defs_right;
        defs[2].extent_min_x = c.defs_left;
        defs[2].extent_max_x = c.defs_tail;
        defs[3].extent_min_x = c.defs_third;
        f.game.point_x = c.game_x;
        f.game.point_z = c.game_z;
        f.game.point_y = c.game_y;
        f.game.screen_div_x = c.game_edge;
        f.game.unit_def_count = c.game_count;
        sim::core::units::UnitEnv env{};
        env.game = &f.game;
        env.defs = defs;
        env.def_count = 4;
        // Give only the requested seat a slot for each matching definition.
        KingdomsUnit slots[4]{};
        KingdomsPlayerPool pool{};
        sim::combat::ShotEnv shots{};
        sim::visibility::SightHooks sight{};
        uint32_t draw = 1, seed = 1, grid = 0;
        if (trace.effects.front().called == placement_calls_height) {
            const auto owner = static_cast<uint8_t>(trace.effects[1].arguments[0].offset);
            auto& seat = f.game.players[owner];
            f.game.units_per_player = 3;
            seat.units_begin = 1;
            seat.units_end = 3;
            seat.units_live = 1;
            seat.float_object = 1;
            for (uint16_t slot = 1; slot <= 3; ++slot) {
                slots[slot].seat = owner + 1u;
                slots[slot].seat_byte = owner;
                slots[slot].slot_index = slot;
            }
            env.units = slots;
            env.unit_count = 4;
            env.pools = &pool;
            env.pool_count = 1;
            env.slot_seed = &seed;
            env.draw_state = &draw;
            env.sight = &sight;
            env.shots = &shots;
            shots.definitions.items = defs;
            shots.definitions.count = 4;
            shots.calls.run_script = [](void*,
                                        oa::kingdoms::oa_ref32 script,
                                        const char*,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t) { OA_CHECK(script == 0); };
            env.calls.clear_weapon_words = [](void*, KingdomsUnit&, int32_t) {};
            env.calls.ready_weapon_slot = env.calls.clear_weapon_words;
            env.calls.assign_squad = env.calls.clear_weapon_words;
            env.calls.bind_script = [](void*, KingdomsUnit&) {};
            env.calls.send_unit_spawn = [](void*, KingdomsUnit&) {};
            env.calls.mission_placed = [](void*, KingdomsGame&, KingdomsUnit&) {};
            env.calls.send_build_complete = [](void*, KingdomsUnit&, KingdomsUnit&) {};
            env.footprint.context = &grid;
            env.footprint.grid_link = [](void* p, KingdomsUnit&) {
                return static_cast<uint32_t*>(p);
            };
            env.footprint.note_motion_tick = [](void*, oa::kingdoms::oa_ref32, uint32_t) {};
            env.footprint.retarget_grid_link = [](void*, KingdomsUnit&, uint32_t) {};
            env.footprint.stamp_class_grids = [](void*, KingdomsUnit&) {};
        }
        f.state.units = &env;
        env.calls.context = &trace;
        env.calls.notify_placed = [](void* p, KingdomsUnit& unit) {
            auto& log = *static_cast<PlacementTrace*>(p);
            const auto call = log.next(visits_calls_place);
            OA_CHECK(unit.seat_byte == static_cast<uint8_t>(call.arguments[0].offset));
            OA_CHECK(unit.type_index == call.arguments[1].offset);
            if (call.arguments[2].buffer == -1)
                OA_CHECK(static_cast<uint32_t>(unit.pos_x) == call.arguments[2].offset);
            OA_CHECK(unit.pos_y == call.arguments[3].offset);
            OA_CHECK(unit.pos_z == call.arguments[4].offset);
            OA_CHECK((unit.build_remaining == 0) == (call.arguments[5].offset != 0));
            constexpr uint32_t low_flags = 3;
            OA_CHECK((unit.flags & low_flags) == call.arguments[6].offset);
            log.storage += static_cast<float>(call.arguments[9].offset);
        };
        f.state.hooks.context = &trace;
        f.state.hooks.matches = [](void* p, const char* name, const char* pattern) -> int32_t {
            auto& log = *static_cast<PlacementTrace*>(p);
            const auto call = log.next(visits_calls_match);
            const auto names = std::as_bytes(log.defs);
            const auto tokens = std::as_bytes(std::span(&log.line.tokens, 1));
            OA_CHECK(call.arguments[0].buffer == visits_defs);
            OA_CHECK(call.arguments[1].buffer == visits_line);
            OA_CHECK(static_cast<const void*>(name) == names.data() + call.arguments[0].offset);
            OA_CHECK(static_cast<const void*>(pattern) == tokens.data() + call.arguments[1].offset);
            OA_CHECK(std::string_view(name) == "abc");
            OA_CHECK(std::string_view(pattern) == log.pattern);
            return static_cast<int32_t>(call.result.offset);
        };
        f.state.hooks.open = [](void* p, const char* path) -> oa_ref32 {
            auto& log = *static_cast<PlacementTrace*>(p);
            const auto call = log.next(visits_calls_open_file);
            OA_CHECK(
                std::string_view(path) ==
                (log.pattern == "abc" ? "debugdat\\abc.txt" : "debugdat\\foo.txt")
            );
            return static_cast<oa_ref32>(call.result.offset);
        };
        f.state.heights.context = &trace;
        f.state.heights.footprint_height =
            [](void* p, const KingdomsUnitDef* def, uint32_t origin) -> uint8_t {
            auto& log = *static_cast<PlacementTrace*>(p);
            const auto call = log.next(visits_calls_height);
            OA_CHECK(call.arguments[0].buffer == visits_defs);
            OA_CHECK(
                static_cast<const void*>(def) ==
                std::as_bytes(log.defs).data() + call.arguments[0].offset
            );
            OA_CHECK(origin == call.arguments[1].offset);
            return static_cast<uint8_t>(call.result.offset);
        };
        console_spawn_or_run_debugdat(f.state, line);
        OA_CHECK(trace.visits.empty() && trace.effects.empty());
        OA_CHECK(pool.level == trace.storage);
        OA_CHECK(
            f.game.point_x == c.game_x && f.game.point_z == c.game_z && f.game.point_y == c.game_y
        );
    }
}

void check_display() {
    for (const auto& c : target_cases) {
        Fixture f;
        f.state.render_target = std::bit_cast<float>(c.target);
        console_set_render_target(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.render_target) ==
            (c.target_written ? c.target_after : c.target)
        );
    }
    for (const auto& c : minimum_cases) {
        Fixture f;
        f.state.render_min = std::bit_cast<float>(c.minimum);
        console_set_render_min(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.render_min) ==
            (c.minimum_written ? c.minimum_after : c.minimum)
        );
    }
    for (const auto& c : interval_cases) {
        Fixture f;
        f.state.frame_interval = std::bit_cast<float>(c.interval);
        console_set_max_fps(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.frame_interval) ==
            (c.interval_written ? c.interval_after : c.interval)
        );
    }
    for (const auto& c : multiplier_cases) {
        Fixture f;
        f.state.vet_mul = std::bit_cast<float>(c.multiplier);
        console_set_vet_mul(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.vet_mul) ==
            (c.multiplier_written ? c.multiplier_after : c.multiplier)
        );
    }
    for (const auto& c : share_limit_cases) {
        Fixture f;
        f.state.share_limit = std::bit_cast<float>(c.share_limit);
        console_set_share_mana_limit(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.share_limit) ==
            (c.share_limit_written ? c.share_limit_after : c.share_limit)
        );
    }
    for (const auto& c : share_pct_cases) {
        Fixture f;
        f.state.share_pct = std::bit_cast<float>(c.share_pct);
        console_set_share_mana_pct(f.state, input(c));
        OA_CHECK(
            std::bit_cast<uint32_t>(f.state.share_pct) ==
            (c.share_pct_written ? c.share_pct_after : c.share_pct)
        );
    }
    for (const auto& c : maximum_cases) {
        Fixture f;
        f.state.vet_max = c.maximum;
        console_set_vet_max(f.state, input(c));
        OA_CHECK(f.state.vet_max == (c.maximum_written ? c.maximum_after : c.maximum));
    }
    for (const auto& c : water_cases) {
        Fixture f;
        f.state.water = c.enabled;
        f.state.amplitude = c.amplitude;
        f.state.frequency = std::bit_cast<double>(c.frequency);
        console_set_wacky_water(f.state, input(c));
        OA_CHECK(f.state.water == (c.enabled_written ? c.enabled_after : c.enabled));
        OA_CHECK(f.state.amplitude == (c.amplitude_written ? c.amplitude_after : c.amplitude));
        OA_CHECK(
            std::bit_cast<uint64_t>(f.state.frequency) ==
            (c.frequency_written ? c.frequency_after : c.frequency)
        );
    }
    for (const auto& c : contour_cases) {
        Fixture f;
        f.state.contour_first = c.first;
        f.state.contour_second = c.second;
        console_set_contour(f.state, input(c));
        OA_CHECK(
            f.state.contour_first == (c.first_written ? c.first_after : c.first) &&
            f.state.contour_second == (c.second_written ? c.second_after : c.second)
        );
    }
    for (const auto& c : lock_step_cases) {
        Fixture f;
        f.state.locked = c.locked;
        f.state.step = c.step;
        console_set_lock_updates(f.state, input(c));
        OA_CHECK(f.state.locked == (c.locked_written ? c.locked_after : c.locked));
        OA_CHECK(f.state.step == (c.step_written ? c.step_after : c.step));
    }
    for (const auto& c : kenny_cases) {
        Fixture f;
        f.visual.unit_redraw_pct = c.prefs_level;
        const auto before = f.visual;
        console_set_kenny(f.state, input(c));
        check_changes(before, f.visual, c, kenny_changes, kenny_prefs);
    }
    for (const auto& c : alt_cases) {
        Fixture f;
        f.interface_options.use_default_alt = c.prefs_flag;
        const auto before = f.interface_options;
        console_set_switch_alt(f.state, input(c));
        check_changes(before, f.interface_options, c, alt_changes, alt_prefs);
        const auto& call = alt_calls[c.first_call];
        OA_CHECK(
            f.log.values.size() == 3 && f.log.values[0] == f.interface_options.use_default_alt &&
            f.log.values[1] == call.arguments[1].offset &&
            f.log.values[2] == call.arguments[2].offset
        );
    }
    for (const auto& c : scroll_value_cases) {
        Fixture f;
        const auto before = f.interface_options;
        console_set_scroll_speed(f.state, input(c));
        check_changes(before, f.interface_options, c, scroll_value_changes, scroll_value_prefs);
    }
    for (const auto& c : error_rate_cases) {
        Fixture f;
        console_send_error(f.state, input(c));
        OA_CHECK(f.log.values.size() == c.call_count);
        if (c.call_count)
            OA_CHECK(f.extra.carried_value == error_rate_calls[c.first_call].arguments[1].offset);
    }
    for (const auto& c : debug_cases) {
        Fixture f;
        f.state.developer = c.prefs_developer;
        f.state.breaks = c.prefs_breaks;
        console_debug_break(f.state, input(c));
        OA_CHECK(f.log.values.empty());
    }
    for (const auto& c : fault_cases) {
        Fixture f;
        f.state.developer = c.prefs_developer;
        f.state.breaks = c.prefs_breaks;
        console_debug_break(f.state, input(c));
        OA_CHECK(
            fault_calls[c.first_call + c.call_count - 1].called == fault_calls_trap &&
            f.log.values.size() == 2 &&
            f.log.values[0] == static_cast<int>(DebugFault::breakpoint) && f.log.values[1] == 0
        );
    }
    // Both memory diagnostics keep requesting blocks. Check the first request at the hook.
    const auto check_request = [](const char* text, DebugFault kind) {
        Fixture f;
        f.state.developer = 1;
        f.state.breaks = 1;
        console_debug_break(f.state, parse(text));
        OA_CHECK(
            f.log.values.size() == 2 && f.log.values[0] == static_cast<int>(kind) &&
            f.log.values[1] == 33554432
        );
    };
    check_request("break 1", DebugFault::allocation);
    check_request("break 2", DebugFault::named_allocation);
}

struct ChatTrace {
    std::span<const ChatLineCall> calls;
    std::string_view text;
    const KingdomsGame& expected;
    const KingdomsGame& game;

    ChatLineCall next(ChatLineCalled kind) {
        OA_CHECK(std::memcmp(&game, &expected, sizeof(game)) == 0);
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }
};

void check_chat() {
    namespace sound = oa::kingdoms::audio::sound;
    namespace battle = oa::kingdoms::ui::hud;
    for (const auto& c : clear_chat_cases) {
        Fixture f;
        std::memset(static_cast<void*>(&f.game), 0xa5, sizeof(f.game));
        f.game.ring_write = c.game_write;
        f.game.ring_read = c.game_read;
        const auto before = std::make_unique<KingdomsGame>(f.game);
        clear_message_ring(f.game);
        check_changes(*before, f.game, c, clear_chat_changes, clear_chat_game);
    }
    for (const auto& c : chat_line_cases) {
        Fixture f;
        auto& game = f.game;
        std::memset(static_cast<void*>(&game), 0xa5, sizeof(game));
        game.ring_write = c.game_write;
        game.ring_read = c.game_read;
        game.local_seat = c.game_local;
        game.sim_tick = c.game_tick;
        game.match_phase = c.game_phase;
        f.interface_options.max_text_lines = c.options_lines;
        auto expected = std::make_unique<KingdomsGame>(game);
        for (const auto& change :
             std::span(chat_line_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == chat_line_game && change.offset < sizeof(game));
            reinterpret_cast<unsigned char*>(expected.get())[change.offset] = change.value;
        }
        auto calls = std::span(chat_line_calls).subspan(c.first_call, c.call_count);
        const char* text = c.source_first ? c.name : "";
        if (!calls.empty()) {
            const auto& copy = calls.front();
            OA_CHECK(copy.called == chat_line_calls_copy);
            OA_CHECK(copy.arguments[0].buffer == chat_line_game);
            OA_CHECK(
                copy.arguments[1].buffer == c.text.buffer &&
                copy.arguments[1].offset == c.text.offset
            );
            OA_CHECK(copy.arguments[2].offset == 298);
            OA_CHECK(
                static_cast<const void*>(game.messages[c.game_write].text) ==
                std::as_bytes(std::span(&game, 1)).data() + copy.arguments[0].offset
            );
            calls = calls.subspan(1);
        }
        ChatTrace trace{calls, text, *expected, game};
        sound::SoundGate gate{1, 1};
        sound::PlaybackState playback_state{};
        sound::PlaybackHooks audio_hooks{};
        audio_hooks.context = &trace;
        audio_hooks.find_sound = [](void*, const char* name) -> int32_t {
            OA_CHECK(std::string_view(name) == "MessageArrived");
            return 0;
        };
        audio_hooks.play_sample =
            [](
                void* p, uint32_t sample, int32_t volume, int32_t priority, int32_t, uint8_t repeat
            ) -> int32_t {
            auto& log = *static_cast<ChatTrace*>(p);
            const auto call = log.next(chat_line_calls_sound);
            OA_CHECK(sample == log.game.sound_handle[0]);
            OA_CHECK(
                priority == call.arguments[1].offset && repeat == call.arguments[2].offset &&
                volume == call.arguments[3].offset
            );
            return 1;
        };
        const sound::SoundPlayback playback{
            game, f.match, gate, playback_state, {}, {}, nullptr, nullptr, audio_hooks
        };
        f.state.playback = &playback;
        battle::Desktop desktop{game};
        f.state.desktop = &desktop;
        auto& hooks = desktop.hooks;
        hooks.context = &trace;
        hooks.gui_lock = [](void* p) {
            return static_cast<oa_ref32>(
                static_cast<ChatTrace*>(p)->next(chat_line_calls_lock).result.offset
            );
        };
        hooks.enter = [](void* p, oa_ref32 lock) {
            OA_CHECK(
                static_cast<ChatTrace*>(p)->next(chat_line_calls_enter).arguments[0].offset == lock
            );
        };
        hooks.find_panel = [](void* p, const char* name, const char* kind) {
            OA_CHECK(std::string_view(name) == "BattleMenu" && std::string_view(kind) == "Panel");
            const auto call = static_cast<ChatTrace*>(p)->next(chat_line_calls_find);
            return battle::DesktopPanel{static_cast<oa_ref32>(call.result.offset), false};
        };
        f.state.hooks.context = &trace;
        f.state.hooks.present_chat = [](void* p, oa_ref32 panel, const char* line, int32_t sender) {
            auto& log = *static_cast<ChatTrace*>(p);
            const auto call = log.next(chat_line_calls_present);
            OA_CHECK(panel == call.arguments[0].offset && sender == call.arguments[2].offset);
            OA_CHECK(call.arguments[1].buffer == chat_line_source && call.arguments[1].offset == 0);
            OA_CHECK(line == log.text.data() && line == log.text);
        };
        hooks.leave = [](void* p, oa_ref32 lock) {
            OA_CHECK(
                static_cast<ChatTrace*>(p)->next(chat_line_calls_leave).arguments[0].offset == lock
            );
        };
        net_handle_chat(
            f.state,
            c.text.buffer == chat_line_source ? text : nullptr,
            c.channel,
            c.extra,
            c.sender
        );
        OA_CHECK(trace.calls.empty());
        OA_CHECK(std::memcmp(expected.get(), &game, sizeof(game)) == 0);
    }
}

void check_notice(const KingdomsGame& game, const auto& c, const auto& calls) {
    OA_CHECK(game.ring_write == c.call_count);
    if (c.call_count) {
        const auto& call = calls[c.first_call];
        const auto& message = game.messages[0];
        OA_CHECK(message.tag == call.arguments[1].offset);
        OA_CHECK(message.code == call.arguments[2].offset);
        OA_CHECK(message.seat == call.arguments[3].offset);
    }
}

void check_switches() {
    for (const auto& c : stats_cases) {
        Fixture f;
        f.interface_options.max_text_lines = 5;
        f.game.match_phase = 3;
        f.state.stats = c.enabled;
        console_set_stats(f.state, input(c));
        OA_CHECK(f.state.stats == (c.enabled_written ? c.enabled_after : c.enabled));
        check_notice(f.game, c, stats_calls);
        if (c.call_count)
            OA_CHECK(
                std::string_view(f.game.messages[0].text) ==
                "Unknown argument.  Try \"on\" or \"off\""
            );
    }
    for (const auto& c : color_key_cases) {
        Fixture f;
        f.interface_options.max_text_lines = 5;
        f.game.match_phase = 3;
        f.state.no_color_key = c.enabled;
        console_set_no_unit_color_key(f.state, input(c));
        OA_CHECK(f.state.no_color_key == (c.enabled_written ? c.enabled_after : c.enabled));
        check_notice(f.game, c, color_key_calls);
    }
    for (const auto& c : compression_cases) {
        Fixture f;
        f.interface_options.max_text_lines = 5;
        f.game.match_phase = 3;
        f.game.send_enable = c.game_flags;
        f.log.off = c.game_off;
        console_toggle_compression(f.state, input(c));
        check_notice(f.game, c, compression_calls);
        if (c.change_count)
            OA_CHECK(f.log.off == compression_changes[c.first_change].value);
        else
            OA_CHECK(f.log.off == static_cast<uint32_t>(c.game_off));
        if (c.call_count) {
            constexpr std::string_view messages[]{
                "Ok.  Outgoing packet compression turned OFF",
                "Ok.  Outgoing packet compression turned ON"
            };
            OA_CHECK(messages[c.first_call] == f.game.messages[0].text);
        }
    }
}

void set_seat(KingdomsGame& game, const auto& c) {
    auto& p = game.players[9];
    p.occupied = c.game_present;
    p.status = c.game_status;
    p.index = c.game_seat;
}

void check_match() {
    for (const auto& c : edge_cases) {
        Fixture f;
        f.game.map_pixels_x = c.game_width;
        f.game.map_pixels_y = c.game_height;
        const auto before = f.game;
        console_set_edge(f.state, input(c));
        check_changes(before, f.game, c, edge_changes, edge_game);
    }
    for (const auto& c : move_cases) {
        Fixture f;
        f.game.point_x = c.game_x;
        f.game.point_y = c.game_y;
        const auto before = f.game;
        console_move_point(f.state, input(c));
        check_changes(before, f.game, c, move_changes, move_game);
    }
    for (const auto& c : profile_cases) {
        Fixture f;
        auto& timer = f.game.phase_timer;
        timer.phase_marks = c.game_marks;
        timer.sample_count = c.game_samples;
        timer.sample_index = c.game_index;
        const auto before = f.game;
        console_set_profile(f.state, input(c));
        check_changes(before, f.game, c, profile_changes, profile_game);
    }
    for (const auto& c : ignore_cases) {
        Fixture f;
        console_toggle_profile_ignore(f.state, input(c));
        check_changes(KingdomsGame{}, f.game, c, ignore_changes, ignore_game);
    }
    for (const auto& c : view_default_cases) {
        Fixture f;
        f.game.periodic_seat = c.game_start;
        f.game.players[0].occupied = c.game_occupied;
        f.game.players[0].status = c.game_status;
        f.game.players[10].occupied = c.game_extra;
        f.game.players[10].status = c.game_extra_status;
        const auto before = f.game;
        console_set_view_seat(f.state, input(c));
        check_changes(before, f.game, c, view_default_changes, view_default_game);
    }
    for (const auto& c : view_seat_cases) {
        Fixture f;
        set_seat(f.game, c);
        const auto before = f.game;
        console_set_view_seat(f.state, input(c));
        check_changes(before, f.game, c, view_seat_changes, view_seat_game);
    }
    for (const auto& c : directory_cases) {
        Fixture f;
        console_set_film_directory(f.state, input(c));
        auto expected = c;
        if (c.change_count) {
            const auto flag = directory_changes[c.first_change + --expected.change_count];
            OA_CHECK(f.log.flags.size() == 1 && f.log.flags[0] == flag.value);
        } else
            OA_CHECK(f.log.flags.empty());
        check_changes(KingdomsGame{}, f.game, expected, directory_changes, directory_game);
    }
    for (const auto& c : speed_cases) {
        Fixture f;
        console_set_film_speed(f.state, input(c));
        auto expected = c;
        if (c.change_count) {
            const auto flag = speed_changes[c.first_change + --expected.change_count];
            OA_CHECK(f.log.flags.size() == flag.value && f.log.flags[0] == 2);
        } else
            OA_CHECK(f.log.flags.empty());
        check_changes(KingdomsGame{}, f.game, expected, speed_changes, speed_game);
    }
    for (const auto& c : give_cases) {
        Fixture f;
        set_seat(f.game, c);
        KingdomsPlayerPool pools[10]{};
        f.state.pools = pools;
        f.game.players[0].float_object = 1;
        f.game.players[9].float_object = 10;
        pools[0].level = 5;
        pools[9].cap = 10;
        f.state.sharing.context = &f.log;
        f.state.sharing.net_send_shared_resource =
            [](void* p, uint8_t from, uint8_t to, float value, uint8_t) {
                log_of(p).values = {from, to, std::bit_cast<uint32_t>(value)};
            };
        console_give_mana(f.state, input(c));
        if (c.call_count) {
            const auto& call = give_calls[c.first_call];
            OA_CHECK(call.arguments[0].offset == offsetof(KingdomsGame, players[0]));
            OA_CHECK(call.arguments[1].offset == offsetof(KingdomsGame, players[9]));
            const auto bits = call.arguments[2].offset;
            OA_CHECK(std::bit_cast<uint32_t>(float(pools[0].requested)) == bits);
            if (c.game_status == 3)
                OA_CHECK(f.log.values.size() == 3 && f.log.values[2] == bits);
            else
                OA_CHECK(std::bit_cast<uint32_t>(float(pools[9].level)) == bits);
        } else
            OA_CHECK(pools[0].requested == 0);
    }
}

void check_ai(const auto& c, const auto& calls, CommandHandler routine) {
    Fixture f;
    // A profile can start with a directive before it selects a plan.
    if constexpr (requires { c.enabled; })
        f.state.plan_matches = c.enabled;
    auto* seats = f.game.players;
    seats[0].occupied = c.game_start;
    seats[0].squad_group = c.game_squad;
    seats[0].status = c.game_kind;
    seats[1].occupied = c.game_middle;
    seats[1].squad_group = c.game_middle_group;
    seats[1].status = c.game_middle_kind;
    seats[9].occupied = c.game_last;
    seats[9].squad_group = c.game_last_group;
    seats[9].status = c.game_last_kind;
    seats[10].occupied = 1;
    seats[10].squad_group = 42;
    seats[10].status = 2;
    const auto line = input(c);
    routine(f.state, line);
    if (!c.call_count) {
        OA_CHECK(f.log.text.empty() && f.log.seats.empty());
        return;
    }
    OA_CHECK(f.log.text == line.tokens.text + (calls[c.first_call].arguments[1].offset - 512));
    OA_CHECK(f.log.seats.size() + 1 == c.call_count);
    for (size_t i = 0; i < f.log.seats.size() && i + 1 < c.call_count; ++i) {
        const auto& call = calls[c.first_call + 1 + i];
        OA_CHECK(f.log.seats[i] == call.arguments[0].offset);
        OA_CHECK(f.log.values[i] == call.arguments[2].offset);
        OA_CHECK(f.log.flags[i] == call.arguments[3].offset);
    }
}

void check_names() {
    static_assert(
        oa::test::row_count<decltype(name_unit_cases)> ==
        oa::test::row_count<decltype(announcements_cases)>
    );
    for (size_t index = 0; index < std::size(name_unit_cases); ++index) {
        const auto& c = name_unit_cases[index];
        const auto& a = announcements_cases[index];
        OA_CHECK(std::string_view(c.name) == a.name);
        Fixture f;
        KingdomsUnit units[2]{};
        records::GivenName names[2]{};
        records::RecordSession session{f.game};
        f.game.send_enable = 1;
        auto& sender = f.game.players[0];
        sender.occupied = 1;
        sender.status = 1;
        sender.directplay_id = a.seat_id;
        auto& recipient = f.game.players[1];
        recipient.occupied = 1;
        recipient.status = 3;
        recipient.directplay_id = 101;

        struct Delivery {
            uint32_t from;
            uint32_t to;
            std::vector<uint8_t> bytes;
        };

        std::vector<Delivery> sent;
        session.relay = true;
        session.hooks.context = &sent;
        session.hooks.directed =
            [](void* p, uint32_t from, uint32_t to, std::span<const uint8_t> bytes) {
                static_cast<std::vector<Delivery>*>(p)->push_back(
                    {from, to, {bytes.begin(), bytes.end()}}
                );
                return 1u;
            };
        f.state.session = &session;
        f.state.names = names;
        units[0].slot_index = a.selected_first;
        units[1].slot_index = a.selected_second;
        for (uint16_t i = 0; i < 2; ++i) {
            units[i].seat = 1;
            f.log.selected[i] = &units[i];
        }
        f.state.hooks.selected = [](void* p) -> std::span<KingdomsUnit* const> {
            return log_of(p).selected;
        };
        console_name_unit(f.state, input(c));
        std::array<char, 64> stored{};
        for (uint32_t change = 0; change < a.change_count; ++change) {
            const auto& byte = announcements_changes[a.first_change + change];
            OA_CHECK(byte.buffer == announcements_names);
            stored[byte.offset] = static_cast<char>(byte.value);
        }
        size_t announced = 0;
        for (uint32_t i = 0; i < 2; ++i) {
            const auto& call = name_unit_calls[c.first_call + i + 1];
            OA_CHECK(
                call.called == name_unit_calls_send &&
                call.arguments[0].offset == c.selected_units[i].offset
            );
            const auto& allocation = announcements_calls[a.first_call + 1 + 2 * i];
            OA_CHECK(allocation.called == announcements_calls_allocate);
            OA_CHECK(names[i].length == allocation.arguments[1].offset);
            const char* text = stored.data() + allocation.result.offset;
            OA_CHECK(std::memcmp(names[i].text, text, 32) == 0);
            const auto& broadcast = announcements_calls[a.first_call + 2 + 2 * i];
            OA_CHECK(broadcast.called == announcements_calls_broadcast);
            if (call.arguments[2].offset)
                ++announced;
            OA_CHECK(i < sent.size());
            if (i >= sent.size())
                continue;
            const auto& message = sent[i];
            OA_CHECK(message.from == broadcast.arguments[0].offset && message.to == 101);
            OA_CHECK(message.bytes.size() == static_cast<size_t>(broadcast.arguments[2].offset));
            records::wire::UnitNameMessage expected{};
            expected.type = 0x0a;
            expected.unit[0] = static_cast<uint8_t>(i + 1);
            std::memcpy(expected.text, text, 32);
            OA_CHECK(
                message.bytes.size() == sizeof expected &&
                std::memcmp(message.bytes.data(), &expected, sizeof expected) == 0
            );
        }
        OA_CHECK(sent.size() == announced);
    }
}

void check_weights() {
    namespace fs = std::filesystem;
    const auto folder = oa::test::make_scratch_directory("console-weights");
    const auto original = fs::current_path();
    fs::current_path(folder);
    fs::create_directory("nofile");
    for (const auto& c : weights_cases) {
        Fixture f;
        set_seat(f.game, c);
        f.state.hooks.write_weights = [](void* p, int32_t index, std::ostream& out) {
            log_of(p).values.push_back(index);
            out << index;
        };
        console_print_weights(f.state, input(c));
        if (c.call_count > 1) {
            const auto& call = weights_calls[c.first_call + 1];
            OA_CHECK(f.log.values.size() == 1 && f.log.values[0] == call.arguments[0].offset);
            int32_t value{};
            std::ifstream("abc") >> value;
            OA_CHECK(value == call.arguments[0].offset);
            fs::remove("abc");
        } else
            OA_CHECK(f.log.values.empty() && !fs::exists("abc"));
    }
    fs::current_path(original);
    fs::remove_all(folder);
}

/// Checks the lock and panel services in order alongside the key dispatch.
struct EscapeTrace {
    Log& keys;
    std::span<const EscapeKeyCall> calls;
    uint32_t expected_flags{};

    EscapeKeyCall next(EscapeKeyCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }
};

void check_escape(Fixture& f, const EscapeKeyCase& c) {
    namespace battle = oa::kingdoms::ui::hud;
    battle::Desktop desktop{f.game};
    f.state.desktop = &desktop;
    desktop.order_object = c.game_model;
    OA_CHECK(f.game.order_mode == c.game_mode);
    f.game.command_flags = c.game_flags;
    OA_CHECK(c.game_first.buffer == escape_key_unit && c.game_first.offset == 0);
    OA_CHECK(c.game_last.buffer == escape_key_unit && c.game_last.offset == 0);
    f.game.unit_array_begin = 1;
    f.game.unit_array_end = 1;
    static KingdomsUnit selected{};
    selected = {};
    selected.flags = c.unit_flags;

    KingdomsUnit expected_unit = selected;
    auto expected_game = std::make_unique<KingdomsGame>(f.game);
    auto expected_model = c.game_model;
    // The desktop owns the model reference separately from the match.
    constexpr size_t model = offsetof(KingdomsGame, block_after_order_def);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = escape_key_changes[c.first_change + i];
        const auto pos = change.offset;
        if (change.buffer == escape_key_unit)
            reinterpret_cast<unsigned char*>(&expected_unit)[pos] = change.value;
        else if (pos >= model && pos < model + sizeof(expected_model))
            reinterpret_cast<unsigned char*>(&expected_model)[pos - model] = change.value;
        else
            reinterpret_cast<unsigned char*>(expected_game.get())[pos] = change.value;
    }
    EscapeTrace trace{
        f.log, std::span(escape_key_calls).subspan(c.first_call, c.call_count), expected_unit.flags
    };
    const auto pop = trace.next(escape_key_calls_pop);
    OA_CHECK(pop.result.offset == f.log.key);

    auto& hooks = desktop.hooks;
    hooks.context = &trace;
    static Log* first_visit;
    first_visit = &f.log;
    hooks.record_at = [](oa_ref32 ref) -> void* {
        OA_CHECK(ref == 1);
        if (first_visit) {
            first_visit->values.push_back(key_calls_clear);
            first_visit = nullptr;
        }
        return &selected;
    };
    hooks.gui_lock = [](void* p) {
        auto& log = *static_cast<EscapeTrace*>(p);
        OA_CHECK(selected.flags == log.expected_flags);
        return static_cast<oa_ref32>(log.next(escape_key_calls_lock).result.offset);
    };
    hooks.enter = [](void* p, oa_ref32 lock) {
        auto& log = *static_cast<EscapeTrace*>(p);
        OA_CHECK(log.next(escape_key_calls_enter).arguments[0].offset == lock);
    };
    hooks.find_panel = [](void* p, const char* name, const char* kind) {
        auto& log = *static_cast<EscapeTrace*>(p);
        log.keys.values.push_back(key_calls_refresh);
        OA_CHECK(std::string_view(name) == "InGameDesktop" && std::string_view(kind) == "Panel");
        const auto found = log.next(escape_key_calls_find);
        const auto panel = log.next(escape_key_calls_cast_panel);
        OA_CHECK(panel.arguments[0].offset == found.result.offset);
        return battle::DesktopPanel{
            static_cast<oa_ref32>(found.result.offset), panel.result.offset != 0
        };
    };
    hooks.reset_panel = [](void* p, oa_ref32 panel) {
        auto& log = *static_cast<EscapeTrace*>(p);
        OA_CHECK(log.next(escape_key_calls_reset).arguments[0].offset == panel);
    };
    hooks.leave = [](void* p, oa_ref32 lock) {
        auto& log = *static_cast<EscapeTrace*>(p);
        OA_CHECK(log.next(escape_key_calls_leave).arguments[0].offset == lock);
    };
    hooks.release_order = [](void* p, oa_ref32 object) {
        auto& log = *static_cast<EscapeTrace*>(p);
        log.keys.values.push_back(key_calls_cancel);
        OA_CHECK(log.next(escape_key_calls_release).arguments[0].offset == object);
    };
    console_dispatch_key(f.state);
    first_visit = nullptr;
    OA_CHECK(trace.calls.empty());
    OA_CHECK(selected.flags == expected_unit.flags);
    OA_CHECK(std::memcmp(&selected, &expected_unit, sizeof(selected)) == 0);
    OA_CHECK(f.game.order_mode == expected_game->order_mode);
    OA_CHECK(f.game.command_flags == expected_game->command_flags);
    OA_CHECK(desktop.order_object == expected_model);
    OA_CHECK(std::memcmp(&f.game, expected_game.get(), sizeof(f.game)) == 0);
}

void check_keys() {
    auto escapes = std::span<const EscapeKeyCase>(escape_key_cases);
    for (const auto& c : key_cases) {
        Fixture f;
        f.game.order_mode = c.game_mode;
        f.log.key = static_cast<int32_t>(key_calls[c.first_call].result.offset);
        auto& h = f.state.hooks;
        h.pop_key = [](void* p) {
            auto& l = log_of(p);
            l.values.push_back(key_calls_pop);
            return l.key;
        };
        h.show_dialog = [](void* p, KingdomsGame&) { log_of(p).values.push_back(key_calls_show); };
        h.run_binding = [](void* p, int32_t code) {
            log_of(p).values.push_back(key_calls_bind);
            log_of(p).key = code;
        };
        if (f.log.key == 27 && !escapes.empty()) {
            check_escape(f, escapes.front());
            escapes = escapes.subspan(1);
        } else
            console_dispatch_key(f.state);
        OA_CHECK(c.call_count == f.log.values.size());
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = key_calls[c.first_call + i];
            OA_CHECK(i < f.log.values.size() && f.log.values[i] == call.called);
            if (call.called == key_calls_bind)
                OA_CHECK(f.log.key == call.arguments[0].offset);
        }
    }
    OA_CHECK(escapes.empty());
}
} // namespace

// Under sharing.give-commands the player is a name, the start of one or a slot, and the command
// answers. Seat 1 is an ally on another machine, whose store is not known here.
void check_named_gifts() {
    oa::data::match_rules::MatchRules rules{};
    rules.sharing.give_commands.enabled = true;
    Fixture f;
    f.state.rules = &rules;
    f.interface_options.max_text_lines = 5;
    f.game.match_phase = 3;
    KingdomsPlayerPool pools[10]{};
    f.state.pools = pools;
    const char* names[]{"Me", "Big Bob", "Bill", "Enemy"};
    for (uint8_t i = 0; i < std::size(names); ++i) {
        auto& seat = f.game.players[i];
        seat.occupied = 1;
        seat.status = i == 0 ? 1 : i == 1 ? 3 : 2;
        seat.index = i;
        seat.float_object = i + 1u;
        std::snprintf(seat.name, sizeof seat.name, "%s", names[i]);
        if (i != 3)
            seat.allied[0] = f.game.players[0].allied[i] = 1;
    }
    pools[0].level = 400;
    pools[2].cap = 50;
    f.state.sharing.context = &f.log;
    f.state.sharing.net_send_shared_resource =
        [](void* p, uint8_t from, uint8_t to, float value, uint8_t) {
            log_of(p).values = {from, to, std::bit_cast<uint32_t>(value)};
        };
    const auto said = [&](const char* text) {
        f.game.ring_read = f.game.ring_write;
        console_give_mana(f.state, parse(text));
        const auto last =
            (f.game.ring_write + OA_KINGDOMS_MESSAGE_COUNT - 1) % OA_KINGDOMS_MESSAGE_COUNT;
        return std::string(f.game.messages[last].text);
    };
    OA_CHECK(said("GiveMana big bob 70") == "Gave 70 mana to Big Bob.");
    OA_CHECK(f.log.values.size() == 3 && f.log.values[1] == 1);
    OA_CHECK(said("GiveMana bil 100") == "Gave 50 mana to Bill.");
    OA_CHECK(pools[0].level == 280 && pools[2].level == 50);
    OA_CHECK(said("GiveMana 2 5") == "Bill has no room for more mana.");
    OA_CHECK(said("GiveMana b 5") == "More than one player's name begins with \"b\".");
    OA_CHECK(said("GiveMana nobody 5") == "No player matches \"nobody\".");
    OA_CHECK(said("GiveMana enemy 5") == "You can only give to allies.");
    OA_CHECK(said("GiveMana me 5") == "You cannot give mana to yourself.");
    OA_CHECK(said("GiveMana 1 -5") == "The amount must be a whole number of at least 1.");
    OA_CHECK(said("GiveMana 1") == "Usage: +givemana <player> <amount>");
}

int main() {
    check_named_gifts();
    check_tokens();
    check_table();
    check_scripts();
    for (const auto& c : include_script_cases)
        check_include(c, include_script_calls, console_include_debugdat);
    for (const auto& c : spawn_cases)
        check_include(c, spawn_calls, console_spawn_or_run_debugdat);
    check_placement();
    check_display();
    check_chat();
    check_switches();
    check_match();
    for (const auto& c : initial_weight_cases)
        check_ai(c, initial_weight_calls, console_set_ai_weight);
    for (const auto& c : initial_limit_cases)
        check_ai(c, initial_limit_calls, console_set_ai_limit);
    for (const auto& c : ai_weight_cases)
        check_ai(c, ai_weight_calls, console_set_ai_weight);
    for (const auto& c : ai_limit_cases)
        check_ai(c, ai_limit_calls, console_set_ai_limit);
    check_names();
    check_weights();
    check_keys();
    return oa::test::check_exit_status();
}

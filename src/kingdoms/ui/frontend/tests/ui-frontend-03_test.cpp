// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Screen files, help text, key rows, leaving a battle, and the option pages.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csetjmp>
#include <csignal>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace screens = oa::kingdoms::ui::frontend::screens;
namespace profiles = oa::kingdoms::ui::frontend::profiles;
namespace messages = oa::kingdoms::ui::frontend::messages;
namespace kd = oa::kingdoms;
using oa_ref32 = kd::oa_ref32;

// Reference cases, generated: set nxmwyhkyvp, 2 cases. Do not edit by hand.
enum ClearScreenFileBuffer : int8_t { clear_screen_file_file };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearScreenFileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearScreenFileCase {
    const char* name{};
    ClearScreenFileRef self{};
    ClearScreenFileRef result{};
    /// Index into clear_screen_file_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearScreenFileCase clear_screen_file_cases[] = {
    {"filled", {clear_screen_file_file, 0}, {clear_screen_file_file, 0}, 0, 8},
    {"again", {clear_screen_file_file, 0}, {clear_screen_file_file, 0}, 8, 8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearScreenFileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearScreenFileChange clear_screen_file_changes[] = {
    {clear_screen_file_file, 0, 0x00},
    {clear_screen_file_file, 1, 0x00},
    {clear_screen_file_file, 2, 0x00},
    {clear_screen_file_file, 3, 0x00},
    {clear_screen_file_file, 4, 0x00},
    {clear_screen_file_file, 5, 0x00},
    {clear_screen_file_file, 6, 0x00},
    {clear_screen_file_file, 7, 0x00},
    {clear_screen_file_file, 0, 0x00},
    {clear_screen_file_file, 1, 0x00},
    {clear_screen_file_file, 2, 0x00},
    {clear_screen_file_file, 3, 0x00},
    {clear_screen_file_file, 4, 0x00},
    {clear_screen_file_file, 5, 0x00},
    {clear_screen_file_file, 6, 0x00},
    {clear_screen_file_file, 7, 0x00},
};
// End of reference cases nxmwyhkyvp.

// Reference cases, generated: set swsnmtyrwm, 6 cases. Do not edit by hand.
enum ExpandHelpNewlinesBuffer : int8_t { expand_help_newlines_line };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExpandHelpNewlinesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExpandHelpNewlinesCase {
    const char* name{};
    ExpandHelpNewlinesRef line_arg{};
    /// Index into expand_help_newlines_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ExpandHelpNewlinesCase expand_help_newlines_cases[] = {
    {"plain", {expand_help_newlines_line, 0}, 0, 0},
    {"one", {expand_help_newlines_line, 0}, 0, 2},
    {"two", {expand_help_newlines_line, 0}, 2, 4},
    {"keep", {expand_help_newlines_line, 0}, 6, 2},
    {"lone", {expand_help_newlines_line, 0}, 8, 0},
    {"empty", {expand_help_newlines_line, 0}, 8, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExpandHelpNewlinesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ExpandHelpNewlinesChange expand_help_newlines_changes[] = {
    {expand_help_newlines_line, 0, 0x0d},
    {expand_help_newlines_line, 1, 0x0a},
    {expand_help_newlines_line, 0, 0x0d},
    {expand_help_newlines_line, 1, 0x0a},
    {expand_help_newlines_line, 2, 0x0d},
    {expand_help_newlines_line, 3, 0x0a},
    {expand_help_newlines_line, 1, 0x0d},
    {expand_help_newlines_line, 2, 0x0a},
};
// End of reference cases swsnmtyrwm.

// Reference cases, generated: set xtyvpsxxkv, 4 cases. Do not edit by hand.
enum HelpKeywordTokenBuffer : int8_t {
    help_keyword_token_key,
    help_keyword_token_body,
    help_keyword_token_state
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HelpKeywordTokenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HelpKeywordTokenCase {
    const char* name{};
    HelpKeywordTokenRef key_arg{};
    HelpKeywordTokenRef body_arg{};
    uint32_t kept0{};
    uint32_t kept1{};
    uint32_t kept2{};
    uint32_t kept3{};
    uint32_t kept4{};
    uint32_t kept5{};
    uint32_t kept6{};
    uint32_t kept7{};
    uint32_t kept8{};
    uint32_t kept9{};
    uint32_t kept10{};
    uint32_t kept11{};
    uint32_t kept12{};
    uint32_t kept13{};
    uint32_t kept14{};
    uint32_t kept15{};
    uint32_t kept16{};
    uint32_t kept17{};
    uint32_t kept18{};
    uint32_t kept19{};
    uint32_t kept20{};
    uint32_t kept21{};
    uint32_t kept22{};
    uint32_t kept23{};
    uint32_t kept24{};
    uint32_t kept25{};
    uint32_t kept26{};
    uint32_t kept27{};
    uint32_t kept28{};
    uint32_t kept29{};
    uint32_t kept30{};
    uint32_t kept31{};
    uint32_t result{};
    bool kept0_written{};
    uint32_t kept0_after{};
    bool kept1_written{};
    uint32_t kept1_after{};
    bool kept2_written{};
    uint32_t kept2_after{};
    bool kept3_written{};
    uint32_t kept3_after{};
    bool kept4_written{};
    uint32_t kept4_after{};
    bool kept5_written{};
    uint32_t kept5_after{};
    bool kept6_written{};
    uint32_t kept6_after{};
    bool kept7_written{};
    uint32_t kept7_after{};
    bool kept8_written{};
    uint32_t kept8_after{};
    bool kept9_written{};
    uint32_t kept9_after{};
    bool kept10_written{};
    uint32_t kept10_after{};
    bool kept11_written{};
    uint32_t kept11_after{};
    bool kept12_written{};
    uint32_t kept12_after{};
    bool kept13_written{};
    uint32_t kept13_after{};
    bool kept14_written{};
    uint32_t kept14_after{};
    bool kept15_written{};
    uint32_t kept15_after{};
    bool kept16_written{};
    uint32_t kept16_after{};
    bool kept17_written{};
    uint32_t kept17_after{};
    bool kept18_written{};
    uint32_t kept18_after{};
    bool kept19_written{};
    uint32_t kept19_after{};
    bool kept20_written{};
    uint32_t kept20_after{};
    bool kept21_written{};
    uint32_t kept21_after{};
    bool kept22_written{};
    uint32_t kept22_after{};
    bool kept23_written{};
    uint32_t kept23_after{};
    bool kept24_written{};
    uint32_t kept24_after{};
    bool kept25_written{};
    uint32_t kept25_after{};
    bool kept26_written{};
    uint32_t kept26_after{};
    bool kept27_written{};
    uint32_t kept27_after{};
    bool kept28_written{};
    uint32_t kept28_after{};
    bool kept29_written{};
    uint32_t kept29_after{};
    bool kept30_written{};
    uint32_t kept30_after{};
    bool kept31_written{};
    uint32_t kept31_after{};
    /// Index into help_keyword_token_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into help_keyword_token_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HelpKeywordTokenCase help_keyword_token_cases[] = {
    {"enter",
     {help_keyword_token_key, 0},
     {help_keyword_token_body, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     12700694u,
     true,
     1702129253u,
     true,
     1866989682u,
     true,
     561603703u,
     true,
     1668506880u,
     true,
     1702445603u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     3,
     0,
     2},
    {"esc",
     {help_keyword_token_key, 0},
     {help_keyword_token_body, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     12700705u,
     true,
     1702129253u,
     true,
     1866989682u,
     true,
     561603703u,
     true,
     1668506880u,
     true,
     1702445568u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     3,
     3,
     2,
     4},
    {"miss",
     {help_keyword_token_key, 0},
     {help_keyword_token_body, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     12700688u,
     true,
     1702129152u,
     true,
     1699217522u,
     true,
     7302252u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     6,
     3,
     6,
     3},
    {"case",
     {help_keyword_token_key, 0},
     {help_keyword_token_body, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     12700694u,
     true,
     1702129253u,
     true,
     1766326386u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     9,
     3,
     9,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HelpKeywordTokenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HelpKeywordTokenChange help_keyword_token_changes[] = {
    {help_keyword_token_state, 24, 0x1d},
    {help_keyword_token_state, 25, 0xcc},
    {help_keyword_token_state, 26, 0xc1},
    {help_keyword_token_state, 24, 0x24},
    {help_keyword_token_state, 25, 0xcc},
    {help_keyword_token_state, 26, 0xc1},
    {help_keyword_token_state, 24, 0x1b},
    {help_keyword_token_state, 25, 0xcc},
    {help_keyword_token_state, 26, 0xc1},
    {help_keyword_token_state, 24, 0x18},
    {help_keyword_token_state, 25, 0xcc},
    {help_keyword_token_state, 26, 0xc1},
};

enum HelpKeywordTokenCalled : uint8_t { help_keyword_token_calls_thread_state };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HelpKeywordTokenCall {
    HelpKeywordTokenCalled called{};
    uint8_t argument_count{};
    HelpKeywordTokenRef arguments[1]{};
    HelpKeywordTokenRef result{};
};

inline constexpr HelpKeywordTokenCall help_keyword_token_calls[] = {
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
    {help_keyword_token_calls_thread_state, 0, {}, {help_keyword_token_state, 0}},
};
// End of reference cases xtyvpsxxkv.

// Reference cases, generated: set yrhsjkwvhm, 5 cases. Do not edit by hand.
enum CountOpeningDialogBuffer : int8_t { count_opening_dialog_dialog };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountOpeningDialogRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CountOpeningDialogCase {
    const char* name{};
    CountOpeningDialogRef dialog_arg{};
    uint8_t dialog_enabled{};
    uint8_t dialog_count_when_open{};
    bool open_dialogs_written{};
    int32_t open_dialogs_after{};
    bool counted_dialogs_written{};
    int32_t counted_dialogs_after{};
    /// Index into count_opening_dialog_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into count_opening_dialog_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CountOpeningDialogCase count_opening_dialog_cases[] = {
    {"showing", {count_opening_dialog_dialog, 0}, 0u, 0u, false, 0, false, 0, 0, 1, 0, 1},
    {"hidden", {count_opening_dialog_dialog, 0}, 0u, 0u, true, 6, false, 0, 1, 1, 1, 1},
    {"both", {count_opening_dialog_dialog, 0}, 0u, 1u, true, 6, true, 8, 2, 1, 2, 2},
    {"second_showing", {count_opening_dialog_dialog, 0}, 0u, 1u, true, 6, false, 0, 3, 1, 4, 2},
    {"visible", {count_opening_dialog_dialog, 0}, 0u, 1u, false, 0, false, 0, 4, 1, 6, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CountOpeningDialogChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CountOpeningDialogChange count_opening_dialog_changes[] = {
    {count_opening_dialog_dialog, 20, 0x01},
    {count_opening_dialog_dialog, 20, 0x01},
    {count_opening_dialog_dialog, 20, 0x01},
    {count_opening_dialog_dialog, 20, 0x01},
    {count_opening_dialog_dialog, 20, 0x01},
};

enum CountOpeningDialogCalled : uint8_t { count_opening_dialog_calls_parent_enabled };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CountOpeningDialogCall {
    CountOpeningDialogCalled called{};
    uint8_t argument_count{};
    CountOpeningDialogRef arguments[1]{};
    CountOpeningDialogRef result{};
};

inline constexpr CountOpeningDialogCall count_opening_dialog_calls[] = {
    {count_opening_dialog_calls_parent_enabled, 1, {{count_opening_dialog_dialog, 0}}, {-1, 1}},
    {count_opening_dialog_calls_parent_enabled, 1, {{count_opening_dialog_dialog, 0}}, {-1, 0}},
    {count_opening_dialog_calls_parent_enabled, 1, {{count_opening_dialog_dialog, 0}}, {-1, 0}},
    {count_opening_dialog_calls_parent_enabled, 1, {{count_opening_dialog_dialog, 0}}, {-1, 0}},
    {count_opening_dialog_calls_parent_enabled, 1, {{count_opening_dialog_dialog, 0}}, {-1, 0}},
    {count_opening_dialog_calls_parent_enabled, 1, {{count_opening_dialog_dialog, 0}}, {-1, 1}},
    {count_opening_dialog_calls_parent_enabled, 1, {{count_opening_dialog_dialog, 0}}, {-1, 1}},
    {count_opening_dialog_calls_parent_enabled, 1, {{count_opening_dialog_dialog, 0}}, {-1, 1}},
};
// End of reference cases yrhsjkwvhm.

// Reference cases, generated: set qhqtjphyxw, 2 cases. Do not edit by hand.
enum ClickControlBuffer : int8_t { click_control_window, click_control_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClickControlRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClickControlCase {
    const char* name{};
    ClickControlRef control_arg{};
    ClickControlRef window_methods{};
    int32_t window_left{};
    int32_t window_top{};
    uint32_t table_press{};
    uint32_t table_release{};
    /// Index into click_control_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClickControlCase click_control_cases[] = {
    {"origin",
     {click_control_window, 0},
     {click_control_table, 0},
     11,
     22,
     9131536u,
     13993744u,
     0,
     2},
    {"absent", {-1, 0}, {-1, 0}, 0, 0, 0u, 0u, 2, 0},
};

enum ClickControlCalled : uint8_t { click_control_calls_press, click_control_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClickControlCall {
    ClickControlCalled called{};
    uint8_t argument_count{};
    ClickControlRef arguments[2]{};
    ClickControlRef result{};
};

inline constexpr ClickControlCall click_control_calls[] = {
    {click_control_calls_press, 2, {{click_control_window, 0}, {-2, 0}}, {-1, 0}},
    {click_control_calls_release, 2, {{click_control_window, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases qhqtjphyxw.

// Reference cases, generated: set gtwsmkwvmp, 1 case. Do not edit by hand.
enum BuildEmptyPanelBuffer : int8_t { build_empty_panel_panel };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildEmptyPanelRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildEmptyPanelCase {
    const char* name{};
    BuildEmptyPanelRef self{};
    BuildEmptyPanelRef result{};
    /// Index into build_empty_panel_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_empty_panel_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildEmptyPanelCase build_empty_panel_cases[] = {
    {"filled", {build_empty_panel_panel, 0}, {build_empty_panel_panel, 0}, 0, 30, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildEmptyPanelChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildEmptyPanelChange build_empty_panel_changes[] = {
    {build_empty_panel_panel, 0, 0x10},   {build_empty_panel_panel, 1, 0x7d},
    {build_empty_panel_panel, 2, 0x95},   {build_empty_panel_panel, 3, 0x00},
    {build_empty_panel_panel, 121, 0x38}, {build_empty_panel_panel, 125, 0x00},
    {build_empty_panel_panel, 126, 0x00}, {build_empty_panel_panel, 127, 0x00},
    {build_empty_panel_panel, 128, 0x00}, {build_empty_panel_panel, 129, 0x00},
    {build_empty_panel_panel, 130, 0x00}, {build_empty_panel_panel, 131, 0x00},
    {build_empty_panel_panel, 132, 0x00}, {build_empty_panel_panel, 133, 0x00},
    {build_empty_panel_panel, 134, 0x00}, {build_empty_panel_panel, 135, 0x00},
    {build_empty_panel_panel, 136, 0x00}, {build_empty_panel_panel, 137, 0x38},
    {build_empty_panel_panel, 141, 0x00}, {build_empty_panel_panel, 142, 0x00},
    {build_empty_panel_panel, 143, 0x00}, {build_empty_panel_panel, 144, 0x00},
    {build_empty_panel_panel, 145, 0x00}, {build_empty_panel_panel, 146, 0x00},
    {build_empty_panel_panel, 147, 0x00}, {build_empty_panel_panel, 148, 0x00},
    {build_empty_panel_panel, 149, 0x00}, {build_empty_panel_panel, 150, 0x00},
    {build_empty_panel_panel, 151, 0x00}, {build_empty_panel_panel, 152, 0x00},
};

enum BuildEmptyPanelCalled : uint8_t { build_empty_panel_calls_construct };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildEmptyPanelCall {
    BuildEmptyPanelCalled called{};
    uint8_t argument_count{};
    BuildEmptyPanelRef arguments[1]{};
    BuildEmptyPanelRef result{};
};

inline constexpr BuildEmptyPanelCall build_empty_panel_calls[] = {
    {build_empty_panel_calls_construct, 1, {{build_empty_panel_panel, 0}}, {-1, 0}},
};
// End of reference cases gtwsmkwvmp.

// Reference cases, generated: set tvnkwrnpyr, 1 case. Do not edit by hand.
enum OpenNamedScreenFileBuffer : int8_t {
    open_named_screen_file_file,
    open_named_screen_file_title
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenNamedScreenFileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenNamedScreenFileCase {
    const char* name{};
    OpenNamedScreenFileRef self{};
    OpenNamedScreenFileRef path{};
    OpenNamedScreenFileRef result{};
    /// Index into open_named_screen_file_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_named_screen_file_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenNamedScreenFileCase open_named_screen_file_cases[] = {
    {"empty",
     {open_named_screen_file_file, 0},
     {open_named_screen_file_title, 0},
     {open_named_screen_file_file, 0},
     0,
     8,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenNamedScreenFileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenNamedScreenFileChange open_named_screen_file_changes[] = {
    {open_named_screen_file_file, 0, 0x00},
    {open_named_screen_file_file, 1, 0x00},
    {open_named_screen_file_file, 2, 0x00},
    {open_named_screen_file_file, 3, 0x00},
    {open_named_screen_file_file, 4, 0x00},
    {open_named_screen_file_file, 5, 0x00},
    {open_named_screen_file_file, 6, 0x00},
    {open_named_screen_file_file, 7, 0x00},
};

enum OpenNamedScreenFileCalled : uint8_t { open_named_screen_file_calls_read_screen };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenNamedScreenFileCall {
    OpenNamedScreenFileCalled called{};
    uint8_t argument_count{};
    OpenNamedScreenFileRef arguments[2]{};
    OpenNamedScreenFileRef result{};
};

inline constexpr OpenNamedScreenFileCall open_named_screen_file_calls[] = {
    {open_named_screen_file_calls_read_screen,
     2,
     {{open_named_screen_file_file, 0}, {open_named_screen_file_title, 0}},
     {-1, 0}},
};
// End of reference cases tvnkwrnpyr.

// Reference cases, generated: set spjrvqpsrw, 2 cases. Do not edit by hand.
enum BuildPanelFromFileBuffer : int8_t { build_panel_from_file_panel, build_panel_from_file_title };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildPanelFromFileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildPanelFromFileCase {
    const char* name{};
    BuildPanelFromFileRef self{};
    BuildPanelFromFileRef path{};
    uint32_t flag{};
    BuildPanelFromFileRef result{};
    /// Index into build_panel_from_file_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_panel_from_file_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildPanelFromFileCase build_panel_from_file_cases[] = {
    {"low",
     {build_panel_from_file_panel, 0},
     {build_panel_from_file_title, 0},
     1u,
     {build_panel_from_file_panel, 0},
     0,
     30,
     0,
     2},
    {"high",
     {build_panel_from_file_panel, 0},
     {build_panel_from_file_title, 0},
     16777216u,
     {build_panel_from_file_panel, 0},
     30,
     30,
     2,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildPanelFromFileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildPanelFromFileChange build_panel_from_file_changes[] = {
    {build_panel_from_file_panel, 0, 0x10},   {build_panel_from_file_panel, 1, 0x7d},
    {build_panel_from_file_panel, 2, 0x95},   {build_panel_from_file_panel, 3, 0x00},
    {build_panel_from_file_panel, 121, 0x00}, {build_panel_from_file_panel, 125, 0x00},
    {build_panel_from_file_panel, 126, 0x00}, {build_panel_from_file_panel, 127, 0x00},
    {build_panel_from_file_panel, 128, 0x00}, {build_panel_from_file_panel, 129, 0x00},
    {build_panel_from_file_panel, 130, 0x00}, {build_panel_from_file_panel, 131, 0x00},
    {build_panel_from_file_panel, 132, 0x00}, {build_panel_from_file_panel, 133, 0x00},
    {build_panel_from_file_panel, 134, 0x00}, {build_panel_from_file_panel, 135, 0x00},
    {build_panel_from_file_panel, 136, 0x00}, {build_panel_from_file_panel, 137, 0x00},
    {build_panel_from_file_panel, 141, 0x00}, {build_panel_from_file_panel, 142, 0x00},
    {build_panel_from_file_panel, 143, 0x00}, {build_panel_from_file_panel, 144, 0x00},
    {build_panel_from_file_panel, 145, 0x00}, {build_panel_from_file_panel, 146, 0x00},
    {build_panel_from_file_panel, 147, 0x00}, {build_panel_from_file_panel, 148, 0x00},
    {build_panel_from_file_panel, 149, 0x00}, {build_panel_from_file_panel, 150, 0x00},
    {build_panel_from_file_panel, 151, 0x00}, {build_panel_from_file_panel, 152, 0x00},
    {build_panel_from_file_panel, 0, 0x10},   {build_panel_from_file_panel, 1, 0x7d},
    {build_panel_from_file_panel, 2, 0x95},   {build_panel_from_file_panel, 3, 0x00},
    {build_panel_from_file_panel, 121, 0x01}, {build_panel_from_file_panel, 125, 0x00},
    {build_panel_from_file_panel, 126, 0x00}, {build_panel_from_file_panel, 127, 0x00},
    {build_panel_from_file_panel, 128, 0x00}, {build_panel_from_file_panel, 129, 0x00},
    {build_panel_from_file_panel, 130, 0x00}, {build_panel_from_file_panel, 131, 0x00},
    {build_panel_from_file_panel, 132, 0x00}, {build_panel_from_file_panel, 133, 0x00},
    {build_panel_from_file_panel, 134, 0x00}, {build_panel_from_file_panel, 135, 0x00},
    {build_panel_from_file_panel, 136, 0x00}, {build_panel_from_file_panel, 137, 0x01},
    {build_panel_from_file_panel, 141, 0x00}, {build_panel_from_file_panel, 142, 0x00},
    {build_panel_from_file_panel, 143, 0x00}, {build_panel_from_file_panel, 144, 0x00},
    {build_panel_from_file_panel, 145, 0x00}, {build_panel_from_file_panel, 146, 0x00},
    {build_panel_from_file_panel, 147, 0x00}, {build_panel_from_file_panel, 148, 0x00},
    {build_panel_from_file_panel, 149, 0x00}, {build_panel_from_file_panel, 150, 0x00},
    {build_panel_from_file_panel, 151, 0x00}, {build_panel_from_file_panel, 152, 0x00},
};

enum BuildPanelFromFileCalled : uint8_t {
    build_panel_from_file_calls_construct,
    build_panel_from_file_calls_submit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildPanelFromFileCall {
    BuildPanelFromFileCalled called{};
    uint8_t argument_count{};
    BuildPanelFromFileRef arguments[3]{};
    BuildPanelFromFileRef result{};
};

inline constexpr BuildPanelFromFileCall build_panel_from_file_calls[] = {
    {build_panel_from_file_calls_construct, 1, {{build_panel_from_file_panel, 0}}, {-1, 0}},
    {build_panel_from_file_calls_submit,
     3,
     {{build_panel_from_file_panel, 0}, {build_panel_from_file_title, 0}, {-1, 1}},
     {-1, 0}},
    {build_panel_from_file_calls_construct, 1, {{build_panel_from_file_panel, 0}}, {-1, 0}},
    {build_panel_from_file_calls_submit,
     3,
     {{build_panel_from_file_panel, 0}, {build_panel_from_file_title, 0}, {-1, 16777216}},
     {-1, 0}},
};
// End of reference cases spjrvqpsrw.

// Reference cases, generated: set hmrjrkstny, 2 cases. Do not edit by hand.
enum BuildEmptyDialogBuffer : int8_t { build_empty_dialog_dialog };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildEmptyDialogRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildEmptyDialogCase {
    const char* name{};
    BuildEmptyDialogRef self{};
    uint32_t first{};
    uint32_t second{};
    uint32_t third{};
    BuildEmptyDialogRef result{};
    /// Index into build_empty_dialog_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_empty_dialog_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildEmptyDialogCase build_empty_dialog_cases[] = {
    {"ones",
     {build_empty_dialog_dialog, 0},
     1u,
     1u,
     1u,
     {build_empty_dialog_dialog, 0},
     0,
     38,
     0,
     2},
    {"high",
     {build_empty_dialog_dialog, 0},
     16777216u,
     2u,
     3u,
     {build_empty_dialog_dialog, 0},
     38,
     38,
     2,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildEmptyDialogChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildEmptyDialogChange build_empty_dialog_changes[] = {
    {build_empty_dialog_dialog, 0, 0x10},   {build_empty_dialog_dialog, 1, 0xba},
    {build_empty_dialog_dialog, 2, 0xe6},   {build_empty_dialog_dialog, 3, 0x00},
    {build_empty_dialog_dialog, 121, 0x00}, {build_empty_dialog_dialog, 125, 0x00},
    {build_empty_dialog_dialog, 126, 0x00}, {build_empty_dialog_dialog, 127, 0x00},
    {build_empty_dialog_dialog, 128, 0x00}, {build_empty_dialog_dialog, 129, 0x00},
    {build_empty_dialog_dialog, 130, 0x00}, {build_empty_dialog_dialog, 131, 0x00},
    {build_empty_dialog_dialog, 132, 0x00}, {build_empty_dialog_dialog, 133, 0x00},
    {build_empty_dialog_dialog, 134, 0x00}, {build_empty_dialog_dialog, 135, 0x00},
    {build_empty_dialog_dialog, 136, 0x00}, {build_empty_dialog_dialog, 137, 0x00},
    {build_empty_dialog_dialog, 141, 0x00}, {build_empty_dialog_dialog, 142, 0x00},
    {build_empty_dialog_dialog, 143, 0x00}, {build_empty_dialog_dialog, 144, 0x00},
    {build_empty_dialog_dialog, 145, 0x00}, {build_empty_dialog_dialog, 146, 0x00},
    {build_empty_dialog_dialog, 147, 0x00}, {build_empty_dialog_dialog, 148, 0x00},
    {build_empty_dialog_dialog, 149, 0x00}, {build_empty_dialog_dialog, 150, 0x00},
    {build_empty_dialog_dialog, 151, 0x00}, {build_empty_dialog_dialog, 152, 0x00},
    {build_empty_dialog_dialog, 153, 0x01}, {build_empty_dialog_dialog, 154, 0x01},
    {build_empty_dialog_dialog, 155, 0x4d}, {build_empty_dialog_dialog, 156, 0x00},
    {build_empty_dialog_dialog, 157, 0x00}, {build_empty_dialog_dialog, 158, 0x00},
    {build_empty_dialog_dialog, 159, 0x01}, {build_empty_dialog_dialog, 160, 0x01},
    {build_empty_dialog_dialog, 0, 0x10},   {build_empty_dialog_dialog, 1, 0xba},
    {build_empty_dialog_dialog, 2, 0xe6},   {build_empty_dialog_dialog, 3, 0x00},
    {build_empty_dialog_dialog, 121, 0x01}, {build_empty_dialog_dialog, 125, 0x00},
    {build_empty_dialog_dialog, 126, 0x00}, {build_empty_dialog_dialog, 127, 0x00},
    {build_empty_dialog_dialog, 128, 0x00}, {build_empty_dialog_dialog, 129, 0x00},
    {build_empty_dialog_dialog, 130, 0x00}, {build_empty_dialog_dialog, 131, 0x00},
    {build_empty_dialog_dialog, 132, 0x00}, {build_empty_dialog_dialog, 133, 0x00},
    {build_empty_dialog_dialog, 134, 0x00}, {build_empty_dialog_dialog, 135, 0x00},
    {build_empty_dialog_dialog, 136, 0x00}, {build_empty_dialog_dialog, 137, 0x01},
    {build_empty_dialog_dialog, 141, 0x00}, {build_empty_dialog_dialog, 142, 0x00},
    {build_empty_dialog_dialog, 143, 0x00}, {build_empty_dialog_dialog, 144, 0x00},
    {build_empty_dialog_dialog, 145, 0x00}, {build_empty_dialog_dialog, 146, 0x00},
    {build_empty_dialog_dialog, 147, 0x00}, {build_empty_dialog_dialog, 148, 0x00},
    {build_empty_dialog_dialog, 149, 0x00}, {build_empty_dialog_dialog, 150, 0x00},
    {build_empty_dialog_dialog, 151, 0x00}, {build_empty_dialog_dialog, 152, 0x00},
    {build_empty_dialog_dialog, 153, 0x00}, {build_empty_dialog_dialog, 154, 0x02},
    {build_empty_dialog_dialog, 155, 0x4d}, {build_empty_dialog_dialog, 156, 0x00},
    {build_empty_dialog_dialog, 157, 0x00}, {build_empty_dialog_dialog, 158, 0x00},
    {build_empty_dialog_dialog, 159, 0x01}, {build_empty_dialog_dialog, 160, 0x03},
};

enum BuildEmptyDialogCalled : uint8_t {
    build_empty_dialog_calls_construct,
    build_empty_dialog_calls_brush
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildEmptyDialogCall {
    BuildEmptyDialogCalled called{};
    uint8_t argument_count{};
    BuildEmptyDialogRef arguments[5]{};
    BuildEmptyDialogRef result{};
};

inline constexpr BuildEmptyDialogCall build_empty_dialog_calls[] = {
    {build_empty_dialog_calls_construct, 1, {{build_empty_dialog_dialog, 0}}, {-1, 0}},
    {build_empty_dialog_calls_brush,
     5,
     {{build_empty_dialog_dialog, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}},
     {-1, 77}},
    {build_empty_dialog_calls_construct, 1, {{build_empty_dialog_dialog, 0}}, {-1, 0}},
    {build_empty_dialog_calls_brush,
     5,
     {{build_empty_dialog_dialog, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}},
     {-1, 77}},
};
// End of reference cases hmrjrkstny.

// Reference cases, generated: set jyknyxqgkk, 1 case. Do not edit by hand.
enum BuildDialogFromFileBuffer : int8_t {
    build_dialog_from_file_dialog,
    build_dialog_from_file_title
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildDialogFromFileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildDialogFromFileCase {
    const char* name{};
    BuildDialogFromFileRef self{};
    BuildDialogFromFileRef path{};
    uint32_t flag{};
    uint32_t place{};
    uint32_t dismiss{};
    BuildDialogFromFileRef result{};
    /// Index into build_dialog_from_file_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_dialog_from_file_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildDialogFromFileCase build_dialog_from_file_cases[] = {
    {"ones",
     {build_dialog_from_file_dialog, 0},
     {build_dialog_from_file_title, 0},
     1u,
     1u,
     1u,
     {build_dialog_from_file_dialog, 0},
     0,
     38,
     0,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildDialogFromFileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildDialogFromFileChange build_dialog_from_file_changes[] = {
    {build_dialog_from_file_dialog, 0, 0x10},   {build_dialog_from_file_dialog, 1, 0xba},
    {build_dialog_from_file_dialog, 2, 0xe6},   {build_dialog_from_file_dialog, 3, 0x00},
    {build_dialog_from_file_dialog, 121, 0x00}, {build_dialog_from_file_dialog, 125, 0x00},
    {build_dialog_from_file_dialog, 126, 0x00}, {build_dialog_from_file_dialog, 127, 0x00},
    {build_dialog_from_file_dialog, 128, 0x00}, {build_dialog_from_file_dialog, 129, 0x00},
    {build_dialog_from_file_dialog, 130, 0x00}, {build_dialog_from_file_dialog, 131, 0x00},
    {build_dialog_from_file_dialog, 132, 0x00}, {build_dialog_from_file_dialog, 133, 0x00},
    {build_dialog_from_file_dialog, 134, 0x00}, {build_dialog_from_file_dialog, 135, 0x00},
    {build_dialog_from_file_dialog, 136, 0x00}, {build_dialog_from_file_dialog, 137, 0x00},
    {build_dialog_from_file_dialog, 141, 0x00}, {build_dialog_from_file_dialog, 142, 0x00},
    {build_dialog_from_file_dialog, 143, 0x00}, {build_dialog_from_file_dialog, 144, 0x00},
    {build_dialog_from_file_dialog, 145, 0x00}, {build_dialog_from_file_dialog, 146, 0x00},
    {build_dialog_from_file_dialog, 147, 0x00}, {build_dialog_from_file_dialog, 148, 0x00},
    {build_dialog_from_file_dialog, 149, 0x00}, {build_dialog_from_file_dialog, 150, 0x00},
    {build_dialog_from_file_dialog, 151, 0x00}, {build_dialog_from_file_dialog, 152, 0x00},
    {build_dialog_from_file_dialog, 153, 0x01}, {build_dialog_from_file_dialog, 154, 0x01},
    {build_dialog_from_file_dialog, 155, 0x4d}, {build_dialog_from_file_dialog, 156, 0x00},
    {build_dialog_from_file_dialog, 157, 0x00}, {build_dialog_from_file_dialog, 158, 0x00},
    {build_dialog_from_file_dialog, 159, 0x01}, {build_dialog_from_file_dialog, 160, 0x01},
};

enum BuildDialogFromFileCalled : uint8_t {
    build_dialog_from_file_calls_construct,
    build_dialog_from_file_calls_commit,
    build_dialog_from_file_calls_brush
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildDialogFromFileCall {
    BuildDialogFromFileCalled called{};
    uint8_t argument_count{};
    BuildDialogFromFileRef arguments[5]{};
    BuildDialogFromFileRef result{};
};

inline constexpr BuildDialogFromFileCall build_dialog_from_file_calls[] = {
    {build_dialog_from_file_calls_construct, 1, {{build_dialog_from_file_dialog, 0}}, {-1, 0}},
    {build_dialog_from_file_calls_commit,
     2,
     {{build_dialog_from_file_dialog, 0}, {build_dialog_from_file_title, 0}},
     {-1, 0}},
    {build_dialog_from_file_calls_brush,
     5,
     {{build_dialog_from_file_dialog, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}},
     {-1, 77}},
};
// End of reference cases jyknyxqgkk.

// Reference cases, generated: set tzzznhywxp, 1 case. Do not edit by hand.
enum UiSubmitHelpLineBuffer : int8_t {
    ui_submit_help_line_panel,
    ui_submit_help_line_title,
    ui_submit_help_line_caption
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiSubmitHelpLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiSubmitHelpLineCase {
    const char* name{};
    UiSubmitHelpLineRef self{};
    UiSubmitHelpLineRef path{};
    uint32_t flag{};
    /// Index into ui_submit_help_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_submit_help_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiSubmitHelpLineCase ui_submit_help_line_cases[] = {
    {"plain", {ui_submit_help_line_panel, 0}, {ui_submit_help_line_title, 0}, 0u, 0, 1, 0, 17},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiSubmitHelpLineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiSubmitHelpLineChange ui_submit_help_line_changes[] = {
    {ui_submit_help_line_panel, 20, 0x01},
};

enum UiSubmitHelpLineCalled : uint8_t {
    ui_submit_help_line_calls_read_screen,
    ui_submit_help_line_calls_prepare,
    ui_submit_help_line_calls_load_panel,
    ui_submit_help_line_calls_find,
    ui_submit_help_line_calls_active,
    ui_submit_help_line_calls_lock,
    ui_submit_help_line_calls_acquire,
    ui_submit_help_line_calls_caption,
    ui_submit_help_line_calls_token,
    ui_submit_help_line_calls_reserve,
    ui_submit_help_line_calls_free,
    ui_submit_help_line_calls_clear,
    ui_submit_help_line_calls_release,
    ui_submit_help_line_calls_close_file
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiSubmitHelpLineCall {
    UiSubmitHelpLineCalled called{};
    uint8_t argument_count{};
    UiSubmitHelpLineRef arguments[3]{};
    UiSubmitHelpLineRef result{};
};

inline constexpr UiSubmitHelpLineCall ui_submit_help_line_calls[] = {
    {ui_submit_help_line_calls_read_screen, 2, {{-2, 0}, {ui_submit_help_line_title, 0}}, {-1, 0}},
    {ui_submit_help_line_calls_prepare, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {ui_submit_help_line_calls_load_panel, 2, {{ui_submit_help_line_panel, 0}, {-1, 0}}, {-1, 0}},
    {ui_submit_help_line_calls_find,
     3,
     {{ui_submit_help_line_panel, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {ui_submit_help_line_calls_active, 2, {{ui_submit_help_line_panel, 0}, {-1, 0}}, {-1, 0}},
    {ui_submit_help_line_calls_lock, 1, {{ui_submit_help_line_panel, 0}}, {-1, 0}},
    {ui_submit_help_line_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {ui_submit_help_line_calls_caption,
     3,
     {{-1, 0}, {-1, 2779096485}, {-2, 0}},
     {ui_submit_help_line_caption, 0}},
    {ui_submit_help_line_calls_token,
     2,
     {{-3, 0}, {ui_submit_help_line_caption, 0}},
     {ui_submit_help_line_caption, 0}},
    {ui_submit_help_line_calls_reserve,
     3,
     {{ui_submit_help_line_panel, 121}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {ui_submit_help_line_calls_token,
     2,
     {{-3, 0}, {ui_submit_help_line_caption, 0}},
     {ui_submit_help_line_caption, 0}},
    {ui_submit_help_line_calls_reserve,
     3,
     {{ui_submit_help_line_panel, 137}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {ui_submit_help_line_calls_free, 1, {{ui_submit_help_line_caption, 0}}, {-1, 0}},
    {ui_submit_help_line_calls_clear, 2, {{ui_submit_help_line_panel, 0}, {-1, 0}}, {-1, 0}},
    {ui_submit_help_line_calls_lock, 1, {{ui_submit_help_line_panel, 0}}, {-1, 0}},
    {ui_submit_help_line_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {ui_submit_help_line_calls_close_file, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases tzzznhywxp.

// Reference cases, generated: set xnjmtvnzqn, 1 case. Do not edit by hand.
enum UiCommitHelpTextBuffer : int8_t {
    ui_commit_help_text_dialog,
    ui_commit_help_text_title,
    ui_commit_help_text_caption
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiCommitHelpTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiCommitHelpTextCase {
    const char* name{};
    UiCommitHelpTextRef self{};
    UiCommitHelpTextRef path{};
    uint32_t open_count{};
    uint32_t counted{};
    bool open_count_written{};
    uint32_t open_count_after{};
    bool counted_written{};
    uint32_t counted_after{};
    /// Index into ui_commit_help_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiCommitHelpTextCase ui_commit_help_text_cases[] = {
    {"plain",
     {ui_commit_help_text_dialog, 0},
     {ui_commit_help_text_title, 0},
     5u,
     7u,
     true,
     6u,
     false,
     0,
     0,
     20},
};

enum UiCommitHelpTextCalled : uint8_t {
    ui_commit_help_text_calls_hold,
    ui_commit_help_text_calls_read_screen,
    ui_commit_help_text_calls_prepare,
    ui_commit_help_text_calls_load_dialog,
    ui_commit_help_text_calls_find,
    ui_commit_help_text_calls_active,
    ui_commit_help_text_calls_count,
    ui_commit_help_text_calls_lock,
    ui_commit_help_text_calls_acquire,
    ui_commit_help_text_calls_caption,
    ui_commit_help_text_calls_token,
    ui_commit_help_text_calls_reserve,
    ui_commit_help_text_calls_free,
    ui_commit_help_text_calls_clear,
    ui_commit_help_text_calls_release,
    ui_commit_help_text_calls_close_file,
    ui_commit_help_text_calls_apply
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiCommitHelpTextCall {
    UiCommitHelpTextCalled called{};
    uint8_t argument_count{};
    UiCommitHelpTextRef arguments[3]{};
    UiCommitHelpTextRef result{};
};

inline constexpr UiCommitHelpTextCall ui_commit_help_text_calls[] = {
    {ui_commit_help_text_calls_hold, 2, {{-2, 0}, {-1, 20}}, {-1, 0}},
    {ui_commit_help_text_calls_read_screen, 2, {{-2, 0}, {ui_commit_help_text_title, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_prepare, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_load_dialog, 2, {{ui_commit_help_text_dialog, 0}, {-1, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_find,
     3,
     {{ui_commit_help_text_dialog, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {ui_commit_help_text_calls_active, 2, {{ui_commit_help_text_dialog, 0}, {-1, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_count, 1, {{ui_commit_help_text_dialog, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_lock, 1, {{ui_commit_help_text_dialog, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_caption,
     3,
     {{-1, 0}, {-1, 0}, {-2, 0}},
     {ui_commit_help_text_caption, 0}},
    {ui_commit_help_text_calls_token,
     2,
     {{-3, 0}, {ui_commit_help_text_caption, 0}},
     {ui_commit_help_text_caption, 0}},
    {ui_commit_help_text_calls_reserve,
     3,
     {{ui_commit_help_text_dialog, 121}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {ui_commit_help_text_calls_token,
     2,
     {{-3, 0}, {ui_commit_help_text_caption, 0}},
     {ui_commit_help_text_caption, 0}},
    {ui_commit_help_text_calls_reserve,
     3,
     {{ui_commit_help_text_dialog, 137}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {ui_commit_help_text_calls_free, 1, {{ui_commit_help_text_caption, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_clear, 2, {{ui_commit_help_text_dialog, 0}, {-1, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_lock, 1, {{ui_commit_help_text_dialog, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_close_file, 1, {{-2, 0}}, {-1, 0}},
    {ui_commit_help_text_calls_apply, 2, {{-2, 0}, {ui_commit_help_text_dialog, 137}}, {-1, 0}},
};
// End of reference cases xnjmtvnzqn.

// Reference cases, generated: set hqpmtzhxvg, 1 case. Do not edit by hand.
enum OpenWidgetFileBuffer : int8_t {
    open_widget_file_widget,
    open_widget_file_title,
    open_widget_file_file
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenWidgetFileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenWidgetFileCase {
    const char* name{};
    OpenWidgetFileRef self{};
    OpenWidgetFileRef path{};
    OpenWidgetFileRef result{};
    /// Index into open_widget_file_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_widget_file_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenWidgetFileCase open_widget_file_cases[] = {
    {"empty",
     {open_widget_file_widget, 0},
     {open_widget_file_title, 0},
     {open_widget_file_widget, 0},
     0,
     4,
     0,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenWidgetFileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenWidgetFileChange open_widget_file_changes[] = {
    {open_widget_file_widget, 0, 0x00},
    {open_widget_file_widget, 1, 0x00},
    {open_widget_file_widget, 2, 0x00},
    {open_widget_file_widget, 3, 0x00},
};

enum OpenWidgetFileCalled : uint8_t {
    open_widget_file_calls_read_screen,
    open_widget_file_calls_build,
    open_widget_file_calls_close_file
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenWidgetFileCall {
    OpenWidgetFileCalled called{};
    uint8_t argument_count{};
    OpenWidgetFileRef arguments[2]{};
    OpenWidgetFileRef result{};
};

inline constexpr OpenWidgetFileCall open_widget_file_calls[] = {
    {open_widget_file_calls_read_screen, 2, {{-2, 0}, {open_widget_file_title, 0}}, {-1, 0}},
    {open_widget_file_calls_build, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {open_widget_file_calls_close_file, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases hqpmtzhxvg.

// Reference cases, generated: set pgmkwwvhmz, 1 case. Do not edit by hand.
enum BuildGroupBoxBuffer : int8_t { build_group_box_group, build_group_box_title };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildGroupBoxRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildGroupBoxCase {
    const char* name{};
    BuildGroupBoxRef self{};
    BuildGroupBoxRef path{};
    BuildGroupBoxRef result{};
    /// Index into build_group_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_group_box_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildGroupBoxCase build_group_box_cases[] = {
    {"empty",
     {build_group_box_group, 0},
     {build_group_box_title, 0},
     {build_group_box_group, 0},
     0,
     5,
     0,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildGroupBoxChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildGroupBoxChange build_group_box_changes[] = {
    {build_group_box_group, 0, 0x10},
    {build_group_box_group, 1, 0x54},
    {build_group_box_group, 2, 0xdf},
    {build_group_box_group, 3, 0x00},
    {build_group_box_group, 20, 0x01},
};

enum BuildGroupBoxCalled : uint8_t {
    build_group_box_calls_construct,
    build_group_box_calls_open_file,
    build_group_box_calls_prepare,
    build_group_box_calls_load,
    build_group_box_calls_active,
    build_group_box_calls_close_file
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildGroupBoxCall {
    BuildGroupBoxCalled called{};
    uint8_t argument_count{};
    BuildGroupBoxRef arguments[2]{};
    BuildGroupBoxRef result{};
};

inline constexpr BuildGroupBoxCall build_group_box_calls[] = {
    {build_group_box_calls_construct, 1, {{build_group_box_group, 0}}, {-1, 0}},
    {build_group_box_calls_open_file, 2, {{-2, 0}, {build_group_box_title, 0}}, {-1, 0}},
    {build_group_box_calls_prepare, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {build_group_box_calls_load, 2, {{build_group_box_group, 0}, {-1, 0}}, {-1, 0}},
    {build_group_box_calls_active, 2, {{build_group_box_group, 0}, {-1, 0}}, {-1, 0}},
    {build_group_box_calls_close_file, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases pgmkwwvhmz.

// Reference cases, generated: set gqqwwhzpnm, 1 case. Do not edit by hand.
enum BuildHelpStaticBuffer : int8_t {
    build_help_static_created,
    build_help_static_source,
    build_help_static_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildHelpStaticRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildHelpStaticCase {
    const char* name{};
    BuildHelpStaticRef self{};
    BuildHelpStaticRef replaced{};
    BuildHelpStaticRef source_methods{};
    BuildHelpStaticRef result{};
    /// Index into build_help_static_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_help_static_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildHelpStaticCase build_help_static_cases[] = {
    {"live",
     {build_help_static_created, 0},
     {build_help_static_source, 0},
     {build_help_static_table, 0},
     {build_help_static_created, 0},
     0,
     4,
     0,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildHelpStaticChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildHelpStaticChange build_help_static_changes[] = {
    {build_help_static_created, 0, 0x10},
    {build_help_static_created, 1, 0x3d},
    {build_help_static_created, 2, 0xcd},
    {build_help_static_created, 3, 0x00},
};

enum BuildHelpStaticCalled : uint8_t {
    build_help_static_calls_construct,
    build_help_static_calls_arm,
    build_help_static_calls_mode,
    build_help_static_calls_tie,
    build_help_static_calls_prepare,
    build_help_static_calls_load,
    build_help_static_calls_active,
    build_help_static_calls_name,
    build_help_static_calls_show,
    build_help_static_calls_destroy,
    build_help_static_calls_finish,
    build_help_static_calls_drop
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildHelpStaticCall {
    BuildHelpStaticCalled called{};
    uint8_t argument_count{};
    BuildHelpStaticRef arguments[3]{};
    BuildHelpStaticRef result{};
};

inline constexpr BuildHelpStaticCall build_help_static_calls[] = {
    {build_help_static_calls_construct, 1, {{build_help_static_created, 0}}, {-1, 0}},
    {build_help_static_calls_arm, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {build_help_static_calls_mode, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {build_help_static_calls_tie, 3, {{-1, 92}, {-2, 0}, {build_help_static_source, 0}}, {-1, 0}},
    {build_help_static_calls_prepare, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {build_help_static_calls_load, 2, {{build_help_static_created, 0}, {-2, 0}}, {-1, 0}},
    {build_help_static_calls_active, 2, {{build_help_static_created, 0}, {-1, 0}}, {-1, 0}},
    {build_help_static_calls_name, 3, {{build_help_static_created, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_help_static_calls_show, 1, {{build_help_static_source, 0}}, {-1, 0}},
    {build_help_static_calls_destroy, 2, {{build_help_static_source, 0}, {-1, 1}}, {-1, 0}},
    {build_help_static_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {build_help_static_calls_drop, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases gqqwwhzpnm.

// Reference cases, generated: set svxpsmktjn, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenSurrenderOnceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenSurrenderOnceCase {
    const char* name{};
    uint32_t choice{};
    /// Index into open_surrender_once_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenSurrenderOnceCase open_surrender_once_cases[] = {
    {"closed", 0u, 0, 1},
};

enum OpenSurrenderOnceCalled : uint8_t { open_surrender_once_calls_take };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenSurrenderOnceCall {
    OpenSurrenderOnceCalled called{};
    uint8_t argument_count{};
    OpenSurrenderOnceRef arguments[1]{};
    OpenSurrenderOnceRef result{};
};

inline constexpr OpenSurrenderOnceCall open_surrender_once_calls[] = {
    {open_surrender_once_calls_take, 1, {{-1, 184}}, {-1, 0}},
};
// End of reference cases svxpsmktjn.

// Reference cases, generated: set qvtjrgxptx, 1 case. Do not edit by hand.
enum UiConfirmSurrenderBuffer : int8_t { ui_confirm_surrender_dialog, ui_confirm_surrender_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiConfirmSurrenderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiConfirmSurrenderCase {
    const char* name{};
    UiConfirmSurrenderRef self{};
    uint32_t choice{};
    UiConfirmSurrenderRef game_ptr{};
    uint8_t surrender_open{};
    uint32_t surrender_choice{};
    UiConfirmSurrenderRef result{};
    bool surrender_open_written{};
    uint8_t surrender_open_after{};
    bool surrender_choice_written{};
    uint32_t surrender_choice_after{};
    /// Index into ui_confirm_surrender_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_confirm_surrender_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiConfirmSurrenderCase ui_confirm_surrender_cases[] = {
    {"other",
     {ui_confirm_surrender_dialog, 0},
     2u,
     {ui_confirm_surrender_game, 0},
     0u,
     0u,
     {ui_confirm_surrender_dialog, 0},
     true,
     1u,
     true,
     2u,
     0,
     13,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiConfirmSurrenderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiConfirmSurrenderChange ui_confirm_surrender_changes[] = {
    {ui_confirm_surrender_dialog, 0, 0x10},
    {ui_confirm_surrender_dialog, 1, 0x39},
    {ui_confirm_surrender_dialog, 2, 0xb6},
    {ui_confirm_surrender_dialog, 3, 0x00},
    {ui_confirm_surrender_dialog, 161, 0x00},
    {ui_confirm_surrender_dialog, 171, 0x00},
    {ui_confirm_surrender_dialog, 172, 0x00},
    {ui_confirm_surrender_dialog, 173, 0x00},
    {ui_confirm_surrender_dialog, 174, 0x00},
    {ui_confirm_surrender_dialog, 175, 0x00},
    {ui_confirm_surrender_dialog, 176, 0x00},
    {ui_confirm_surrender_dialog, 177, 0x00},
    {ui_confirm_surrender_dialog, 178, 0x00},
};

enum UiConfirmSurrenderCalled : uint8_t { ui_confirm_surrender_calls_empty_dialog };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiConfirmSurrenderCall {
    UiConfirmSurrenderCalled called{};
    uint8_t argument_count{};
    UiConfirmSurrenderRef arguments[4]{};
    UiConfirmSurrenderRef result{};
};

inline constexpr UiConfirmSurrenderCall ui_confirm_surrender_calls[] = {
    {ui_confirm_surrender_calls_empty_dialog,
     4,
     {{ui_confirm_surrender_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {-1, 0}},
};
// End of reference cases qvtjrgxptx.

// Reference cases, generated: set qjttppytqy, 1 case. Do not edit by hand.
enum UiBindInterfaceOptionsBuffer : int8_t {
    ui_bind_interface_options_page,
    ui_bind_interface_options_owner,
    ui_bind_interface_options_control
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiBindInterfaceOptionsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiBindInterfaceOptionsCase {
    const char* name{};
    UiBindInterfaceOptionsRef self{};
    UiBindInterfaceOptionsRef parent{};
    uint32_t options{};
    UiBindInterfaceOptionsRef result{};
    /// Index into ui_bind_interface_options_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_bind_interface_options_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiBindInterfaceOptionsCase ui_bind_interface_options_cases[] = {
    {"bound",
     {ui_bind_interface_options_page, 0},
     {ui_bind_interface_options_owner, 0},
     8u,
     {ui_bind_interface_options_page, 0},
     0,
     75,
     0,
     20},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiBindInterfaceOptionsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiBindInterfaceOptionsChange ui_bind_interface_options_changes[] = {
    {ui_bind_interface_options_page, 0, 0x10},      {ui_bind_interface_options_page, 1, 0x6a},
    {ui_bind_interface_options_page, 2, 0xa6},      {ui_bind_interface_options_page, 3, 0x00},
    {ui_bind_interface_options_page, 121, 0x38},    {ui_bind_interface_options_page, 125, 0x00},
    {ui_bind_interface_options_page, 126, 0x00},    {ui_bind_interface_options_page, 127, 0x00},
    {ui_bind_interface_options_page, 128, 0x00},    {ui_bind_interface_options_page, 129, 0x00},
    {ui_bind_interface_options_page, 130, 0x00},    {ui_bind_interface_options_page, 131, 0x00},
    {ui_bind_interface_options_page, 132, 0x00},    {ui_bind_interface_options_page, 133, 0x00},
    {ui_bind_interface_options_page, 134, 0x00},    {ui_bind_interface_options_page, 135, 0x00},
    {ui_bind_interface_options_page, 136, 0x00},    {ui_bind_interface_options_page, 137, 0x38},
    {ui_bind_interface_options_page, 141, 0x00},    {ui_bind_interface_options_page, 142, 0x00},
    {ui_bind_interface_options_page, 143, 0x00},    {ui_bind_interface_options_page, 144, 0x00},
    {ui_bind_interface_options_page, 145, 0x00},    {ui_bind_interface_options_page, 146, 0x00},
    {ui_bind_interface_options_page, 147, 0x00},    {ui_bind_interface_options_page, 148, 0x00},
    {ui_bind_interface_options_page, 149, 0x00},    {ui_bind_interface_options_page, 150, 0x00},
    {ui_bind_interface_options_page, 151, 0x00},    {ui_bind_interface_options_page, 152, 0x00},
    {ui_bind_interface_options_page, 153, 0x08},    {ui_bind_interface_options_page, 154, 0x00},
    {ui_bind_interface_options_page, 155, 0x00},    {ui_bind_interface_options_page, 156, 0x00},
    {ui_bind_interface_options_page, 157, 0x00},    {ui_bind_interface_options_page, 158, 0x12},
    {ui_bind_interface_options_page, 159, 0x00},    {ui_bind_interface_options_page, 160, 0x38},
    {ui_bind_interface_options_page, 161, 0x00},    {ui_bind_interface_options_page, 162, 0x12},
    {ui_bind_interface_options_page, 163, 0x00},    {ui_bind_interface_options_page, 164, 0x38},
    {ui_bind_interface_options_page, 165, 0x00},    {ui_bind_interface_options_page, 166, 0x12},
    {ui_bind_interface_options_page, 167, 0x00},    {ui_bind_interface_options_page, 168, 0x38},
    {ui_bind_interface_options_page, 169, 0x00},    {ui_bind_interface_options_page, 170, 0x12},
    {ui_bind_interface_options_page, 171, 0x00},    {ui_bind_interface_options_page, 172, 0x38},
    {ui_bind_interface_options_page, 173, 0x00},    {ui_bind_interface_options_page, 174, 0x12},
    {ui_bind_interface_options_page, 175, 0x00},    {ui_bind_interface_options_page, 176, 0x38},
    {ui_bind_interface_options_page, 177, 0x00},    {ui_bind_interface_options_page, 178, 0x12},
    {ui_bind_interface_options_page, 179, 0x00},    {ui_bind_interface_options_page, 180, 0x38},
    {ui_bind_interface_options_page, 181, 0x00},    {ui_bind_interface_options_page, 182, 0x12},
    {ui_bind_interface_options_page, 183, 0x00},    {ui_bind_interface_options_page, 184, 0x38},
    {ui_bind_interface_options_page, 185, 0x00},    {ui_bind_interface_options_page, 186, 0x12},
    {ui_bind_interface_options_page, 187, 0x00},    {ui_bind_interface_options_page, 188, 0x38},
    {ui_bind_interface_options_page, 189, 0x00},    {ui_bind_interface_options_page, 190, 0x12},
    {ui_bind_interface_options_page, 191, 0x00},    {ui_bind_interface_options_page, 192, 0x38},
    {ui_bind_interface_options_page, 193, 0x00},    {ui_bind_interface_options_page, 194, 0x12},
    {ui_bind_interface_options_page, 195, 0x00},    {ui_bind_interface_options_page, 196, 0x38},
    {ui_bind_interface_options_control, 129, 0x01},
};

enum UiBindInterfaceOptionsCalled : uint8_t {
    ui_bind_interface_options_calls_construct,
    ui_bind_interface_options_calls_submit,
    ui_bind_interface_options_calls_find,
    ui_bind_interface_options_calls_active,
    ui_bind_interface_options_calls_place,
    ui_bind_interface_options_calls_maximum,
    ui_bind_interface_options_calls_labels
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiBindInterfaceOptionsCall {
    UiBindInterfaceOptionsCalled called{};
    uint8_t argument_count{};
    UiBindInterfaceOptionsRef arguments[3]{};
    UiBindInterfaceOptionsRef result{};
};

inline constexpr UiBindInterfaceOptionsCall ui_bind_interface_options_calls[] = {
    {ui_bind_interface_options_calls_construct, 1, {{ui_bind_interface_options_page, 0}}, {-1, 0}},
    {ui_bind_interface_options_calls_submit,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-1, 1}},
     {-1, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_owner, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_active,
     2,
     {{ui_bind_interface_options_page, 0}, {ui_bind_interface_options_control, 0}},
     {-1, 0}},
    {ui_bind_interface_options_calls_place,
     3,
     {{ui_bind_interface_options_page, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_find,
     3,
     {{ui_bind_interface_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_bind_interface_options_control, 0}},
    {ui_bind_interface_options_calls_maximum,
     2,
     {{ui_bind_interface_options_control, 0}, {-1, 20}},
     {-1, 0}},
    {ui_bind_interface_options_calls_maximum,
     2,
     {{ui_bind_interface_options_control, 0}, {-1, 63}},
     {-1, 0}},
    {ui_bind_interface_options_calls_maximum,
     2,
     {{ui_bind_interface_options_control, 0}, {-1, 20}},
     {-1, 0}},
    {ui_bind_interface_options_calls_maximum,
     2,
     {{ui_bind_interface_options_control, 0}, {-1, 20}},
     {-1, 0}},
    {ui_bind_interface_options_calls_labels, 1, {{ui_bind_interface_options_page, 0}}, {-1, 0}},
};
// End of reference cases qjttppytqy.

// Reference cases, generated: set xhpsrgmjtn, 1 case. Do not edit by hand.
enum UiOpenSoundOptionsBuffer : int8_t {
    ui_open_sound_options_page,
    ui_open_sound_options_owner,
    ui_open_sound_options_control
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiOpenSoundOptionsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiOpenSoundOptionsCase {
    const char* name{};
    UiOpenSoundOptionsRef self{};
    UiOpenSoundOptionsRef parent{};
    uint32_t options{};
    UiOpenSoundOptionsRef result{};
    /// Index into ui_open_sound_options_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_open_sound_options_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiOpenSoundOptionsCase ui_open_sound_options_cases[] = {
    {"bound",
     {ui_open_sound_options_page, 0},
     {ui_open_sound_options_owner, 0},
     9u,
     {ui_open_sound_options_page, 0},
     0,
     59,
     0,
     11},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiOpenSoundOptionsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiOpenSoundOptionsChange ui_open_sound_options_changes[] = {
    {ui_open_sound_options_page, 0, 0x10},      {ui_open_sound_options_page, 1, 0x48},
    {ui_open_sound_options_page, 2, 0xa9},      {ui_open_sound_options_page, 3, 0x00},
    {ui_open_sound_options_page, 121, 0x38},    {ui_open_sound_options_page, 125, 0x00},
    {ui_open_sound_options_page, 126, 0x00},    {ui_open_sound_options_page, 127, 0x00},
    {ui_open_sound_options_page, 128, 0x00},    {ui_open_sound_options_page, 129, 0x00},
    {ui_open_sound_options_page, 130, 0x00},    {ui_open_sound_options_page, 131, 0x00},
    {ui_open_sound_options_page, 132, 0x00},    {ui_open_sound_options_page, 133, 0x00},
    {ui_open_sound_options_page, 134, 0x00},    {ui_open_sound_options_page, 135, 0x00},
    {ui_open_sound_options_page, 136, 0x00},    {ui_open_sound_options_page, 137, 0x38},
    {ui_open_sound_options_page, 141, 0x00},    {ui_open_sound_options_page, 142, 0x00},
    {ui_open_sound_options_page, 143, 0x00},    {ui_open_sound_options_page, 144, 0x00},
    {ui_open_sound_options_page, 145, 0x00},    {ui_open_sound_options_page, 146, 0x00},
    {ui_open_sound_options_page, 147, 0x00},    {ui_open_sound_options_page, 148, 0x00},
    {ui_open_sound_options_page, 149, 0x00},    {ui_open_sound_options_page, 150, 0x00},
    {ui_open_sound_options_page, 151, 0x00},    {ui_open_sound_options_page, 152, 0x00},
    {ui_open_sound_options_page, 153, 0x09},    {ui_open_sound_options_page, 154, 0x00},
    {ui_open_sound_options_page, 155, 0x00},    {ui_open_sound_options_page, 156, 0x00},
    {ui_open_sound_options_page, 157, 0x00},    {ui_open_sound_options_page, 158, 0x12},
    {ui_open_sound_options_page, 159, 0x00},    {ui_open_sound_options_page, 160, 0x38},
    {ui_open_sound_options_page, 161, 0x00},    {ui_open_sound_options_page, 162, 0x12},
    {ui_open_sound_options_page, 163, 0x00},    {ui_open_sound_options_page, 164, 0x38},
    {ui_open_sound_options_page, 165, 0x00},    {ui_open_sound_options_page, 166, 0x12},
    {ui_open_sound_options_page, 167, 0x00},    {ui_open_sound_options_page, 168, 0x38},
    {ui_open_sound_options_page, 169, 0x00},    {ui_open_sound_options_page, 170, 0x12},
    {ui_open_sound_options_page, 171, 0x00},    {ui_open_sound_options_page, 172, 0x38},
    {ui_open_sound_options_page, 173, 0x00},    {ui_open_sound_options_page, 174, 0x00},
    {ui_open_sound_options_page, 175, 0x80},    {ui_open_sound_options_page, 176, 0x42},
    {ui_open_sound_options_page, 177, 0x00},    {ui_open_sound_options_page, 178, 0x00},
    {ui_open_sound_options_page, 179, 0xc8},    {ui_open_sound_options_page, 180, 0x42},
    {ui_open_sound_options_control, 129, 0x01},
};

enum UiOpenSoundOptionsCalled : uint8_t {
    ui_open_sound_options_calls_construct,
    ui_open_sound_options_calls_submit,
    ui_open_sound_options_calls_find,
    ui_open_sound_options_calls_active,
    ui_open_sound_options_calls_place,
    ui_open_sound_options_calls_maximum,
    ui_open_sound_options_calls_refresh
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiOpenSoundOptionsCall {
    UiOpenSoundOptionsCalled called{};
    uint8_t argument_count{};
    UiOpenSoundOptionsRef arguments[3]{};
    UiOpenSoundOptionsRef result{};
};

inline constexpr UiOpenSoundOptionsCall ui_open_sound_options_calls[] = {
    {ui_open_sound_options_calls_construct, 1, {{ui_open_sound_options_page, 0}}, {-1, 0}},
    {ui_open_sound_options_calls_submit,
     3,
     {{ui_open_sound_options_page, 0}, {-3, 0}, {-1, 1}},
     {-1, 0}},
    {ui_open_sound_options_calls_find,
     3,
     {{ui_open_sound_options_owner, 0}, {-3, 0}, {-3, 0}},
     {ui_open_sound_options_control, 0}},
    {ui_open_sound_options_calls_active,
     2,
     {{ui_open_sound_options_page, 0}, {ui_open_sound_options_control, 0}},
     {-1, 0}},
    {ui_open_sound_options_calls_place,
     3,
     {{ui_open_sound_options_page, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ui_open_sound_options_calls_find,
     3,
     {{ui_open_sound_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_open_sound_options_control, 0}},
    {ui_open_sound_options_calls_find,
     3,
     {{ui_open_sound_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_open_sound_options_control, 0}},
    {ui_open_sound_options_calls_find,
     3,
     {{ui_open_sound_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_open_sound_options_control, 0}},
    {ui_open_sound_options_calls_find,
     3,
     {{ui_open_sound_options_page, 0}, {-3, 0}, {-3, 0}},
     {ui_open_sound_options_control, 0}},
    {ui_open_sound_options_calls_maximum,
     2,
     {{ui_open_sound_options_control, 0}, {-1, 100}},
     {-1, 0}},
    {ui_open_sound_options_calls_refresh, 1, {{ui_open_sound_options_page, 0}}, {-1, 0}},
};
// End of reference cases xhpsrgmjtn.

// Reference cases, generated: set ktzswpnhjg, 1 case. Do not edit by hand.
enum BuildKeyBindingsBuffer : int8_t { build_key_bindings_page, build_key_bindings_control };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildKeyBindingsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildKeyBindingsCase {
    const char* name{};
    BuildKeyBindingsRef self{};
    uint32_t parent{};
    BuildKeyBindingsRef result{};
    /// Index into build_key_bindings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_key_bindings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildKeyBindingsCase build_key_bindings_cases[] = {
    {"empty", {build_key_bindings_page, 0}, 0u, {build_key_bindings_page, 0}, 0, 18, 0, 14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildKeyBindingsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildKeyBindingsChange build_key_bindings_changes[] = {
    {build_key_bindings_page, 0, 0x10},
    {build_key_bindings_page, 1, 0x78},
    {build_key_bindings_page, 2, 0xd1},
    {build_key_bindings_page, 3, 0x00},
    {build_key_bindings_page, 153, 0x10},
    {build_key_bindings_page, 154, 0x9d},
    {build_key_bindings_page, 155, 0xd9},
    {build_key_bindings_page, 156, 0x00},
    {build_key_bindings_page, 161, 0x10},
    {build_key_bindings_page, 162, 0xb3},
    {build_key_bindings_page, 163, 0xab},
    {build_key_bindings_page, 164, 0x00},
    {build_key_bindings_page, 245, 0x10},
    {build_key_bindings_page, 246, 0xd3},
    {build_key_bindings_page, 247, 0xbf},
    {build_key_bindings_page, 248, 0x00},
    {build_key_bindings_control, 23, 0x01},
    {build_key_bindings_control, 150, 0x01},
};

enum BuildKeyBindingsCalled : uint8_t {
    build_key_bindings_calls_panel,
    build_key_bindings_calls_arm,
    build_key_bindings_calls_open_arm,
    build_key_bindings_calls_mode,
    build_key_bindings_calls_find,
    build_key_bindings_calls_active,
    build_key_bindings_calls_place,
    build_key_bindings_calls_tie,
    build_key_bindings_calls_prepare_list,
    build_key_bindings_calls_count,
    build_key_bindings_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildKeyBindingsCall {
    BuildKeyBindingsCalled called{};
    uint8_t argument_count{};
    BuildKeyBindingsRef arguments[3]{};
    BuildKeyBindingsRef result{};
};

inline constexpr BuildKeyBindingsCall build_key_bindings_calls[] = {
    {build_key_bindings_calls_panel, 3, {{build_key_bindings_page, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {build_key_bindings_calls_arm, 1, {{build_key_bindings_page, 245}}, {-1, 0}},
    {build_key_bindings_calls_open_arm,
     3,
     {{build_key_bindings_page, 153}, {build_key_bindings_page, 165}, {-1, 0}},
     {-1, 0}},
    {build_key_bindings_calls_mode, 2, {{build_key_bindings_page, 165}, {-1, 0}}, {-1, 0}},
    {build_key_bindings_calls_find,
     3,
     {{-1, 0}, {-3, 0}, {-3, 0}},
     {build_key_bindings_control, 0}},
    {build_key_bindings_calls_active,
     2,
     {{build_key_bindings_page, 0}, {build_key_bindings_control, 0}},
     {-1, 0}},
    {build_key_bindings_calls_place, 3, {{build_key_bindings_page, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_key_bindings_calls_find,
     3,
     {{build_key_bindings_page, 0}, {-3, 0}, {-3, 0}},
     {build_key_bindings_control, 0}},
    {build_key_bindings_calls_tie,
     3,
     {{build_key_bindings_page, 0},
      {build_key_bindings_page, 161},
      {build_key_bindings_control, 0}},
     {-1, 0}},
    {build_key_bindings_calls_find,
     3,
     {{build_key_bindings_control, 0}, {-3, 0}, {-3, 0}},
     {build_key_bindings_control, 0}},
    {build_key_bindings_calls_find,
     3,
     {{build_key_bindings_page, 0}, {-3, 0}, {-3, 0}},
     {build_key_bindings_control, 0}},
    {build_key_bindings_calls_prepare_list, 1, {{build_key_bindings_control, 0}}, {-1, 0}},
    {build_key_bindings_calls_count, 1, {{-1, 0}}, {-1, 0}},
    {build_key_bindings_calls_finish, 2, {{build_key_bindings_control, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases ktzswpnhjg.

struct Note {
    const char* name = nullptr;
    int32_t a = 0;
    int32_t b = 0;
    int32_t c = 0;
    int32_t d = 0;
    std::string text;
};

struct Stage {
    std::vector<Note> notes;
    std::vector<std::vector<char>> blocks;
    std::vector<int> parent_returns;
    int parent_at = 0;
    uint32_t file_bytes = 4;
    bool stream_fails = false;
    oa_ref32 hold_return = 77;
    oa_ref32 brush_return = 8;
    oa_ref32 query_return = 55;
    const char* caption = "";
    int32_t command_result = 42;
    uint8_t launched = 0;
    screens::SessionView* session = nullptr;
    uint8_t key_status = 0;
    int32_t key_rows = 0;
    std::vector<const char*> phrases;
    std::vector<const char*> key_labels;
    std::vector<kd::KingdomsWindow*> found;
    screens::WindowStack stack{};
    bool have_stack = true;
    oa_ref32 owner = 3;
    oa_ref32 asked = 4;
    screens::HelpPrefix* menu_page = nullptr;
    screens::ConfirmDialog* surrender = nullptr;
    kd::KingdomsWindow* made_static = nullptr;
    kd::KingdomsWindow* made_row = nullptr;
    screens::InterfaceChoices* choices = nullptr;
    screens::SoundChoices* sound = nullptr;
    const char* hit = "";
    bool miss_message = false;
    kd::KingdomsWindow dummy{};
    kd::KingdomsWindow* guide = nullptr;
    kd::KingdomsWindow* templ = nullptr;
    kd::KingdomsWindow* function_label = nullptr;
    kd::KingdomsWindow* list_window = nullptr;
    kd::KingdomsWindow* key_window = nullptr;
    kd::KingdomsWindow* message = nullptr;
    kd::KingdomsWindow* help_found = nullptr;
    bool echo_lookup = false;
    std::vector<std::pair<std::string, std::string>> dictionary;
    uint8_t posted[40]{};
    uint32_t posted_token = 0;
    int posted_n = 0;
    char* measure_text = nullptr;
    const char* measured = nullptr;
    const char* past_phrase = nullptr;
    int active_fd = -1;
    std::vector<std::string> text_store;
    std::vector<std::string> phrase_store;
    std::array<oa_ref32, 21> cursor_table{};
};

Stage* stage_of(void* context) {
    return static_cast<Stage*>(context);
}

void note(
    Stage* stage,
    const char* name,
    int32_t a = 0,
    int32_t b = 0,
    int32_t c = 0,
    int32_t d = 0,
    const char* text = nullptr
) {
    stage->notes.push_back(Note{name, a, b, c, d, text == nullptr ? "" : text});
}

int count_named(const Stage& stage, const char* name) {
    int count = 0;
    for (const auto& item : stage.notes)
        if (std::strcmp(item.name, name) == 0)
            ++count;
    return count;
}

const Note* named_at(const Stage& stage, const char* name, int index) {
    int seen = 0;
    for (const auto& item : stage.notes) {
        if (std::strcmp(item.name, name) != 0)
            continue;
        if (seen == index)
            return &item;
        ++seen;
    }
    return nullptr;
}

int position(const Stage& stage, const char* name, int index = 0) {
    int seen = 0;
    for (int at = 0; at < static_cast<int>(stage.notes.size()); ++at) {
        if (std::strcmp(stage.notes[static_cast<std::size_t>(at)].name, name) != 0)
            continue;
        if (seen == index)
            return at;
        ++seen;
    }
    return -1;
}

void expect_before(const Stage& stage, const char* first, const char* second) {
    const int left = position(stage, first);
    const int right = position(stage, second);
    OA_CHECK(left >= 0 && right >= 0 && left < right);
}

uint32_t file_size(void* context, const char* path) {
    auto* stage = stage_of(context);
    note(stage, "file", static_cast<int32_t>(stage->file_bytes), 0, 0, 0, path);
    return stage->file_bytes;
}

oa_ref32 take_bytes(void* context, uint32_t size) {
    auto* stage = stage_of(context);
    note(stage, "take", static_cast<int32_t>(size));
    stage->blocks.emplace_back(size == 0 ? 1 : size, '\0');
    return static_cast<oa_ref32>(stage->blocks.size());
}

char* bytes_of(void* context, oa_ref32 block) {
    auto* stage = stage_of(context);
    if (block == 0 || static_cast<std::size_t>(block) > stage->blocks.size())
        return nullptr;
    return stage->blocks[block - 1].data();
}

void read_file(void* context, const char* path, oa_ref32 bytes, uint32_t offset, uint32_t size) {
    note(
        stage_of(context),
        "read",
        static_cast<int32_t>(bytes),
        static_cast<int32_t>(offset),
        static_cast<int32_t>(size),
        0,
        path
    );
}

oa_ref32 make_stream(void* context, uint32_t bytes) {
    auto* stage = stage_of(context);
    note(stage, "stream", static_cast<int32_t>(bytes));
    return stage->stream_fails ? 0 : 6;
}

void open_stream(
    void* context, oa_ref32 stream, oa_ref32 bytes, uint32_t size, int32_t mode, int32_t flag
) {
    note(
        stage_of(context),
        "open",
        static_cast<int32_t>(stream),
        static_cast<int32_t>(size),
        mode,
        flag
    );
    (void)bytes;
}

void finish_stream(void* context, oa_ref32 stream) {
    note(stage_of(context), "finish", static_cast<int32_t>(stream));
}

void destroy_stream(void* context, oa_ref32 stream, int32_t flag) {
    note(stage_of(context), "destroy", static_cast<int32_t>(stream), flag);
}

void release_bytes(void* context, oa_ref32 bytes) {
    note(stage_of(context), "release", static_cast<int32_t>(bytes));
}

void prepare_load(void* context, oa_ref32 stream, int32_t* scratch) {
    note(
        stage_of(context),
        "prepare",
        static_cast<int32_t>(stream),
        scratch == nullptr ? -1 : *scratch
    );
    if (scratch != nullptr)
        *scratch = 0;
}

void load_panel(void* context, kd::KingdomsWindow& panel, oa_ref32 stream) {
    note(
        stage_of(context),
        "load-panel",
        static_cast<int32_t>(panel.calls),
        static_cast<int32_t>(stream)
    );
}

void load_dialog(void* context, kd::KingdomsWindow& dialog, oa_ref32 stream) {
    note(
        stage_of(context),
        "load-dialog",
        static_cast<int32_t>(dialog.calls),
        static_cast<int32_t>(stream)
    );
}

void load_group(void* context, kd::KingdomsWindow& group, oa_ref32 stream) {
    note(stage_of(context), "load-group", static_cast<int32_t>(group.calls));
    (void)stream;
}

void load_static(void* context, kd::KingdomsWindow& control, oa_ref32 stream) {
    note(stage_of(context), "load-static", static_cast<int32_t>(control.calls));
    (void)stream;
}

void construct_panel(void* context, kd::KingdomsWindow&) {
    note(stage_of(context), "construct-panel");
}

void construct_dialog(void* context, kd::KingdomsWindow&) {
    note(stage_of(context), "construct-dialog");
}

void construct_group(void* context, kd::KingdomsWindow&) {
    note(stage_of(context), "construct-group");
}

void construct_static(void* context, kd::KingdomsWindow&) {
    note(stage_of(context), "construct-static");
}

kd::KingdomsWindow*
find_child(void* context, kd::KingdomsWindow*, const char* name, const char* kind) {
    auto* stage = stage_of(context);
    note(stage, "find", 0, 0, 0, 0, name == nullptr ? "" : name);
    (void)kind;
    if (name != nullptr && std::strcmp(name, "Message") == 0)
        return stage->miss_message ? nullptr : stage->message;
    if (name != nullptr && std::strcmp(name, "HelpText") == 0)
        return stage->help_found;
    if (name != nullptr && std::strcmp(name, "PanelPlacementGuide") == 0)
        return stage->guide;
    if (name != nullptr && std::strcmp(name, "PlaceHolderForOptionPages") == 0)
        return stage->guide;
    if (name != nullptr && std::strcmp(name, "KeyMapTemplate") == 0)
        return stage->templ;
    if (name != nullptr && std::strcmp(name, "Function") == 0)
        return stage->function_label;
    if (name != nullptr && std::strcmp(name, "KeyMapList") == 0)
        return stage->list_window;
    if (name != nullptr && std::strcmp(name, "Key") == 0)
        return stage->key_window;
    if (!stage->found.empty()) {
        kd::KingdomsWindow* found = stage->found.front();
        stage->found.erase(stage->found.begin());
        return found;
    }
    return &stage->dummy;
}

oa_ref32 identify(void* context, const kd::KingdomsWindow* control) {
    note(stage_of(context), "identify");
    return control == nullptr ? 9 : 11;
}

kd::KingdomsWindow* controls[8]{};
kd::KingdomsSlider* sliders[8]{};
kd::KingdomsListBox* lists[4]{};

kd::KingdomsWindow& control_of(void* context, oa_ref32 ref) {
    note(stage_of(context), "control", static_cast<int32_t>(ref));
    return *controls[0];
}

kd::KingdomsSlider& slider_of(void* context, oa_ref32 ref) {
    note(stage_of(context), "slider", static_cast<int32_t>(ref));
    return *sliders[0];
}

kd::KingdomsListBox& list_of(void* context, oa_ref32 ref) {
    note(stage_of(context), "list", static_cast<int32_t>(ref));
    (void)ref;
    return *lists[0];
}

void set_active(void* context, kd::KingdomsWindow&, oa_ref32 child) {
    auto* stage = stage_of(context);
    note(stage, "active", static_cast<int32_t>(child));
#ifndef _WIN32
    if (stage->active_fd >= 0)
        dprintf(stage->active_fd, "%d\n", static_cast<int>(child));
#endif
}

void place(void* context, kd::KingdomsWindow&, int32_t x, int32_t y) {
    note(stage_of(context), "place", x, y);
}

uint8_t parent_enabled(void* context, const kd::KingdomsWindow&) {
    auto* stage = stage_of(context);
    int value = 0;
    if (stage->parent_at < static_cast<int>(stage->parent_returns.size()))
        value = stage->parent_returns[static_cast<std::size_t>(stage->parent_at)];
    ++stage->parent_at;
    note(stage, "parent", value);
    return static_cast<uint8_t>(value);
}

uint8_t widget_named(void* context, oa_ref32, const char* name) {
    auto* stage = stage_of(context);
    const int match = name != nullptr && std::strcmp(name, stage->hit) == 0 ? 1 : 0;
    note(stage, "named", match, 0, 0, 0, name);
    return static_cast<uint8_t>(match);
}

int32_t handle_command(void* context, kd::KingdomsWindow&, const screens::KeyPress& press) {
    note(stage_of(context), "command", press.key);
    return stage_of(context)->command_result;
}

void clear_caption(void* context, kd::KingdomsWindow&, int32_t flag) {
    note(stage_of(context), "clear-caption", flag);
}

const char* help_caption(void* context, oa_ref32, oa_ref32 source, int32_t* scratch) {
    note(
        stage_of(context),
        "caption-source",
        static_cast<int32_t>(source),
        scratch == nullptr ? -1 : *scratch
    );
    return stage_of(context)->caption;
}

void release_caption(void* context, const char*) {
    note(stage_of(context), "release-caption");
}

oa_ref32 create_brush(void* context, int32_t red, int32_t green, int32_t blue, int32_t alpha) {
    note(stage_of(context), "brush", red, green, blue, alpha);
    return stage_of(context)->brush_return;
}

void release_brush(void* context, oa_ref32 brush) {
    note(stage_of(context), "release-brush", static_cast<int32_t>(brush));
}

oa_ref32 text_lock(void* context) {
    note(stage_of(context), "lock");
    return 2;
}

void text_acquire(void* context, oa_ref32 lock) {
    note(stage_of(context), "acquire", static_cast<int32_t>(lock));
}

void text_release(void* context, oa_ref32 lock) {
    note(stage_of(context), "release-text", static_cast<int32_t>(lock));
}

void show_cursor(void* context) {
    note(stage_of(context), "show-cursor");
}

void hide_cursor(void* context) {
    note(stage_of(context), "hide-cursor");
}

kd::KingdomsUi& fake_ui() {
    static auto* ui = new kd::KingdomsUi{};
    return *ui;
}

kd::KingdomsDrawPrefix& fake_draw() {
    static auto* draw = new kd::KingdomsDrawPrefix{};
    return *draw;
}

kd::KingdomsUi& acquire_ui(void* context) {
    note(stage_of(context), "acquire-ui");
    return fake_ui();
}

void release_ui(void* context) {
    note(stage_of(context), "release-ui");
}

kd::KingdomsDrawPrefix& acquire_draw(void* context) {
    note(stage_of(context), "acquire-draw");
    return fake_draw();
}

uint8_t drawing_flag(void* context, kd::KingdomsDrawPrefix&) {
    note(stage_of(context), "drawing");
    return 1;
}

int32_t read_cursor(void* context, kd::KingdomsUi&) {
    note(stage_of(context), "saved-cursor", 19);
    return 19;
}

void select_cursor(void* context, oa_ref32 cursor) {
    note(stage_of(context), "select-cursor", static_cast<int32_t>(cursor));
}

void release_draw(void* context) {
    note(stage_of(context), "release-draw");
}

void move_window(void* context, kd::KingdomsWindow&, int32_t x, int32_t y) {
    note(stage_of(context), "move", x, y);
}

profiles::ViewSize view_size_of(void* context) {
    note(stage_of(context), "view", 800, 600);
    return profiles::ViewSize{800, 600};
}

std::span<const oa_ref32> cursor_span(void* context) {
    return stage_of(context)->cursor_table;
}

bool reserve_text(void* context, kd::KingdomsStringObject& text, uint32_t length, int32_t flag) {
    auto* stage = stage_of(context);
    note(stage, "reserve-text", static_cast<int32_t>(length), flag);
    if (length == 0 || (text.characters != 0 && length <= text.capacity)) {
        if (length == 0) {
            text.characters = 0;
            text.length = 0;
            text.capacity = 0;
        }
        return length != 0;
    }
    stage->text_store.emplace_back(static_cast<std::size_t>(length) + 1, '\0');
    text.characters = static_cast<oa_ref32>(stage->text_store.size());
    text.capacity = length;
    text.length = 0;
    return true;
}

char* text_of(void* context, const kd::KingdomsStringObject& text) {
    auto* stage = stage_of(context);
    if (text.characters == 0 || text.characters > stage->text_store.size())
        return nullptr;
    return stage->text_store[text.characters - 1].data();
}

void release_line_text(void* context, kd::KingdomsStringObject& text) {
    note(stage_of(context), "release-line", static_cast<int32_t>(text.characters));
    text.characters = 0;
    text.length = 0;
    text.capacity = 0;
}

char* reserve_phrase(void* context, uint32_t bytes) {
    auto* stage = stage_of(context);
    note(stage, "reserve-phrase", static_cast<int32_t>(bytes));
    stage->phrase_store.emplace_back(bytes == 0 ? 1 : bytes, '\0');
    return stage->phrase_store.back().data();
}

void release_owned_phrase(void* context, char* text) {
    note(stage_of(context), "release-phrase", text == nullptr ? 0 : 1);
}

constexpr oa_ref32 k_session_ref = 0x5e55;

screens::SessionView& session_of(void* context, oa_ref32 ref) {
    auto& stage = *static_cast<Stage*>(context);
    OA_CHECK(ref == k_session_ref);
    if (stage.session == nullptr)
        std::abort();
    return *stage.session;
}

void apply_cursor(void* context, oa_ref32 hold) {
    note(stage_of(context), "apply", static_cast<int32_t>(hold));
}

void release_desktop(void* context, oa_ref32 desktop) {
    note(stage_of(context), "release-desktop", static_cast<int32_t>(desktop));
}

void free_object(void* context, oa_ref32 object) {
    note(stage_of(context), "free", static_cast<int32_t>(object));
}

void deliver_click(void* context, kd::KingdomsWindow&, uint32_t code, int32_t x, int32_t y) {
    note(stage_of(context), "deliver", static_cast<int32_t>(code), x, y);
}

kd::KingdomsWindow* make_static(void* context, uint32_t bytes) {
    note(stage_of(context), "make-static", static_cast<int32_t>(bytes));
    return stage_of(context)->made_static;
}

void destroy_node(void* context, kd::KingdomsWindow&) {
    note(stage_of(context), "destroy-node");
}

void destroy_control(void* context, kd::KingdomsWindow&, int32_t flag) {
    note(stage_of(context), "destroy-control", flag);
}

void set_control_name(void* context, kd::KingdomsWindow&, const char* name) {
    note(stage_of(context), "control-name", 0, 0, 0, 0, name);
}

uint8_t install_key_stream(void* context, screens::KeyBindingsPage&) {
    note(stage_of(context), "install-keys");
    return stage_of(context)->key_status;
}

void prepare_key_row(void* context, screens::KeyBindingsPage&) {
    note(stage_of(context), "prepare-row");
}

kd::KingdomsWindow* make_key_row(void* context, screens::KeyBindingsPage&) {
    note(stage_of(context), "make-row");
    return stage_of(context)->made_row;
}

void build_widget(void* context, oa_ref32 stream, oa_ref32& widget) {
    note(stage_of(context), "build", static_cast<int32_t>(stream), static_cast<int32_t>(widget));
}

void set_caption(void* context, kd::KingdomsWindow&, const char* text, int32_t flags) {
    note(stage_of(context), "set-caption", flags, 0, 0, 0, text);
}

void set_label(void* context, kd::KingdomsWindow&, const char* text) {
    note(stage_of(context), "label", 0, 0, 0, 0, text == nullptr ? "" : text);
}

void prepare_list(void* context, kd::KingdomsListBox&) {
    note(stage_of(context), "prepare-list");
}

void select_list(void* context, kd::KingdomsListBox&, int32_t index) {
    note(stage_of(context), "select", index);
}

void place_row(void* context, kd::KingdomsListBox&, kd::KingdomsWindow&) {
    note(stage_of(context), "place-row");
}

int32_t key_count(void* context, int32_t which) {
    note(stage_of(context), "key-count", which);
    return stage_of(context)->key_rows;
}

const char* key_phrase(void* context, int32_t index) {
    auto* stage = stage_of(context);
    note(stage, "key-phrase", index);
    if (index < 0 || index >= static_cast<int32_t>(stage->phrases.size())) {
        if (stage->past_phrase != nullptr && index == stage->key_rows)
            return stage->past_phrase;
        return "";
    }
    return stage->phrases[static_cast<std::size_t>(index)];
}

const char* key_label(void* context, int32_t index) {
    auto* stage = stage_of(context);
    note(stage, "key-label", index);
    if (index < 0 || index >= static_cast<int32_t>(stage->key_labels.size()))
        return nullptr;
    return stage->key_labels[static_cast<std::size_t>(index)];
}

void measure_phrase(void* context, oa_ref32, int32_t width, char* phrase, int32_t style) {
    auto* stage = stage_of(context);
    note(stage, "measure", width, style, 0, 0, phrase);
    if (stage->measured != nullptr && phrase != nullptr)
        std::memcpy(phrase, stage->measured, std::strlen(stage->measured) + 1);
}

const char* lookup(void* context, const char* key) {
    auto* stage = stage_of(context);
    note(stage, "lookup", 0, 0, 0, 0, key == nullptr ? "" : key);
    if (key == nullptr)
        return nullptr;
    for (const auto& item : stage->dictionary)
        if (item.first == key)
            return item.second.c_str();
    if (stage->echo_lookup)
        return key;
    return nullptr;
}

void write_template(void* context, screens::KeyBindingsPage&, kd::KingdomsWindow* templ) {
    note(stage_of(context), "write-template", templ == nullptr ? 0 : 1);
}

void set_slider_max(void* context, kd::KingdomsSlider&, int32_t maximum) {
    note(stage_of(context), "slider-max", maximum);
}

void bind_slider(void* context, kd::KingdomsSlider&, int32_t value) {
    note(stage_of(context), "bind", value);
}

void set_check(void* context, kd::KingdomsWindow&, int32_t state) {
    note(stage_of(context), "check", state);
}

oa_ref32 query_desktop(
    void* context, oa_ref32 object, int32_t first, int32_t second, int32_t third, int32_t fourth
) {
    auto* stage = stage_of(context);
    note(stage, "query", static_cast<int32_t>(object), first, second, third);
    (void)fourth;
    note(stage, "query-last", fourth);
    return stage->query_return;
}

void leave_windows(void* context) {
    note(stage_of(context), "leave");
}

void restore_display(void* context) {
    note(stage_of(context), "restore");
}

uint8_t launched_online(void* context) {
    note(stage_of(context), "launched");
    return stage_of(context)->launched;
}

void prepare_online_exit(void* context) {
    note(stage_of(context), "prepare-exit");
}

void post_identity(void* context, uint32_t token, const uint8_t* identity) {
    auto* stage = stage_of(context);
    stage->posted_token = token;
    stage->posted_n = 37;
    std::memcpy(stage->posted, identity, 37);
    note(stage, "post", static_cast<int32_t>(token), 37);
}

void show_shields(void* context, oa_ref32 object, uint32_t word) {
    note(stage_of(context), "shields", static_cast<int32_t>(object), static_cast<int32_t>(word));
}

void war_console(void* context, oa_ref32 object, uint8_t side, uint8_t top, int32_t flag) {
    note(stage_of(context), "war", static_cast<int32_t>(object), side, top, flag);
}

void logout(void* context) {
    note(stage_of(context), "logout");
}

void open_update_console(void* context) {
    note(stage_of(context), "update");
}

screens::HelpPrefix* make_menu(void* context, uint32_t bytes) {
    note(stage_of(context), "make-menu", static_cast<int32_t>(bytes));
    return stage_of(context)->menu_page;
}

void choose_skirmish(void* context, screens::HelpPrefix&) {
    note(stage_of(context), "skirmish");
}

screens::ConfirmDialog* make_surrender(void* context, uint32_t bytes) {
    note(stage_of(context), "make-surrender", static_cast<int32_t>(bytes));
    return stage_of(context)->surrender;
}

void dismiss_view(void* context, oa_ref32 mission) {
    note(stage_of(context), "dismiss", static_cast<int32_t>(mission));
}

void release_dialog(void* context, kd::KingdomsWindow&) {
    note(stage_of(context), "release-dialog");
}

screens::WindowStack* window_stack(void* context) {
    auto* stage = stage_of(context);
    note(stage, "stack");
    return stage->have_stack ? &stage->stack : nullptr;
}

oa_ref32 focus_owner(void* context, screens::WindowStack&) {
    note(stage_of(context), "focus-owner");
    return stage_of(context)->owner;
}

oa_ref32 ask_focus(void* context, oa_ref32 owner, kd::KingdomsWindow&, int32_t flag) {
    note(stage_of(context), "ask", static_cast<int32_t>(owner), flag);
    return stage_of(context)->asked;
}

void swap_focus(void* context, screens::WindowStack&, oa_ref32 focus) {
    note(stage_of(context), "swap", static_cast<int32_t>(focus));
}

void refresh_sound(void* context, screens::SoundPage&) {
    note(stage_of(context), "refresh");
}

screens::InterfaceChoices& interface_choices(void* context, oa_ref32) {
    note(stage_of(context), "choices");
    return *stage_of(context)->choices;
}

oa_ref32 keep_choices(void* context, screens::InterfaceChoices&) {
    note(stage_of(context), "keep-choices");
    return 8;
}

oa_ref32 keep_sound(void* context, screens::SoundChoices&) {
    note(stage_of(context), "keep-sound");
    return 9;
}

oa_ref32 begin_help_stream(void* context) {
    note(stage_of(context), "begin-help");
    return 12;
}

void close_help_stream(void* context, oa_ref32 stream) {
    note(stage_of(context), "close-help", static_cast<int32_t>(stream));
}

void destroy_message_box(void* context, screens::ConfirmDialog&) {
    note(stage_of(context), "destroy-box");
}

screens::ScreenHooks hooks_for(Stage& stage) {
    screens::ScreenHooks hooks{};
    hooks.context = &stage;
    hooks.file_size = file_size;
    hooks.take_bytes = take_bytes;
    hooks.bytes_of = bytes_of;
    hooks.read_file = read_file;
    hooks.make_stream = make_stream;
    hooks.open_stream = open_stream;
    hooks.finish_stream = finish_stream;
    hooks.destroy_stream = destroy_stream;
    hooks.release_bytes = release_bytes;
    hooks.prepare_load = prepare_load;
    hooks.load_panel = load_panel;
    hooks.load_dialog = load_dialog;
    hooks.load_group = load_group;
    hooks.load_static = load_static;
    hooks.construct_panel = construct_panel;
    hooks.construct_dialog = construct_dialog;
    hooks.construct_group = construct_group;
    hooks.construct_static = construct_static;
    hooks.find_child = find_child;
    hooks.identify = identify;
    hooks.control = control_of;
    hooks.slider = slider_of;
    hooks.list_box = list_of;
    hooks.set_active = set_active;
    hooks.place = place;
    hooks.parent_enabled = parent_enabled;
    hooks.widget_named = widget_named;
    hooks.handle_command = handle_command;
    hooks.clear_caption = clear_caption;
    hooks.help_caption = help_caption;
    hooks.release_caption = release_caption;
    hooks.create_brush = create_brush;
    hooks.release_brush = release_brush;
    hooks.text_lock = text_lock;
    hooks.text_acquire = text_acquire;
    hooks.text_release = text_release;
    hooks.show_cursor = show_cursor;
    hooks.hide_cursor = hide_cursor;
    hooks.apply_cursor = apply_cursor;
    hooks.release_desktop = release_desktop;
    hooks.free_object = free_object;
    hooks.deliver_click = deliver_click;
    hooks.make_static = make_static;
    hooks.destroy_node = destroy_node;
    hooks.destroy_control = destroy_control;
    hooks.set_control_name = set_control_name;
    hooks.install_key_stream = install_key_stream;
    hooks.prepare_key_row = prepare_key_row;
    hooks.make_key_row = make_key_row;
    hooks.build_widget = build_widget;
    hooks.set_caption = set_caption;
    hooks.set_label = set_label;
    hooks.prepare_list = prepare_list;
    hooks.select_list = select_list;
    hooks.place_row = place_row;
    hooks.key_count = key_count;
    hooks.key_phrase = key_phrase;
    hooks.key_label = key_label;
    hooks.measure_phrase = measure_phrase;
    hooks.lookup = lookup;
    hooks.write_template = write_template;
    hooks.set_slider_max = set_slider_max;
    hooks.bind_slider = bind_slider;
    hooks.set_check = set_check;
    hooks.query_desktop = query_desktop;
    hooks.leave_windows = leave_windows;
    hooks.restore_display = restore_display;
    hooks.launched_online = launched_online;
    hooks.prepare_online_exit = prepare_online_exit;
    hooks.post_identity = post_identity;
    hooks.show_shields = show_shields;
    hooks.war_console = war_console;
    hooks.logout = logout;
    hooks.open_update_console = open_update_console;
    hooks.make_menu = make_menu;
    hooks.choose_skirmish = choose_skirmish;
    hooks.make_surrender = make_surrender;
    hooks.dismiss_view = dismiss_view;
    hooks.release_dialog = release_dialog;
    hooks.window_stack = window_stack;
    hooks.focus_owner = focus_owner;
    hooks.ask_focus = ask_focus;
    hooks.swap_focus = swap_focus;
    hooks.refresh_sound = refresh_sound;
    hooks.interface_choices = interface_choices;
    hooks.keep_choices = keep_choices;
    hooks.keep_sound = keep_sound;
    hooks.begin_help_stream = begin_help_stream;
    hooks.close_help_stream = close_help_stream;
    hooks.destroy_message_box = destroy_message_box;
    hooks.panel_calls = 1;
    hooks.dialog_calls = 2;
    hooks.group_calls = 3;
    hooks.help_calls = 4;
    hooks.keys_calls = 5;
    hooks.interface_calls = 6;
    hooks.sound_calls = 7;
    hooks.surrender_calls = 8;
    hooks.menu_calls = 9;
    hooks.on_choice = 11;
    hooks.view_size = view_size_of;
    hooks.cursors = cursor_span;
    for (oa_ref32 index = 0; index < stage.cursor_table.size(); ++index)
        stage.cursor_table[index] = 1000 + index;
    hooks.windows.context = &stage;
    hooks.windows.move = move_window;
    hooks.cursor.context = &stage;
    hooks.cursor.acquire = acquire_draw;
    hooks.cursor.drawing = drawing_flag;
    hooks.cursor.cursor = read_cursor;
    hooks.cursor.select = select_cursor;
    hooks.cursor.release = release_draw;
    hooks.cursor.interface.context = &stage;
    hooks.cursor.interface.acquire = acquire_ui;
    hooks.cursor.interface.release = release_ui;
    hooks.reserve_text = reserve_text;
    hooks.text_of = text_of;
    hooks.release_text = release_line_text;
    hooks.reserve_phrase = reserve_phrase;
    hooks.release_phrase = release_owned_phrase;
    hooks.session = session_of;
    return hooks;
}

std::unique_ptr<kd::KingdomsGame> new_game() {
    return std::unique_ptr<kd::KingdomsGame>(new kd::KingdomsGame{});
}

#ifndef _WIN32
template <typename Function>
void expect_stop(const char* name, Function&& function) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        function();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[96];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

template <typename Function>
void expect_missing(const char* name, Function&& function) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        function();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[96];
    std::snprintf(expected, sizeof expected, "missing %s\n", name);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

sigjmp_buf abort_jump;

extern "C" void note_abort(int) {
    siglongjmp(abort_jump, 1);
}

template <typename Function>
bool stopped(Function&& function) {
    std::fflush(nullptr);
    const int saved = dup(STDERR_FILENO);
    const int sink = open("/dev/null", O_WRONLY);
    if (sink >= 0) {
        dup2(sink, STDERR_FILENO);
        close(sink);
    }
    auto* previous = std::signal(SIGABRT, note_abort);
    bool did = false;
    if (sigsetjmp(abort_jump, 1) == 0)
        function();
    else
        did = true;
    std::signal(SIGABRT, previous);
    std::fflush(nullptr);
    if (saved >= 0) {
        dup2(saved, STDERR_FILENO);
        close(saved);
    }
    return did;
}

template <typename Function>
int child_result(Function&& function) {
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        const int code = function();
        _exit(code < 0 ? 1 : code);
    }
    if (child < 0)
        return -1;
    int status = 0;
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status))
        return -1;
    return WEXITSTATUS(status);
}
#endif

void check_clear_cases() {
    for (const auto& item : clear_screen_file_cases) {
        screens::ScreenFile file{};
        auto* bytes = reinterpret_cast<uint8_t*>(&file);
        std::memset(bytes, 0xa5, sizeof file);
        auto& cleared = screens::clear_screen_file(file);
        OA_CHECK(&cleared == &file);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const auto& change = clear_screen_file_changes[item.first_change + index];
            OA_CHECK(change.offset < sizeof file);
            OA_CHECK(bytes[change.offset] == change.value);
        }
        OA_CHECK(file.bytes == 0);
        OA_CHECK(file.stream == 0);
    }
}

void put_text(char* dest, int size, const char* text) {
    std::memset(dest, 0, static_cast<std::size_t>(size));
    std::memcpy(dest, text, ::strnlen(text, static_cast<std::size_t>(size - 1)));
}

void check_expand_cases() {
    const char* inputs[] = {"abc", "\\n", "\\n\\n", "A\\nB", "\\", ""};
    OA_CHECK(
        sizeof inputs / sizeof inputs[0] ==
        sizeof expand_help_newlines_cases / sizeof expand_help_newlines_cases[0]
    );
    for (std::size_t which = 0; which < sizeof inputs / sizeof inputs[0]; ++which) {
        const auto& item = expand_help_newlines_cases[which];
        char line[32];
        char before[32];
        put_text(line, 32, inputs[which]);
        std::memcpy(before, line, sizeof line);
        screens::expand_help_newlines(line);
        uint8_t touched[32] = {};
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const auto& change = expand_help_newlines_changes[item.first_change + index];
            OA_CHECK(change.offset < sizeof line);
            OA_CHECK(static_cast<uint8_t>(line[change.offset]) == change.value);
            touched[change.offset] = 1;
        }
        for (int index = 0; index < 32; ++index)
            if (touched[index] == 0)
                OA_CHECK(line[index] == before[index]);
    }
}

uint32_t help_word(const HelpKeywordTokenCase& item, int index, bool* written) {
#define OA_HELP_WORD(n)                                                                            \
    case n:                                                                                        \
        *written = item.kept##n##_written;                                                         \
        return item.kept##n##_after
    switch (index) {
        OA_HELP_WORD(0);
        OA_HELP_WORD(1);
        OA_HELP_WORD(2);
        OA_HELP_WORD(3);
        OA_HELP_WORD(4);
        OA_HELP_WORD(5);
        OA_HELP_WORD(6);
        OA_HELP_WORD(7);
        OA_HELP_WORD(8);
        OA_HELP_WORD(9);
        OA_HELP_WORD(10);
        OA_HELP_WORD(11);
        OA_HELP_WORD(12);
        OA_HELP_WORD(13);
        OA_HELP_WORD(14);
        OA_HELP_WORD(15);
        OA_HELP_WORD(16);
        OA_HELP_WORD(17);
        OA_HELP_WORD(18);
        OA_HELP_WORD(19);
        OA_HELP_WORD(20);
        OA_HELP_WORD(21);
        OA_HELP_WORD(22);
        OA_HELP_WORD(23);
        OA_HELP_WORD(24);
        OA_HELP_WORD(25);
        OA_HELP_WORD(26);
        OA_HELP_WORD(27);
        OA_HELP_WORD(28);
        OA_HELP_WORD(29);
        OA_HELP_WORD(30);
        OA_HELP_WORD(31);
    default:
        *written = false;
        return 0;
    }
#undef OA_HELP_WORD
}

void check_help_cases() {
    struct Sample {
        const char* name;
        const char* key;
        const char* body;
    };

    const Sample samples[] = {
        {"enter", "enter", "enter#Howdy!#esc#Bye"},
        {"esc", "esc", "enter#Howdy!#esc#Bye"},
        {"miss", "none", "enter#Hello"},
        {"case", "Enter", "enter#Hi"},
    };
    uint32_t miss = 0;
    for (const auto& item : help_keyword_token_cases)
        if (std::strcmp(item.name, "miss") == 0)
            miss = item.result;
    OA_CHECK(
        sizeof samples / sizeof samples[0] ==
        sizeof help_keyword_token_cases / sizeof help_keyword_token_cases[0]
    );
    for (std::size_t which = 0; which < sizeof samples / sizeof samples[0]; ++which) {
        const auto& item = help_keyword_token_cases[which];
        OA_CHECK(std::strcmp(item.name, samples[which].name) == 0);
        char scratch[128];
        std::memset(scratch, 0, sizeof scratch);
        char* result =
            screens::help_keyword_token(scratch, samples[which].key, samples[which].body);
        OA_CHECK(item.result >= miss);
        OA_CHECK(result == scratch + (item.result - miss));
        for (int word = 0; word < 32; ++word) {
            bool written = false;
            const uint32_t expect = help_word(item, word, &written);
            if (!written)
                continue;
            uint32_t actual = 0;
            std::memcpy(&actual, scratch + word * 4, sizeof actual);
            OA_CHECK(actual == expect);
        }
    }
}

void check_count_cases() {
    for (const auto& item : count_opening_dialog_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        for (uint32_t index = 0; index < item.call_count; ++index) {
            const auto& call = count_opening_dialog_calls[item.first_call + index];
            stage.parent_returns.push_back(static_cast<int>(call.result.offset));
        }
        screens::HelpDialog dialog{};
        dialog.count_when_open = item.dialog_count_when_open;
        screens::ScreenMenuState menu{};
        menu.open_dialogs = 5;
        menu.counted_dialogs = 7;
        screens::count_opening_dialog(dialog, menu, hooks);
        OA_CHECK(count_named(stage, "parent") == static_cast<int>(item.call_count));
        OA_CHECK(dialog.help.window.enabled == 1);
        auto* bytes = reinterpret_cast<const uint8_t*>(&dialog);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const auto& change = count_opening_dialog_changes[item.first_change + index];
            OA_CHECK(bytes[change.offset] == change.value);
        }
        if (item.open_dialogs_written)
            OA_CHECK(menu.open_dialogs == item.open_dialogs_after);
        else
            OA_CHECK(menu.open_dialogs == 5);
        if (item.counted_dialogs_written)
            OA_CHECK(menu.counted_dialogs == item.counted_dialogs_after);
        else
            OA_CHECK(menu.counted_dialogs == 7);
    }
}

// Reference cases, generated: set wxvygqqtjy, 10 cases. Do not edit by hand.
enum PanelKeyBuffer : int8_t {
    panel_key_dialog,
    panel_key_event,
    panel_key_names,
    panel_key_child
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanelKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PanelKeyCase {
    const char* name{};
    PanelKeyRef dialog_ref{};
    PanelKeyRef key_event{};
    PanelKeyRef dialog_enter_characters{};
    int32_t dialog_enter_length{};
    PanelKeyRef dialog_escape_characters{};
    int32_t dialog_escape_length{};
    uint8_t dialog_kept{};
    int32_t event_code{};
    uint8_t result{};
    /// Index into panel_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PanelKeyCase panel_key_cases[] = {
    {"no event", {panel_key_dialog, 0}, {-1, 0}, {-1, 0}, 0, {-1, 0}, 0, 0u, 0, 0u, 0, 0},
    {"other key is forwarded",
     {panel_key_dialog, 0},
     {panel_key_event, 0},
     {-1, 0},
     2,
     {-1, 0},
     6,
     1u,
     65,
     42u,
     0,
     1},
    {"enter with no name is forwarded",
     {panel_key_dialog, 0},
     {panel_key_event, 0},
     {-1, 0},
     0,
     {-1, 0},
     6,
     1u,
     13,
     42u,
     1,
     1},
    {"enter with kept clear",
     {panel_key_dialog, 0},
     {panel_key_event, 0},
     {panel_key_names, 0},
     2,
     {-1, 0},
     0,
     0u,
     13,
     42u,
     2,
     3},
    {"enter presses the named child",
     {panel_key_dialog, 0},
     {panel_key_event, 0},
     {panel_key_names, 0},
     2,
     {-1, 0},
     0,
     1u,
     13,
     42u,
     5,
     3},
    {"enter with a one-character name presses",
     {panel_key_dialog, 0},
     {panel_key_event, 0},
     {panel_key_names, 8},
     1,
     {-1, 0},
     0,
     1u,
     13,
     42u,
     8,
     3},
    {"escape with no name is forwarded",
     {panel_key_dialog, 0},
     {panel_key_event, 0},
     {-1, 0},
     2,
     {-1, 0},
     0,
     1u,
     27,
     42u,
     11,
     1},
    {"escape presses when kept is clear",
     {panel_key_dialog, 0},
     {panel_key_event, 0},
     {-1, 0},
     0,
     {panel_key_names, 16},
     6,
     0u,
     27,
     42u,
     12,
     3},
    {"a missing child is still pressed",
     {panel_key_dialog, 0},
     {panel_key_event, 0},
     {panel_key_names, 0},
     2,
     {-1, 0},
     0,
     1u,
     13,
     42u,
     15,
     3},
    {"forward result",
     {panel_key_dialog, 0},
     {panel_key_event, 0},
     {-1, 0},
     0,
     {-1, 0},
     0,
     0u,
     9,
     7u,
     18,
     1},
};

enum PanelKeyCalled : uint8_t {
    panel_key_calls_find_child,
    panel_key_calls_press_child,
    panel_key_calls_forward_key
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PanelKeyCall {
    PanelKeyCalled called{};
    uint8_t argument_count{};
    PanelKeyRef arguments[3]{};
    PanelKeyRef result{};
};

inline constexpr PanelKeyCall panel_key_calls[] = {
    {panel_key_calls_forward_key, 2, {{panel_key_dialog, 0}, {panel_key_event, 0}}, {-1, 42}},
    {panel_key_calls_forward_key, 2, {{panel_key_dialog, 0}, {panel_key_event, 0}}, {-1, 42}},
    {panel_key_calls_find_child,
     3,
     {{panel_key_dialog, 0}, {panel_key_names, 0}, {-1, 0}},
     {panel_key_child, 0}},
    {panel_key_calls_press_child, 1, {{panel_key_child, 0}}, {-1, 0}},
    {panel_key_calls_forward_key, 2, {{panel_key_dialog, 0}, {panel_key_event, 0}}, {-1, 42}},
    {panel_key_calls_find_child,
     3,
     {{panel_key_dialog, 0}, {panel_key_names, 0}, {-1, 0}},
     {panel_key_child, 0}},
    {panel_key_calls_press_child, 1, {{panel_key_child, 0}}, {-1, 0}},
    {panel_key_calls_forward_key, 2, {{panel_key_dialog, 0}, {panel_key_event, 0}}, {-1, 42}},
    {panel_key_calls_find_child,
     3,
     {{panel_key_dialog, 0}, {panel_key_names, 8}, {-1, 0}},
     {panel_key_child, 0}},
    {panel_key_calls_press_child, 1, {{panel_key_child, 0}}, {-1, 0}},
    {panel_key_calls_forward_key, 2, {{panel_key_dialog, 0}, {panel_key_event, 0}}, {-1, 42}},
    {panel_key_calls_forward_key, 2, {{panel_key_dialog, 0}, {panel_key_event, 0}}, {-1, 42}},
    {panel_key_calls_find_child,
     3,
     {{panel_key_dialog, 0}, {panel_key_names, 16}, {-1, 0}},
     {panel_key_child, 0}},
    {panel_key_calls_press_child, 1, {{panel_key_child, 0}}, {-1, 0}},
    {panel_key_calls_forward_key, 2, {{panel_key_dialog, 0}, {panel_key_event, 0}}, {-1, 42}},
    {panel_key_calls_find_child,
     3,
     {{panel_key_dialog, 0}, {panel_key_names, 0}, {-1, 0}},
     {-1, 0}},
    {panel_key_calls_press_child, 1, {{-1, 0}}, {-1, 0}},
    {panel_key_calls_forward_key, 2, {{panel_key_dialog, 0}, {panel_key_event, 0}}, {-1, 42}},
    {panel_key_calls_forward_key, 2, {{panel_key_dialog, 0}, {panel_key_event, 0}}, {-1, 263}},
};
// End of reference cases wxvygqqtjy.

void check_panel_keys() {
    // Enter and Escape on a panel still reach the command handler after a click.
    constexpr char names[] = "OK\0\0\0\0\0\0X\0\0\0\0\0\0\0Cancel";
    for (const auto& item : panel_key_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        screens::ScreenMenuState menu{};
        screens::HelpDialog dialog{};
        dialog.kept = item.dialog_kept;
        auto set_name = [&](kd::KingdomsStringObject& text, PanelKeyRef ref, int32_t length) {
            text.length = static_cast<uint32_t>(length);
            if (ref.buffer == panel_key_names) {
                stage.text_store.emplace_back(names + ref.offset);
                text.characters = static_cast<oa_ref32>(stage.text_store.size());
            }
        };
        set_name(dialog.help.enter, item.dialog_enter_characters, item.dialog_enter_length);
        set_name(dialog.help.escape, item.dialog_escape_characters, item.dialog_escape_length);
        screens::KeyPress press{};
        press.key = item.event_code;
        kd::KingdomsWindow child{};
        std::vector<Note> expected;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const auto& call = panel_key_calls[item.first_call + i];
            switch (call.called) {
            case panel_key_calls_find_child:
                stage.found.push_back(call.result.buffer == panel_key_child ? &child : nullptr);
                expected.push_back({"find", 0, 0, 0, 0, names + call.arguments[1].offset});
                break;
            case panel_key_calls_press_child:
                if (call.arguments[0].buffer == panel_key_child) {
                    expected.push_back({"deliver", 0x201, 0, 0, 0, {}});
                    expected.push_back({"deliver", 0x202, 0, 0, 0, {}});
                }
                break;
            case panel_key_calls_forward_key:
                stage.command_result = static_cast<int32_t>(call.result.offset);
                expected.push_back({"command", item.event_code, 0, 0, 0, {}});
                break;
            }
        }
        const auto* event = item.key_event.buffer == panel_key_event ? &press : nullptr;
        const auto answer = screens::activate_help_key(dialog.help, event, menu, hooks);
        OA_CHECK(static_cast<uint8_t>(answer) == item.result);
        OA_CHECK(stage.notes.size() == expected.size());
        for (std::size_t i = 0; i < expected.size() && i < stage.notes.size(); ++i) {
            OA_CHECK(std::strcmp(stage.notes[i].name, expected[i].name) == 0);
            OA_CHECK(stage.notes[i].a == expected[i].a);
            OA_CHECK(stage.notes[i].text == expected[i].text);
        }
    }
}

void check_click_cases() {
    for (const auto& item : click_control_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        if (item.call_count == 0) {
            screens::click_control(nullptr, hooks);
            OA_CHECK(count_named(stage, "deliver") == 0);
            continue;
        }
        kd::KingdomsWindow window{};
        window.left = item.window_left;
        window.top = item.window_top;
        screens::click_control(&window, hooks);
        OA_CHECK(count_named(stage, "deliver") == static_cast<int>(item.call_count));
        const Note* press = named_at(stage, "deliver", 0);
        const Note* release = named_at(stage, "deliver", 1);
        OA_CHECK(press != nullptr && release != nullptr);
        OA_CHECK(press->a == 0x201 && press->b == item.window_left && press->c == item.window_top);
        OA_CHECK(
            release->a == 0x202 && release->b == item.window_left && release->c == item.window_top
        );
    }
}

void check_screen_file() {
    Stage stage;
    auto hooks = hooks_for(stage);
    screens::ScreenFile file{};
    auto& opened = screens::open_named_screen_file(file, "Box.gui", hooks);
    OA_CHECK(&opened == &file);
    const Note* path = named_at(stage, "file", 0);
    OA_CHECK(path != nullptr && path->text == "guis\\Box.gui" && path->a == 4);
    const Note* taken = named_at(stage, "take", 0);
    OA_CHECK(taken != nullptr && taken->a == 4);
    const Note* read = named_at(stage, "read", 0);
    OA_CHECK(read != nullptr && read->b == 0 && read->c == 4 && read->text == "guis\\Box.gui");
    const Note* stream = named_at(stage, "stream", 0);
    OA_CHECK(stream != nullptr && stream->a == 0x90);
    const Note* open = named_at(stage, "open", 0);
    OA_CHECK(open != nullptr && open->a == 6 && open->b == 4 && open->c == 3 && open->d == 0);
    OA_CHECK(file.stream == 6);
    expect_before(stage, "file", "take");
    expect_before(stage, "take", "read");
    expect_before(stage, "stream", "open");

    stage.notes.clear();
    stage.stream_fails = true;
    screens::ScreenFile missing_stream{};
    screens::read_screen_file(missing_stream, "Box.gui", hooks);
    OA_CHECK(missing_stream.stream == 0);
    OA_CHECK(count_named(stage, "open") == 0);

    stage.notes.clear();
    screens::close_screen_file(file, hooks);
    const Note* finish = named_at(stage, "finish", 0);
    const Note* destroyed = named_at(stage, "destroy", 0);
    OA_CHECK(finish != nullptr && finish->a == 6);
    OA_CHECK(destroyed != nullptr && destroyed->a == 6 && destroyed->b == 1);
    OA_CHECK(count_named(stage, "release") == 1);
    expect_before(stage, "finish", "destroy");

    screens::ScreenFile bare{};
    stage.notes.clear();
    screens::close_screen_file(bare, hooks);
    OA_CHECK(named_at(stage, "finish", 0)->a == 0);
    OA_CHECK(count_named(stage, "destroy") == 0);
    OA_CHECK(count_named(stage, "release") == 1);
}

void check_panels_and_help() {
    Stage stage;
    auto hooks = hooks_for(stage);
    screens::HelpPrefix panel{};
    screens::build_empty_panel(panel, hooks);
    OA_CHECK(panel.window.calls == 1);
    OA_CHECK(panel.enter.lead == 0 && panel.escape.lead == 0);
    OA_CHECK(panel.enter.characters == 0 && panel.escape.length == 0);

    screens::ScreenMenuState menu{};
    stage.caption = "enter#Hi#esc#Bye";
    panel.window.help_text = 19;
    auto& loaded = screens::ui_submit_help_line(panel, "Help.gui", 1, menu, hooks);
    OA_CHECK(&loaded == &panel);
    OA_CHECK(panel.window.enabled == 1);
    OA_CHECK(panel.window.calls == 1);
    const Note* hold = named_at(stage, "select-cursor", 0);
    const Note* apply = named_at(stage, "apply", 0);
    OA_CHECK(named_at(stage, "take", 0) != nullptr && named_at(stage, "take", 0)->a == 4);
    OA_CHECK(hold != nullptr && hold->a == static_cast<int32_t>(stage.cursor_table[0x14]));
    OA_CHECK(apply != nullptr && apply->a == 1);
    int32_t saved_cursor = 0;
    char* held_bytes = bytes_of(&stage, 1);
    OA_CHECK(held_bytes != nullptr);
    if (held_bytes != nullptr)
        std::memcpy(&saved_cursor, held_bytes, sizeof saved_cursor);
    OA_CHECK(saved_cursor == 19);
    const char* enter_text = text_of(&stage, panel.enter);
    const char* escape_text = text_of(&stage, panel.escape);
    OA_CHECK(
        panel.enter.length == 2 && enter_text != nullptr && std::strcmp(enter_text, "Hi") == 0
    );
    OA_CHECK(
        panel.escape.length == 3 && escape_text != nullptr && std::strcmp(escape_text, "Bye") == 0
    );
    const Note* clear = named_at(stage, "clear-caption", 0);
    OA_CHECK(clear != nullptr && clear->a == 0);
    const Note* source = named_at(stage, "caption-source", 0);
    OA_CHECK(source != nullptr && source->a == 19);
    const Note* load = named_at(stage, "load-panel", 0);
    OA_CHECK(load != nullptr && load->a == 1 && load->b == 6);
    const Note* opened = named_at(stage, "file", 0);
    OA_CHECK(opened != nullptr && opened->text == "guis\\Help.gui");
    int reserved = 0;
    for (const auto& item : stage.notes) {
        if (std::strcmp(item.name, "reserve-text") != 0)
            continue;
        OA_CHECK(item.b == 1);
        ++reserved;
    }
    OA_CHECK(reserved >= 2);

    const oa_ref32 enter_slot = panel.enter.characters;
    stage.notes.clear();
    stage.blocks.clear();
    screens::ui_submit_help_line(panel, "Help.gui", 0, menu, hooks);
    OA_CHECK(count_named(stage, "select-cursor") == 0);
    OA_CHECK(count_named(stage, "apply") == 0);
    OA_CHECK(count_named(stage, "free") == 0);
    OA_CHECK(panel.enter.characters == enter_slot);

    screens::HelpPrefix marked{};
    screens::build_panel_from_file(marked, "Help.gui", 0x05000001u, menu, hooks);
    OA_CHECK(marked.enter.lead == 5 && marked.escape.lead == 5);
    OA_CHECK(marked.window.calls == 1);

    kd::KingdomsWindow enter{};
    enter.left = 3;
    enter.top = 4;
    stage.found.push_back(&enter);
    panel.enter.length = 2;
    screens::KeyPress press{};
    press.key = 0x0d;
    OA_CHECK(screens::activate_help_key(panel, nullptr, menu, hooks) == 0);
    const int32_t handled = screens::activate_help_key(panel, &press, menu, hooks);
    OA_CHECK(handled == 42);
    const Note* click = named_at(stage, "deliver", 0);
    OA_CHECK(click != nullptr && click->a == 0x201 && click->b == 3 && click->c == 4);
    press.key = 0x1b;
    panel.escape.length = 3;
    kd::KingdomsWindow escape{};
    escape.left = 8;
    escape.top = 9;
    stage.found.push_back(&escape);
    screens::activate_help_key(panel, &press, menu, hooks);
    const Note* escape_click = named_at(stage, "deliver", 2);
    OA_CHECK(escape_click != nullptr && escape_click->a == 0x201 && escape_click->b == 8);
    press.key = 0x20;
    const int before = count_named(stage, "deliver");
    screens::activate_help_key(panel, &press, menu, hooks);
    OA_CHECK(count_named(stage, "deliver") == before);
}

void check_dialogs() {
    Stage stage;
    auto hooks = hooks_for(stage);
    screens::HelpDialog dialog{};
    screens::build_empty_dialog(dialog, 0x05000003u, 0x01000007u, 9, hooks);
    OA_CHECK(dialog.help.enter.lead == 5);
    OA_CHECK(dialog.count_when_open == 3);
    OA_CHECK(dialog.place_when_open == 7);
    OA_CHECK(dialog.dismiss_on_close == 9);
    OA_CHECK(dialog.kept == 1);
    OA_CHECK(dialog.help.window.calls == 2);
    const Note* brush = named_at(stage, "brush", 0);
    OA_CHECK(
        brush != nullptr && brush->a == 0 && brush->b == 0 && brush->c == 0 && brush->d == 0x80
    );

    auto game = new_game();
    game->match_phase = 0;
    screens::ScreenMenuState menu{};
    stage.caption = "enter#Hi#esc#Bye";
    stage.parent_returns = {0, 0};
    screens::ui_commit_help_text(dialog, "YesNo.gui", *game, menu, hooks);
    OA_CHECK(menu.open_dialogs == 2);
    OA_CHECK(menu.counted_dialogs == 2);
    const Note* hold = named_at(stage, "select-cursor", 0);
    const Note* apply = named_at(stage, "apply", 0);
    OA_CHECK(hold != nullptr && hold->a == static_cast<int32_t>(stage.cursor_table[0x14]));
    OA_CHECK(apply != nullptr && apply->a == 0);
    const Note* shown = named_at(stage, "move", 0);
    OA_CHECK(shown != nullptr && shown->a == 400 && shown->b == 300);
    expect_before(stage, "select-cursor", "load-dialog");
    expect_before(stage, "load-dialog", "apply");

    stage.notes.clear();
    stage.parent_at = 0;
    stage.parent_returns = {1, 1};
    menu.open_dialogs = 0;
    menu.counted_dialogs = 0;
    dialog.count_when_open = 0;
    dialog.place_when_open = 0;
    screens::ui_commit_help_text(dialog, "Ok.gui", *game, menu, hooks);
    OA_CHECK(menu.open_dialogs == 1);
    OA_CHECK(menu.counted_dialogs == 0);
    OA_CHECK(count_named(stage, "move") == 0);

    game->match_phase = 3;
    dialog.place_when_open = 1;
    stage.notes.clear();
    screens::ui_commit_help_text(dialog, "Ok.gui", *game, menu, hooks);
    const Note* played = named_at(stage, "move", 0);
    OA_CHECK(played != nullptr && played->a == 336 && played->b == 276);

    stage.notes.clear();
    stage.parent_returns = {1, 1};
    stage.parent_at = 0;
    menu.open_dialogs = 4;
    menu.counted_dialogs = 3;
    dialog.count_when_open = 1;
    dialog.dismiss_on_close = 1;
    dialog.brush = 8;
    stage.stack.begin = 1;
    stage.stack.end = 2;
    screens::close_dialog(dialog, menu, hooks);
    OA_CHECK(dialog.help.window.calls == 2);
    OA_CHECK(menu.open_dialogs == 3);
    OA_CHECK(menu.counted_dialogs == 2);
    OA_CHECK(count_named(stage, "parent") == 2);
    OA_CHECK(named_at(stage, "ask", 0)->b == 0);
    OA_CHECK(named_at(stage, "swap", 0)->a == 4);
    OA_CHECK(count_named(stage, "release-dialog") == 1);

    stage.notes.clear();
    stage.parent_at = 0;
    stage.parent_returns = {0};
    stage.stack.begin = 0;
    stage.stack.end = 0;
    dialog.count_when_open = 0;
    dialog.dismiss_on_close = 1;
    const int open_now = menu.open_dialogs;
    screens::close_dialog(dialog, menu, hooks);
    OA_CHECK(menu.open_dialogs == open_now);
    OA_CHECK(named_at(stage, "swap", 0)->a == 0);
    OA_CHECK(count_named(stage, "ask") == 0);
}

void check_widget_group_confirm() {
    Stage stage;
    auto hooks = hooks_for(stage);
    oa_ref32 widget = 4;
    screens::open_widget_file(widget, "Row.gui", hooks);
    const Note* built = named_at(stage, "build", 0);
    OA_CHECK(built != nullptr && built->b == 0 && built->a == 6);
    const Note* widget_file = named_at(stage, "file", 0);
    OA_CHECK(widget_file != nullptr && widget_file->text == "guis\\Row.gui");
    OA_CHECK(count_named(stage, "finish") == 1);

    kd::KingdomsWindow group{};
    screens::build_group_box(group, "Row.gui", hooks);
    OA_CHECK(group.calls == 3);
    OA_CHECK(group.enabled == 1);
    OA_CHECK(named_at(stage, "active", 0)->a == 0);

    auto game = new_game();
    game->match_phase = 3;
    screens::ScreenMenuState menu{};
    screens::ConfirmDialog dialog{};
    kd::KingdomsWindow message{};
    stage.message = &message;
    stage.dictionary.push_back({"LINE", "A\\nB"});
    stage.parent_returns = {0, 0};
    stage.notes.clear();
    screens::ui_open_confirm_box(dialog, *game, "LINE", 4, 5, menu, hooks);
    OA_CHECK(dialog.on_choice == 5);
    const Note* yes_no = named_at(stage, "file", 0);
    OA_CHECK(yes_no != nullptr && yes_no->text == "guis\\YesNo.gui");
    const Note* caption = named_at(stage, "set-caption", 0);
    OA_CHECK(caption != nullptr && caption->a == 0x10 && caption->text == "A\r\nB");
    const Note* taken = nullptr;
    for (const auto& item : stage.notes)
        if (std::strcmp(item.name, "take") == 0 && item.a == 5)
            taken = &item;
    OA_CHECK(taken != nullptr);
    const Note* heap_hold = nullptr;
    for (const auto& item : stage.notes)
        if (std::strcmp(item.name, "select-cursor") == 0 &&
            item.a == static_cast<int32_t>(stage.cursor_table[0x13]))
            heap_hold = &item;
    OA_CHECK(heap_hold != nullptr && dialog.cursor_mark != 0);
    int32_t marked = 0;
    char* mark_bytes = bytes_of(&stage, dialog.cursor_mark);
    OA_CHECK(mark_bytes != nullptr);
    if (mark_bytes != nullptr)
        std::memcpy(&marked, mark_bytes, sizeof marked);
    OA_CHECK(marked == 19);
    OA_CHECK(count_named(stage, "query") == 0);
    OA_CHECK(dialog.desktop_query == 0);
    const Note* placed = named_at(stage, "move", 0);
    OA_CHECK(placed != nullptr && placed->a == 336 && placed->b == 276);
    OA_CHECK(count_named(stage, "show-cursor") == 1);

    stage.notes.clear();
    game->match_phase = 1;
    dialog.cursor_hold = 0;
    screens::ui_open_confirm_box(dialog, *game, "LINE", 1, 5, menu, hooks);
    OA_CHECK(named_at(stage, "file", 0)->text == "guis\\Ok.gui");
    OA_CHECK(count_named(stage, "show-cursor") == 1);

    stage.notes.clear();
    game->match_phase = 2;
    screens::ui_open_confirm_box(dialog, *game, "LINE", 2, 5, menu, hooks);
    OA_CHECK(named_at(stage, "file", 0)->text == "guis\\OkCancel.gui");

    stage.notes.clear();
    game->match_phase = 4;
    screens::ui_open_confirm_box(dialog, *game, "LINE", 8, 5, menu, hooks);
    OA_CHECK(count_named(stage, "file") == 0);
    OA_CHECK(count_named(stage, "query") == 0);
    const Note* beside = named_at(stage, "move", 0);
    OA_CHECK(beside != nullptr && beside->a == 400 && beside->b == 300);
}

// Reference cases, generated: set ykpxtqthqz, 4 cases. Do not edit by hand.
enum BindingRowBuffer : int8_t {
    binding_row_page,
    binding_row_stream_table,
    binding_row_source,
    binding_row_methods,
    binding_row_row,
    binding_row_key,
    binding_row_action,
    binding_row_label,
    binding_row_list
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindingRowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BindingRowCase {
    BindingRowRef self{};
    BindingRowRef key_arg{};
    BindingRowRef action_arg{};
    BindingRowRef page_stream{};
    uint8_t page_status{};
    BindingRowRef page_source{};
    BindingRowRef source_table{};
    BindingRowRef label_table{};
    /// Index into binding_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BindingRowCase binding_row_cases[] = {
    {{binding_row_page, 0},
     {binding_row_key, 0},
     {binding_row_action, 0},
     {binding_row_stream_table, 0},
     0u,
     {binding_row_source, 0},
     {binding_row_methods, 0},
     {binding_row_methods, 0},
     0,
     8},
    {{binding_row_page, 0},
     {-1, 0},
     {binding_row_action, 0},
     {binding_row_stream_table, 0},
     2u,
     {binding_row_source, 0},
     {binding_row_methods, 0},
     {binding_row_methods, 0},
     8,
     7},
    {{binding_row_page, 0},
     {binding_row_key, 0},
     {binding_row_action, 0},
     {binding_row_stream_table, 0},
     4u,
     {binding_row_source, 0},
     {binding_row_methods, 0},
     {binding_row_methods, 0},
     15,
     7},
    {{binding_row_page, 0},
     {binding_row_key, 0},
     {binding_row_action, 0},
     {binding_row_stream_table, 0},
     1u,
     {binding_row_source, 0},
     {binding_row_methods, 0},
     {binding_row_methods, 0},
     22,
     8},
};

enum BindingRowCalled : uint8_t {
    binding_row_calls_prepare,
    binding_row_calls_make,
    binding_row_calls_find,
    binding_row_calls_caption,
    binding_row_calls_place
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BindingRowCall {
    BindingRowCalled called{};
    uint8_t argument_count{};
    BindingRowRef arguments[5]{};
    BindingRowRef result{};
};

inline constexpr BindingRowCall binding_row_calls[] = {
    {binding_row_calls_prepare,
     5,
     {{binding_row_source, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {binding_row_calls_make, 3, {{-2, 0}, {binding_row_page, 153}, {-2, 0}}, {-1, 0}},
    {binding_row_calls_find, 3, {{binding_row_row, 0}, {-3, 0}, {-3, 0}}, {binding_row_label, 0}},
    {binding_row_calls_find, 3, {{binding_row_row, 0}, {-3, 0}, {-3, 0}}, {binding_row_label, 0}},
    {binding_row_calls_caption,
     3,
     {{binding_row_label, 0}, {binding_row_key, 0}, {-1, 1}},
     {-1, 0}},
    {binding_row_calls_caption,
     3,
     {{binding_row_label, 0}, {binding_row_action, 0}, {-1, 1}},
     {-1, 0}},
    {binding_row_calls_find, 3, {{binding_row_page, 0}, {-3, 0}, {-3, 0}}, {binding_row_list, 0}},
    {binding_row_calls_place, 2, {{binding_row_list, 0}, {binding_row_row, 0}}, {-1, 0}},
    {binding_row_calls_make, 3, {{-2, 0}, {binding_row_page, 153}, {-2, 0}}, {-1, 0}},
    {binding_row_calls_find, 3, {{binding_row_row, 0}, {-3, 0}, {-3, 0}}, {binding_row_label, 0}},
    {binding_row_calls_find, 3, {{binding_row_row, 0}, {-3, 0}, {-3, 0}}, {binding_row_label, 0}},
    {binding_row_calls_caption, 3, {{binding_row_label, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {binding_row_calls_caption,
     3,
     {{binding_row_label, 0}, {binding_row_action, 0}, {-1, 1}},
     {-1, 0}},
    {binding_row_calls_find, 3, {{binding_row_page, 0}, {-3, 0}, {-3, 0}}, {binding_row_list, 0}},
    {binding_row_calls_place, 2, {{binding_row_list, 0}, {binding_row_row, 0}}, {-1, 0}},
    {binding_row_calls_make, 3, {{-2, 0}, {binding_row_page, 153}, {-2, 0}}, {-1, 0}},
    {binding_row_calls_find, 3, {{binding_row_row, 0}, {-3, 0}, {-3, 0}}, {binding_row_label, 0}},
    {binding_row_calls_find, 3, {{binding_row_row, 0}, {-3, 0}, {-3, 0}}, {binding_row_label, 0}},
    {binding_row_calls_caption,
     3,
     {{binding_row_label, 0}, {binding_row_key, 0}, {-1, 1}},
     {-1, 0}},
    {binding_row_calls_caption,
     3,
     {{binding_row_label, 0}, {binding_row_action, 0}, {-1, 1}},
     {-1, 0}},
    {binding_row_calls_find, 3, {{binding_row_page, 0}, {-3, 0}, {-3, 0}}, {binding_row_list, 0}},
    {binding_row_calls_place, 2, {{binding_row_list, 0}, {binding_row_row, 0}}, {-1, 0}},
    {binding_row_calls_prepare,
     5,
     {{binding_row_source, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {binding_row_calls_make, 3, {{-2, 0}, {binding_row_page, 153}, {-2, 0}}, {-1, 0}},
    {binding_row_calls_find, 3, {{binding_row_row, 0}, {-3, 0}, {-3, 0}}, {binding_row_label, 0}},
    {binding_row_calls_find, 3, {{binding_row_row, 0}, {-3, 0}, {-3, 0}}, {binding_row_label, 0}},
    {binding_row_calls_caption,
     3,
     {{binding_row_label, 0}, {binding_row_key, 0}, {-1, 1}},
     {-1, 0}},
    {binding_row_calls_caption,
     3,
     {{binding_row_label, 0}, {binding_row_action, 0}, {-1, 1}},
     {-1, 0}},
    {binding_row_calls_find, 3, {{binding_row_page, 0}, {-3, 0}, {-3, 0}}, {binding_row_list, 0}},
    {binding_row_calls_place, 2, {{binding_row_list, 0}, {binding_row_row, 0}}, {-1, 0}},
};
// End of reference cases ykpxtqthqz.

void check_help_static_and_keys() {
    Stage stage;
    auto hooks = hooks_for(stage);
    kd::KingdomsWindow created{};
    kd::KingdomsWindow replaced{};
    replaced.parent = 21;
    stage.made_static = &created;
    screens::ScreenMenuState menu{};
    screens::build_help_static(created, replaced, menu, hooks);
    OA_CHECK(created.calls == 4);
    OA_CHECK(named_at(stage, "make-static", 0) == nullptr);
    OA_CHECK(named_at(stage, "active", 0)->a == 21);
    OA_CHECK(named_at(stage, "control-name", 0)->text.empty());
    OA_CHECK(named_at(stage, "destroy-control", 0)->a == 1);
    OA_CHECK(menu.help_statics == 1);
    OA_CHECK(named_at(stage, "close-help", 0)->a == 12);
    expect_before(stage, "construct-static", "load-static");

    kd::KingdomsWindow row{};
    kd::KingdomsWindow key{};
    kd::KingdomsWindow function{};
    kd::KingdomsWindow list_window{};
    kd::KingdomsListBox box{};
    lists[0] = &box;
    screens::KeyBindingsPage page{};
    page.stream_status = 0;
    stage.made_row = &row;
    stage.key_window = &key;
    stage.function_label = &function;
    stage.list_window = &list_window;
    screens::ui_fill_key_binding_row(page, "K", "Move", hooks);
    OA_CHECK(count_named(stage, "prepare-row") == 1);
    OA_CHECK(
        named_at(stage, "set-caption", 0)->a == 1 && named_at(stage, "set-caption", 0)->text == "K"
    );
    OA_CHECK(named_at(stage, "set-caption", 1)->text == "Move");
    OA_CHECK(count_named(stage, "place-row") == 1);

    stage.notes.clear();
    page.stream_status = 2;
    screens::ui_fill_key_binding_row(page, nullptr, "Move", hooks);
    OA_CHECK(count_named(stage, "prepare-row") == 0);
    page.stream_status = 1;
    stage.notes.clear();
    screens::ui_fill_key_binding_row(page, "K", "Move", hooks);
    OA_CHECK(count_named(stage, "prepare-row") == 1);
    page.stream_status = 4;
    stage.notes.clear();
    screens::ui_fill_key_binding_row(page, "K", "Move", hooks);
    OA_CHECK(count_named(stage, "prepare-row") == 0);

    for (const auto& item : binding_row_cases) {
        stage.notes.clear();
        page.stream_status = item.page_status;
        const char* name = item.key_arg.buffer == binding_row_key ? "K" : nullptr;
        screens::ui_fill_key_binding_row(page, name, "Move", hooks);
        uint32_t index = 0;
        for (const auto& note : stage.notes) {
            if (std::strcmp(note.name, "identify") == 0 || std::strcmp(note.name, "list") == 0)
                continue;
            OA_CHECK(index < item.call_count);
            if (index >= item.call_count)
                break;
            const auto& call = binding_row_calls[item.first_call + index++];
            switch (call.called) {
            case binding_row_calls_prepare:
                OA_CHECK(std::strcmp(note.name, "prepare-row") == 0);
                break;
            case binding_row_calls_make:
                OA_CHECK(std::strcmp(note.name, "make-row") == 0);
                break;
            case binding_row_calls_find:
                OA_CHECK(std::strcmp(note.name, "find") == 0);
                break;
            case binding_row_calls_caption: {
                OA_CHECK(std::strcmp(note.name, "set-caption") == 0);
                OA_CHECK(note.a == call.arguments[2].offset);
                const int slot = call.arguments[1].buffer;
                OA_CHECK(
                    note.text == (slot == binding_row_action ? "Move"
                                  : slot == binding_row_key  ? "K"
                                                             : "")
                );
                break;
            }
            case binding_row_calls_place:
                OA_CHECK(std::strcmp(note.name, "place-row") == 0);
                break;
            }
        }
        OA_CHECK(index == item.call_count);
    }
    page.stream_status = 4;

    char collapsed[32];
    put_text(collapsed, 32, "a  b");
    screens::collapse_key_label(collapsed);
    OA_CHECK(std::strcmp(collapsed, "a b") == 0);
    put_text(collapsed, 32, "ab,");
    screens::collapse_key_label(collapsed);
    OA_CHECK(std::strcmp(collapsed, "ab") == 0);
    put_text(collapsed, 32, "a\tb\rc\nd");
    screens::collapse_key_label(collapsed);
    OA_CHECK(std::strcmp(collapsed, "a b c d") == 0);

    stage.echo_lookup = false;
    stage.dictionary = {{"a", "A"}, {"b", "B"}};
    char* phrase = screens::expand_key_phrase("a b", menu, hooks);
    OA_CHECK(phrase != nullptr && std::strcmp(phrase, "A B") == 0);
    phrase = screens::expand_key_phrase("a,b", menu, hooks);
    OA_CHECK(std::strcmp(phrase, "A, B") == 0);

    kd::KingdomsWindow parent{};
    kd::KingdomsWindow guide{};
    guide.left = 30;
    guide.top = 40;
    kd::KingdomsWindow templ{};
    templ.font_id = 3;
    templ.width = 40;
    kd::KingdomsWindow function_label{};
    function_label.font_id = 3;
    function_label.width = 40;
    stage.guide = &guide;
    stage.templ = &templ;
    stage.function_label = &function_label;
    stage.list_window = &list_window;
    stage.key_status = 0;
    stage.key_rows = 0;
    stage.caption = "enter#Hi#esc#Bye";
    screens::build_key_bindings(page, parent, menu, hooks);
    OA_CHECK(page.help.window.calls == 5);
    OA_CHECK(named_at(stage, "load-panel", 0)->a == 1);
    OA_CHECK(page.stream_status == 0);
    OA_CHECK(box.hide_selection == 1);
    OA_CHECK(named_at(stage, "select", 0)->a == 0);
    OA_CHECK(named_at(stage, "place", 0)->a == 30 && named_at(stage, "place", 0)->b == 40);
    OA_CHECK(templ.close == 1);
    expect_before(stage, "write-template", "select");

    stage.notes.clear();
    stage.key_rows = 1;
    stage.phrases = {"GoGoGoGo"};
    stage.key_labels = {"Label"};
    stage.dictionary = {{"GoGoGoGo", "Gone"}};
    stage.measured = "Gone\nMore";
    screens::build_key_bindings(page, parent, menu, hooks);
    OA_CHECK(named_at(stage, "measure", 0)->a == 40 && named_at(stage, "measure", 0)->b == 3);
    OA_CHECK(named_at(stage, "key-count", 0)->a == 0);
    OA_CHECK(count_named(stage, "place-row") == 2);
    OA_CHECK(named_at(stage, "set-caption", 0)->text == "Label");
    OA_CHECK(named_at(stage, "set-caption", 2)->text.empty());
}

void check_leave_and_surrender() {
    Stage stage;
    auto hooks = hooks_for(stage);
    auto game = new_game();
    game->link_flags = 0x10;
    game->mission_object = 1234;
    screens::LeaveDialog dialog{};
    dialog.held = 9;
    messages::ControlClick hit{};
    hit.source = 1;
    screens::ScreenMenuState menu{};
    stage.hit = "ExitToWindows";
    screens::ui_handle_leave_match_clicks(dialog, hit, *game, menu, hooks);
    OA_CHECK(game->link_flags == 0x12);
    OA_CHECK(dialog.dialog.help.window.close == 1);
    OA_CHECK(dialog.held == 0);
    const Note* leave_hold = named_at(stage, "select-cursor", 0);
    const Note* leave_apply = named_at(stage, "apply", 0);
    OA_CHECK(
        leave_hold != nullptr && leave_hold->a == static_cast<int32_t>(stage.cursor_table[0x14])
    );
    OA_CHECK(leave_apply != nullptr && leave_apply->a == 0);
    OA_CHECK(named_at(stage, "release-desktop", 0)->a == 9);
    OA_CHECK(count_named(stage, "leave") == 1);

    stage.notes.clear();
    game->link_flags = 0x10;
    game->restart = 0;
    stage.hit = "Restart";
    screens::ui_handle_leave_match_clicks(dialog, hit, *game, menu, hooks);
    OA_CHECK(game->restart == 1);
    OA_CHECK(game->link_flags == 0x10);
    OA_CHECK(named_at(stage, "apply", 0)->a == 0);
    OA_CHECK(dialog.dialog.help.window.close == 1);

    stage.notes.clear();
    stage.hit = "Cancel";
    dialog.dialog.help.window.close = 0;
    screens::ui_handle_leave_match_clicks(dialog, hit, *game, menu, hooks);
    OA_CHECK(dialog.dialog.help.window.close == 1);
    OA_CHECK(count_named(stage, "select-cursor") == 0);

    stage.hit = "ExitToMainMenu";
    menu.lobbied = 1;
    menu.service_flags = 0x201;
    screens::SessionView service{};
    service.kind = 2;
    service.side = 7;
    service.token = 99;
    for (int index = 0; index < 37; ++index)
        service.identity[index] = static_cast<uint8_t>(index + 1);
    menu.service = k_session_ref;
    stage.session = &service;
    stage.launched = 1;
    stage.notes.clear();
    screens::ui_handle_leave_match_clicks(dialog, hit, *game, menu, hooks);
    OA_CHECK(named_at(stage, "take", 0)->a == 0x120);
    OA_CHECK(named_at(stage, "shields", 0)->b == 0x100);
    OA_CHECK(service.active == 0);
    OA_CHECK(stage.posted_token == 99);
    OA_CHECK(stage.posted_n == 37);
    OA_CHECK(std::memcmp(stage.posted, service.identity, 37) == 0);
    expect_before(stage, "prepare-exit", "post");
    OA_CHECK(named_at(stage, "apply", 0)->a == 0);

    menu.service_flags = 0x200;
    stage.notes.clear();
    screens::ui_handle_leave_match_clicks(dialog, hit, *game, menu, hooks);
    OA_CHECK(named_at(stage, "take", 0)->a == 0x219);
    const Note* war = named_at(stage, "war", 0);
    OA_CHECK(war != nullptr && war->b == 7 && war->c == 0 && war->d == 1);

    service.kind = 3;
    stage.notes.clear();
    screens::ui_handle_leave_match_clicks(dialog, hit, *game, menu, hooks);
    OA_CHECK(count_named(stage, "logout") == 1);
    OA_CHECK(count_named(stage, "update") == 1);
    expect_before(stage, "logout", "update");

    menu.lobbied = 0;
    screens::HelpPrefix menu_page{};
    stage.menu_page = &menu_page;
    stage.caption = "enter#Hi#esc#Bye";
    stage.notes.clear();
    screens::ui_handle_leave_match_clicks(dialog, hit, *game, menu, hooks);
    OA_CHECK(named_at(stage, "make-menu", 0)->a == 0x99);
    OA_CHECK(menu_page.window.calls == 9);
    OA_CHECK(named_at(stage, "load-panel", 0)->a == 1);
    OA_CHECK(count_named(stage, "skirmish") == 1);
    expect_before(stage, "load-panel", "skirmish");

    menu.lobbied = 2;
    stage.notes.clear();
    screens::ui_handle_leave_match_clicks(dialog, hit, *game, menu, hooks);
    OA_CHECK(count_named(stage, "make-menu") == 1);
    OA_CHECK(count_named(stage, "shields") == 0);

    screens::ConfirmDialog surrender{};
    stage.message = &surrender.dialog.help.window;
    stage.dictionary.push_back({"LINE", "Yes"});
    game->match_phase = 1;
    menu.surrender_choice = 0;
    menu.lobby_battle = 0;
    stage.dictionary.push_back({"SURRENDER_BATTLE_TO_WINDOWS", "LINE"});
    stage.notes.clear();
    screens::ui_confirm_surrender(surrender, *game, 0, menu, hooks);
    OA_CHECK(surrender.dialog.help.window.calls == 8);
    OA_CHECK(menu.surrender_open == 1);
    OA_CHECK(menu.surrender_choice == 0);
    OA_CHECK(surrender.on_choice == 11);
    OA_CHECK(surrender.after_dialog == 0 && surrender.cursor_hold != 0);
    OA_CHECK(named_at(stage, "lookup", 0)->text == "SURRENDER_BATTLE_TO_WINDOWS");
    OA_CHECK(named_at(stage, "lookup", 1)->text == "LINE");
    bool heap_cursor = false;
    for (const auto& item : stage.notes)
        if (std::strcmp(item.name, "select-cursor") == 0 &&
            item.a == static_cast<int32_t>(stage.cursor_table[0x13]))
            heap_cursor = true;
    OA_CHECK(heap_cursor);
    int32_t held_cursor = 0;
    char* held_bytes = bytes_of(&stage, surrender.cursor_hold);
    OA_CHECK(held_bytes != nullptr);
    if (held_bytes != nullptr)
        std::memcpy(&held_cursor, held_bytes, sizeof held_cursor);
    OA_CHECK(held_cursor == 19);
    OA_CHECK(count_named(stage, "show-cursor") >= 1);

    menu.lobby_battle = 1;
    stage.dictionary.push_back({"EXIT_BATTLE_FROM_LOBBIED_GAME", "LINE"});
    stage.notes.clear();
    game->match_phase = 0;
    screens::ui_confirm_surrender(surrender, *game, 1, menu, hooks);
    OA_CHECK(named_at(stage, "lookup", 0)->text == "EXIT_BATTLE_FROM_LOBBIED_GAME");

    menu.lobby_battle = 0;
    stage.dictionary.push_back({"SURRENDER_TO_MAIN_MENU", "LINE"});
    stage.notes.clear();
    screens::ui_confirm_surrender(surrender, *game, 1, menu, hooks);
    OA_CHECK(named_at(stage, "lookup", 0)->text == "SURRENDER_TO_MAIN_MENU");

    stage.surrender = &surrender;
    menu.surrender_open = 0;
    screens::open_surrender_once(*game, 0, menu, hooks);
    OA_CHECK(named_at(stage, "make-surrender", 0)->a == 0xb8);
    menu.surrender_open = 1;
    stage.notes.clear();
    screens::open_surrender_once(*game, 0, menu, hooks);
    OA_CHECK(count_named(stage, "make-surrender") == 0);

    surrender.desktop_query = 9;
    surrender.cursor_hold = 4;
    game->match_phase = 2;
    stage.notes.clear();
    screens::close_surrender_dialog(surrender, *game, menu, hooks);
    OA_CHECK(surrender.dialog.help.window.calls == 8);
    OA_CHECK(menu.surrender_open == 0);
    OA_CHECK(count_named(stage, "hide-cursor") == 1);
    OA_CHECK(named_at(stage, "apply", 0)->a == 4);
    OA_CHECK(count_named(stage, "destroy-box") == 1);

    game->link_flags = 0x10;
    menu.surrender_choice = 0;
    stage.notes.clear();
    screens::ui_return_to_main_menu(3, *game, menu, hooks);
    OA_CHECK(count_named(stage, "dismiss") == 0);
    screens::ui_return_to_main_menu(4, *game, menu, hooks);
    OA_CHECK(named_at(stage, "dismiss", 0)->a == 1234);
    OA_CHECK(game->link_flags == 0x12);
    OA_CHECK(count_named(stage, "leave") == 1);

    menu.surrender_choice = 1;
    stage.menu_page = &menu_page;
    stage.notes.clear();
    screens::ui_return_to_main_menu(4, *game, menu, hooks);
    OA_CHECK(count_named(stage, "leave") == 0);
    OA_CHECK(named_at(stage, "make-menu", 0)->a == 0x99);

    menu.surrender_choice = 2;
    stage.notes.clear();
    screens::ui_return_to_main_menu(4, *game, menu, hooks);
    OA_CHECK(count_named(stage, "dismiss") == 1);
    OA_CHECK(count_named(stage, "leave") == 0);
    OA_CHECK(count_named(stage, "make-menu") == 0);
}

// Reference cases, generated: set hyyhtnpsrm, 2 cases. Do not edit by hand.
enum InterfaceLabelsBuffer : int8_t {
    interface_labels_page,
    interface_labels_settings,
    interface_labels_widget,
    interface_labels_table,
    interface_labels_off
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InterfaceLabelsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InterfaceLabelsCase {
    InterfaceLabelsRef self{};
    InterfaceLabelsRef page_choices{};
    InterfaceLabelsRef page_value0{};
    InterfaceLabelsRef page_value1{};
    InterfaceLabelsRef page_value2{};
    InterfaceLabelsRef page_value3{};
    uint8_t settings_chat{};
    uint8_t settings_left{};
    int32_t settings_delay{};
    int32_t settings_lines{};
    int32_t settings_scroll{};
    int32_t settings_speed{};
    InterfaceLabelsRef widget_methods{};
    /// Index into interface_labels_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InterfaceLabelsCase interface_labels_cases[] = {
    {{interface_labels_page, 0},
     {interface_labels_settings, 0},
     {interface_labels_widget, 0},
     {interface_labels_widget, 0},
     {interface_labels_widget, 0},
     {interface_labels_widget, 0},
     1u,
     0u,
     0,
     9,
     19,
     25,
     {interface_labels_table, 0},
     0,
     10},
    {{interface_labels_page, 0},
     {interface_labels_settings, 0},
     {interface_labels_widget, 0},
     {interface_labels_widget, 0},
     {interface_labels_widget, 0},
     {interface_labels_widget, 0},
     0u,
     1u,
     20,
     0,
     1,
     0,
     {interface_labels_table, 0},
     10,
     11},
};

enum InterfaceLabelsCalled : uint8_t {
    interface_labels_calls_bind,
    interface_labels_calls_caption,
    interface_labels_calls_lookup,
    interface_labels_calls_check
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InterfaceLabelsCall {
    InterfaceLabelsCalled called{};
    uint8_t argument_count{};
    InterfaceLabelsRef arguments[3]{};
    InterfaceLabelsRef result{};
};

inline constexpr InterfaceLabelsCall interface_labels_calls[] = {
    {interface_labels_calls_bind, 2, {{-1, 0}, {-1, 25}}, {-1, 0}},
    {interface_labels_calls_bind, 2, {{-1, 0}, {-1, 18}}, {-1, 0}},
    {interface_labels_calls_bind, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_bind, 2, {{-1, 0}, {-1, 9}}, {-1, 0}},
    {interface_labels_calls_caption, 3, {{interface_labels_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_caption, 3, {{interface_labels_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_caption, 3, {{interface_labels_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_caption, 3, {{interface_labels_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_check, 2, {{-1, 0}, {-1, 4}}, {-1, 0}},
    {interface_labels_calls_check, 2, {{-1, 0}, {-1, 4}}, {-1, 0}},
    {interface_labels_calls_bind, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_bind, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_bind, 2, {{-1, 0}, {-1, 20}}, {-1, 0}},
    {interface_labels_calls_bind, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_caption, 3, {{interface_labels_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_caption, 3, {{interface_labels_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_caption, 3, {{interface_labels_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {interface_labels_calls_lookup, 1, {{-3, 0}}, {interface_labels_off, 0}},
    {interface_labels_calls_caption,
     3,
     {{interface_labels_widget, 0}, {interface_labels_off, 0}, {-1, 0}},
     {-1, 0}},
    {interface_labels_calls_check, 2, {{-1, 0}, {-1, 3}}, {-1, 0}},
    {interface_labels_calls_check, 2, {{-1, 0}, {-1, 3}}, {-1, 0}},
};
// End of reference cases hyyhtnpsrm.

void check_options() {
    Stage stage;
    auto hooks = hooks_for(stage);
    screens::InterfaceChoices choices{};
    choices.show_chat = 1;
    choices.use_left_click = 0;
    choices.game_speed = 25;
    choices.scroll_speed = 19;
    choices.text_delay = 0;
    choices.text_lines = 9;
    stage.choices = &choices;
    kd::KingdomsWindow controls_store[10]{};
    kd::KingdomsSlider slider_store[4]{};
    for (int index = 0; index < 8; ++index)
        controls[index] = &controls_store[index];
    for (int index = 0; index < 4; ++index)
        sliders[index] = &slider_store[index];
    kd::KingdomsWindow parent{};
    kd::KingdomsWindow guide{};
    guide.left = 1;
    guide.top = 2;
    stage.guide = &guide;
    screens::InterfacePage page{};
    screens::ScreenMenuState menu{};
    stage.caption = "enter#Hi#esc#Bye";
    screens::ui_bind_interface_options(page, parent, choices, menu, hooks);
    OA_CHECK(page.help.window.calls == 6);
    OA_CHECK(named_at(stage, "load-panel", 0)->a == 6);
    OA_CHECK(page.options == 8);
    OA_CHECK(named_at(stage, "slider-max", 0)->a == 0x14);
    OA_CHECK(named_at(stage, "slider-max", 1)->a == 0x3f);
    OA_CHECK(named_at(stage, "slider-max", 2)->a == 0x14);
    OA_CHECK(named_at(stage, "slider-max", 3)->a == 0x14);
    OA_CHECK(slider_store[0].step == 1);
    OA_CHECK(named_at(stage, "bind", 0)->a == 25);
    OA_CHECK(named_at(stage, "bind", 1)->a == 18);
    OA_CHECK(named_at(stage, "label", 0)->text == "15");
    OA_CHECK(named_at(stage, "label", 1)->text == "19");
    OA_CHECK(named_at(stage, "label", 2)->text == "0");
    OA_CHECK(named_at(stage, "label", 3)->text == "9");
    OA_CHECK(named_at(stage, "check", 0)->a == 4);
    OA_CHECK(named_at(stage, "check", 1)->a == 4);

    choices.show_chat = 0;
    choices.use_left_click = 1;
    choices.game_speed = 9;
    choices.scroll_speed = -3;
    choices.text_lines = 0;
    stage.dictionary.push_back({"IN-GAME_CHAT_OFF", "off"});
    stage.notes.clear();
    screens::ui_set_ingame_chat_off(page, hooks);
    OA_CHECK(named_at(stage, "label", 0)->text == "-1");
    OA_CHECK(named_at(stage, "label", 1)->text == "-3");
    OA_CHECK(named_at(stage, "label", 3)->text == "off");
    OA_CHECK(named_at(stage, "check", 0)->a == 3);
    OA_CHECK(named_at(stage, "check", 1)->a == 3);
    OA_CHECK(named_at(stage, "lookup", 0)->text == "IN-GAME_CHAT_OFF");

    constexpr const char* captions[][4] = {{"15", "19", "0", "9"}, {"-10", "1", "20", "off"}};
    static_assert(std::size(captions) == std::size(interface_labels_cases));
    for (std::size_t i = 0; i < std::size(interface_labels_cases); ++i) {
        const auto& item = interface_labels_cases[i];
        stage.notes.clear();
        choices.show_chat = item.settings_chat;
        choices.use_left_click = item.settings_left;
        choices.game_speed = item.settings_speed;
        choices.scroll_speed = item.settings_scroll;
        choices.text_lines = item.settings_lines;
        choices.text_delay = item.settings_delay;
        screens::ui_set_ingame_chat_off(page, hooks);
        uint32_t index = 0;
        std::size_t label = 0;
        for (const auto& note : stage.notes) {
            if (std::strcmp(note.name, "control") == 0 || std::strcmp(note.name, "slider") == 0 ||
                std::strcmp(note.name, "choices") == 0)
                continue;
            OA_CHECK(index < item.call_count);
            if (index >= item.call_count)
                break;
            const auto& call = interface_labels_calls[item.first_call + index++];
            switch (call.called) {
            case interface_labels_calls_bind:
                OA_CHECK(std::strcmp(note.name, "bind") == 0);
                OA_CHECK(note.a == call.arguments[1].offset);
                break;
            case interface_labels_calls_check:
                OA_CHECK(std::strcmp(note.name, "check") == 0);
                OA_CHECK(note.a == call.arguments[1].offset);
                break;
            case interface_labels_calls_caption:
                OA_CHECK(std::strcmp(note.name, "label") == 0);
                OA_CHECK(label < std::size(captions[i]) && note.text == captions[i][label]);
                ++label;
                break;
            case interface_labels_calls_lookup:
                OA_CHECK(std::strcmp(note.name, "lookup") == 0);
                OA_CHECK(note.text == "IN-GAME_CHAT_OFF");
                break;
            }
        }
        OA_CHECK(index == item.call_count);
        OA_CHECK(label == std::size(captions[i]));
    }

    screens::SoundPage sound{};
    screens::SoundChoices sound_choices{};
    stage.sound = &sound_choices;
    kd::KingdomsSlider volume{};
    sliders[0] = &volume;
    stage.notes.clear();
    screens::ui_open_sound_options(sound, parent, sound_choices, menu, hooks);
    OA_CHECK(sound.help.window.calls == 7);
    OA_CHECK(named_at(stage, "load-panel", 0)->a == 7);
    uint32_t loud = 0;
    const auto* sound_bytes = reinterpret_cast<const unsigned char*>(&sound);
    std::memcpy(&loud, sound_bytes + 0xad, sizeof loud);
    OA_CHECK(loud == 0x42800000u);
    std::memcpy(&loud, sound_bytes + 0xb1, sizeof loud);
    OA_CHECK(loud == 0x42c80000u);
    OA_CHECK(named_at(stage, "slider-max", 0)->a == 0x64);
    OA_CHECK(volume.step == 1);
    expect_before(stage, "slider-max", "refresh");
    OA_CHECK(sound.options == 9);
}

void require_incoming_scratch(const Stage& stage) {
    int seen = 0;
    for (const auto& item : stage.notes) {
        if (std::strcmp(item.name, "prepare") != 0 && std::strcmp(item.name, "caption-source") != 0)
            continue;
        OA_CHECK(item.b == 0);
        ++seen;
    }
    OA_CHECK(seen > 0);
}

void pin_recorded_tables() {
    OA_CHECK(help_keyword_token_changes[0].value == 0x1d);
    OA_CHECK(help_keyword_token_calls[0].argument_count == 0);
    OA_CHECK(click_control_calls[0].argument_count == 2);
}

void check_pins() {
    char scratch[128];
    std::memset(scratch, 0xa5, sizeof scratch);
    char text[128];
    std::memset(text, 0, sizeof text);
    text[0] = '#';
    text[1] = '[';
    text[2] = '#';
    std::memcpy(text + 3, "VALUE", 6);
    text[127] = 'Q';
    char* token = screens::help_keyword_token(scratch, "[", text);
    OA_CHECK(token != nullptr && std::strcmp(token, "VALUE") == 0);
    OA_CHECK(static_cast<unsigned char>(scratch[126]) == 0);
    OA_CHECK(static_cast<unsigned char>(scratch[127]) == 0xa5);
    char folded_scratch[128];
    std::memset(folded_scratch, 0, sizeof folded_scratch);
    char* brace = screens::help_keyword_token(folded_scratch, "{", text);
    OA_CHECK(brace != nullptr && brace[0] == 0);

    char comma[4] = {',', 'Q', 0, 0};
    comma[1] = 0;
    screens::collapse_key_label(comma);
    OA_CHECK(comma[0] == 0);

    {
        Stage stage;
        auto hooks = hooks_for(stage);
        std::string body(32, 'Q');
        std::string caption = std::string("enter#") + body + "#esc#Z";
        stage.caption = caption.c_str();
        screens::ScreenMenuState menu{};
        screens::HelpPrefix panel{};
        panel.enter.capacity = 4;
        panel.escape.capacity = 4;
        panel.enter.lead = 7;
        screens::build_empty_panel(panel, hooks);
        OA_CHECK(panel.enter.capacity == 0);
        OA_CHECK(panel.escape.capacity == 0);
        OA_CHECK(panel.enter.lead == 0);
        OA_CHECK(panel.escape.lead == 0);
        screens::ui_submit_help_line(panel, "Help.gui", 0, menu, hooks);
        const oa_ref32 first = panel.enter.characters;
        OA_CHECK(first != 0);
        OA_CHECK(panel.enter.length == 32);
        OA_CHECK(count_named(stage, "active") == 1);
        OA_CHECK(named_at(stage, "active", 0)->a == 0);
        OA_CHECK(count_named(stage, "finish") == 1);
        require_incoming_scratch(stage);
        std::string fitted(10, 'Q');
        caption = std::string("enter#") + fitted + "#esc#Z";
        stage.caption = caption.c_str();
        screens::ui_submit_help_line(panel, "Help.gui", 0, menu, hooks);
        OA_CHECK(panel.enter.length == 10);
        const char* fitted_text = text_of(&stage, panel.enter);
        OA_CHECK(fitted_text != nullptr && std::strcmp(fitted_text, fitted.c_str()) == 0);
        std::string longer(64, 'Q');
        caption = std::string("enter#") + longer + "#esc#Z";
        stage.caption = caption.c_str();
        screens::ui_submit_help_line(panel, "Help.gui", 0, menu, hooks);
        OA_CHECK(panel.enter.length == 64);
        const char* longer_text = text_of(&stage, panel.enter);
        OA_CHECK(longer_text != nullptr && std::strcmp(longer_text, longer.c_str()) == 0);

        stage.caption = "enter#Hi#esc#Bye";
        screens::HelpPrefix named{};
        screens::ui_submit_help_line(named, "Help.gui", 0, menu, hooks);
        stage.notes.clear();
        kd::KingdomsWindow child{};
        child.left = 3;
        child.top = 4;
        stage.found.push_back(&child);
        screens::KeyPress press{};
        press.key = 0x0d;
        screens::activate_help_key(named, &press, menu, hooks);
        const Note* found = named_at(stage, "find", 0);
        OA_CHECK(found != nullptr && found->text == "Hi");
        stage.notes.clear();
        stage.found.push_back(&child);
        press.key = 0x1b;
        screens::activate_help_key(named, &press, menu, hooks);
        const Note* escaped = named_at(stage, "find", 0);
        OA_CHECK(escaped != nullptr && escaped->text == "Bye");

        stage.notes.clear();
        stage.caption = "nothing";
        screens::HelpPrefix missed{};
        screens::ui_submit_help_line(missed, "Help.gui", 0, menu, hooks);
        OA_CHECK(missed.enter.characters == 0);
        OA_CHECK(missed.enter.length == 0);
    }

    {
        Stage stage;
        auto hooks = hooks_for(stage);
        kd::KingdomsWindow help{};
        stage.help_found = &help;
        screens::ScreenMenuState menu{};
        stage.caption = "enter#Hi#esc#Bye";
        screens::HelpPrefix panel{};
        screens::ui_submit_help_line(panel, "Help.gui", 0, menu, hooks);
        const Note* made = named_at(stage, "make-static", 0);
        OA_CHECK(made != nullptr && made->a == 0x79);

        auto game = new_game();
        stage.parent_returns = {0, 0};
        screens::HelpDialog dialog{};
        screens::build_dialog_from_file(dialog, "Box.gui", 1, 0, 0, *game, menu, hooks);
        OA_CHECK(dialog.kept == 1);
        const Note* brush = named_at(stage, "brush", 0);
        OA_CHECK(
            brush != nullptr && brush->a == 0 && brush->b == 0 && brush->c == 0 && brush->d == 0x80
        );
        require_incoming_scratch(stage);

        kd::KingdomsWindow group{};
        stage.notes.clear();
        screens::build_group_box(group, "Group.gui", hooks);
        require_incoming_scratch(stage);

        kd::KingdomsWindow created{};
        kd::KingdomsWindow replaced{};
        stage.notes.clear();
        screens::build_help_static(created, replaced, menu, hooks);
        require_incoming_scratch(stage);
    }

    {
        Stage stage;
        auto hooks = hooks_for(stage);
        stage.echo_lookup = true;
        screens::ScreenMenuState menu{};
        char* short_phrase = screens::expand_key_phrase("z", menu, hooks);
        OA_CHECK(short_phrase != nullptr && short_phrase[0] == 'z' && short_phrase[1] == 0);
        OA_CHECK(short_phrase[2] == 0);
        std::string wide(128, 'a');
        char* phrase = screens::expand_key_phrase(wide.c_str(), menu, hooks);
        OA_CHECK(phrase != nullptr && std::strlen(phrase) == 128);
        std::string wider(129, 'b');
        char* long_phrase = screens::expand_key_phrase(wider.c_str(), menu, hooks);
        OA_CHECK(long_phrase != nullptr && std::strlen(long_phrase) == 129);
    }

#ifndef _WIN32
    {
        alignas(screens::ScreenMenuState) unsigned char raw[sizeof(screens::ScreenMenuState) + 16];
        std::memset(raw, 0, sizeof raw);
        auto* menu = new (raw) screens::ScreenMenuState{};
        Stage stage;
        auto hooks = hooks_for(stage);
        stage.echo_lookup = true;
        for (int count = 0; count < 5; ++count) {
            char* phrase = screens::expand_key_phrase("z", *menu, hooks);
            OA_CHECK(phrase != nullptr && phrase[0] == 'z');
        }
        menu->~ScreenMenuState();
    }

    {
        Stage stage;
        auto hooks = hooks_for(stage);
        screens::ScreenFile file{};
        file.bytes = 99;
        file.stream = 99;
        stage.file_bytes = 0;
        OA_CHECK(stopped([&] { screens::open_named_screen_file(file, "Nope.gui", hooks); }));
        OA_CHECK(file.bytes == 0);
        OA_CHECK(file.stream == 0);
    }
#endif

    {
        Stage stage;
        auto hooks = hooks_for(stage);
        screens::ScreenMenuState menu{};
        stage.caption = "enter#Hi#esc#Bye";
        kd::KingdomsWindow guide{};
        guide.left = 1;
        guide.top = 2;
        kd::KingdomsWindow row{};
        kd::KingdomsWindow key{};
        kd::KingdomsWindow function{};
        function.font_id = 3;
        function.width = 40;
        kd::KingdomsWindow list_window{};
        kd::KingdomsListBox box{};
        lists[0] = &box;
        stage.guide = &guide;
        stage.templ = &function;
        stage.function_label = &function;
        stage.list_window = &list_window;
        stage.made_row = &row;
        stage.key_window = &key;
        stage.key_rows = 1;
        stage.phrases = {"aa"};
        stage.key_labels = {"L"};
        stage.echo_lookup = true;
        screens::KeyBindingsPage page{};
        kd::KingdomsWindow parent{};
        screens::build_key_bindings(page, parent, menu, hooks);
        OA_CHECK(count_named(stage, "release-phrase") >= 1);

        stage.notes.clear();
        stage.past_phrase = "EXTRA";
        screens::build_key_bindings(page, parent, menu, hooks);
        OA_CHECK(count_named(stage, "place-row") == 1);
        lists[0] = nullptr;
    }

#ifndef _WIN32
    {
        Stage stage;
        auto hooks = hooks_for(stage);
        kd::KingdomsWindow row{};
        kd::KingdomsWindow function{};
        kd::KingdomsWindow list_window{};
        screens::KeyBindingsPage page{};
        page.stream_status = 6;
        stage.made_row = &row;
        stage.key_window = nullptr;
        stage.function_label = &function;
        stage.list_window = &list_window;
        expect_missing("key row", [&] {
            screens::ui_fill_key_binding_row(page, "K", "Move", hooks);
        });
    }

    {
        Stage stage;
        auto hooks = hooks_for(stage);
        auto game = new_game();
        game->match_phase = 3;
        screens::ConfirmDialog surrender{};
        stage.message = &surrender.dialog.help.window;
        stage.dictionary.push_back({"SURRENDER_BATTLE_TO_WINDOWS", "LINE"});
        stage.dictionary.push_back({"LINE", "Yes"});
        screens::ScreenMenuState menu{};
        screens::ui_confirm_surrender(surrender, *game, 0, menu, hooks);
        OA_CHECK(count_named(stage, "query") == 1);
        OA_CHECK(surrender.desktop_query == 55);

        surrender.desktop_query = 1;
        surrender.cursor_hold = 0;
        game->match_phase = 0;
        stage.notes.clear();
        screens::close_surrender_dialog(surrender, *game, menu, hooks);
        const Note* released = named_at(stage, "release-desktop", 0);
        OA_CHECK(released != nullptr && released->a == 1);
    }

    {
        Stage stage;
        auto hooks = hooks_for(stage);
        auto game = new_game();
        screens::LeaveDialog dialog{};
        messages::ControlClick hit{};
        screens::ScreenMenuState menu{};
        menu.lobbied = 1;
        menu.service_flags = 7;
        screens::SessionView service{};
        service.kind = 2;
        service.side = 7;
        service.token = 99;
        stage.session = &service;
        stage.launched = 1;
        stage.hit = "ExitToMainMenu";
        expect_missing("online session", [&] {
            menu.service = 0;
            screens::ui_handle_leave_match_clicks(dialog, hit, *game, menu, hooks);
        });
        menu.service = k_session_ref;
        screens::ui_handle_leave_match_clicks(dialog, hit, *game, menu, hooks);
        const Note* shields = named_at(stage, "shields", 0);
        OA_CHECK(shields != nullptr && shields->b == 1);
    }

    {
        Stage stage;
        auto hooks = hooks_for(stage);
        int pipes[2] = {-1, -1};
        OA_CHECK(pipe(pipes) == 0);
        stage.active_fd = pipes[1];
        stage.caption = "enter#Hi#esc#Bye";
        stage.guide = nullptr;
        screens::ScreenMenuState menu{};
        screens::KeyBindingsPage page{};
        kd::KingdomsWindow parent{};
        expect_missing("placement guide", [&] {
            screens::build_key_bindings(page, parent, menu, hooks);
        });
        if (pipes[1] >= 0)
            close(pipes[1]);
        char reported[64] = {};
        if (pipes[0] >= 0) {
            const ssize_t got = read(pipes[0], reported, sizeof reported - 1);
            close(pipes[0]);
            OA_CHECK(got > 0);
        }
        int last = -1;
        for (char* cursor = reported; *cursor != 0;) {
            last = std::atoi(cursor);
            char* break_at = std::strchr(cursor, '\n');
            if (break_at == nullptr)
                break;
            cursor = break_at + 1;
        }
        OA_CHECK(last == 0);
    }

    {
        Stage stage;
        auto hooks = hooks_for(stage);
        const std::string name(255, 'n');
        screens::ScreenFile file{};
        screens::read_screen_file(file, name.c_str(), hooks);
        const Note* path = named_at(stage, "file", 0);
        OA_CHECK(path != nullptr && path->text.size() == 255);
        OA_CHECK(path != nullptr && path->text.compare(0, 5, "guis\\") == 0);
        OA_CHECK(path != nullptr && path->text.compare(5, 250, name, 0, 250) == 0);
        OA_CHECK(file.stream == 6);
    }

    {
        const int accepted = child_result([] {
            Stage stage;
            auto hooks = hooks_for(stage);
            auto game = new_game();
            screens::ConfirmDialog dialog{};
            stage.message = &dialog.dialog.help.window;
            const std::string body(511, 'C');
            stage.dictionary.push_back({"CAPTION", body});
            screens::ScreenMenuState menu{};
            screens::ui_open_confirm_box(dialog, *game, "CAPTION", 8, 1, menu, hooks);
            const Note* caption = named_at(stage, "set-caption", 0);
            if (caption == nullptr || caption->a != 0x10 || caption->text != body)
                return 2;
            return 0;
        });
        OA_CHECK(accepted == 0);
        Stage stage;
        auto hooks = hooks_for(stage);
        auto game = new_game();
        screens::ConfirmDialog dialog{};
        stage.message = &dialog.dialog.help.window;
        const std::string body(512, 'C');
        stage.dictionary.push_back({"CAPTION", body});
        screens::ScreenMenuState menu{};
        screens::ui_open_confirm_box(dialog, *game, "CAPTION", 8, 1, menu, hooks);
        const Note* caption = named_at(stage, "set-caption", 0);
        OA_CHECK(caption != nullptr && caption->a == 0x10 && caption->text == body);
    }
#endif
}

void check_stops() {
#ifndef _WIN32
    {
        Stage stage;
        auto hooks = hooks_for(stage);
        stage.file_bytes = 0;
        expect_missing("screen file", [&] {
            screens::ScreenFile file{};
            screens::read_screen_file(file, "Nope.gui", hooks);
        });
    }
    {
        screens::ScreenHooks hooks{};
        expect_stop("file size", [&] {
            screens::ScreenFile file{};
            screens::read_screen_file(file, "Nope.gui", hooks);
        });
    }
    {
        Stage stage;
        auto hooks = hooks_for(stage);
        screens::ScreenMenuState menu{};
        stage.caption = "enter#Hi#esc#Bye";
        screens::HelpPrefix panels[5]{};
        for (auto& panel : panels)
            screens::ui_submit_help_line(panel, "Help.gui", 1, menu, hooks);
        auto game = new_game();
        screens::HelpDialog dialog{};
        screens::build_dialog_from_file(dialog, "Box.gui", 1, 0, 0, *game, menu, hooks);
        OA_CHECK(dialog.kept == 1);
        OA_CHECK(count_named(stage, "reserve-text") >= 12);
        const char* first_enter = text_of(&stage, panels[0].enter);
        const char* last_escape = text_of(&stage, panels[4].escape);
        OA_CHECK(first_enter != nullptr && std::strcmp(first_enter, "Hi") == 0);
        OA_CHECK(last_escape != nullptr && std::strcmp(last_escape, "Bye") == 0);
    }
    {
        Stage stage;
        auto hooks = hooks_for(stage);
        auto game = new_game();
        screens::ConfirmDialog dialog{};
        screens::ScreenMenuState menu{};
        expect_missing("confirm message", [&] {
            stage.miss_message = true;
            screens::ui_open_confirm_box(dialog, *game, "LINE", 8, 1, menu, hooks);
        });
    }
    {
        char long_name[140];
        std::memset(long_name, 'a', 131);
        long_name[131] = 0;
        screens::collapse_key_label(long_name);
        OA_CHECK(std::strlen(long_name) == 131 && long_name[0] == 'a');
    }
#endif
}

} // namespace

template <typename Change>
uint32_t word_at(const Change* changes, uint32_t first, uint32_t count, uint32_t offset) {
    uint32_t word = 0;
    int found = 0;
    for (uint32_t index = 0; index < count; ++index) {
        const auto& change = changes[first + index];
        if (change.offset < offset || change.offset >= offset + 4)
            continue;
        word |= static_cast<uint32_t>(change.value) << ((change.offset - offset) * 8);
        ++found;
    }
    OA_CHECK(found == 4);
    return word;
}

template <typename Change>
void expect_listed(
    const void* object, std::size_t size, const Change* changes, uint32_t first, uint32_t count
) {
    const auto* bytes = static_cast<const uint8_t*>(object);
    for (uint32_t index = 0; index < count; ++index) {
        const auto& change = changes[first + index];
        if (change.offset >= size) {
            OA_CHECK(change.offset < size);
            continue;
        }
        OA_CHECK(bytes[change.offset] == change.value);
    }
}

void fill_object(void* object, std::size_t size) {
    std::memset(object, 0xa5, size);
}

void expect_held(const Stage& stage, int64_t code) {
    const Note* selected = named_at(stage, "select-cursor", 0);
    const bool in_table = code >= 0 && static_cast<std::size_t>(code) < stage.cursor_table.size();
    OA_CHECK(
        selected != nullptr && in_table &&
        selected->a == static_cast<int32_t>(stage.cursor_table[static_cast<std::size_t>(code)])
    );
    const Note* applied = named_at(stage, "apply", 0);
    OA_CHECK(applied != nullptr);
}

void expect_not_held(const Stage& stage) {
    OA_CHECK(count_named(stage, "select-cursor") == 0);
    OA_CHECK(count_named(stage, "apply") == 0);
}

int64_t held_cursor_code() {
    OA_CHECK(ui_commit_help_text_calls[0].called == ui_commit_help_text_calls_hold);
    return ui_commit_help_text_calls[0].arguments[1].offset;
}

void check_empty_panel_cases() {
    for (const auto& item : build_empty_panel_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        hooks.panel_calls =
            word_at(build_empty_panel_changes, item.first_change, item.change_count, 0);
        screens::HelpPrefix panel{};
        fill_object(&panel, sizeof panel);
        auto& built = screens::build_empty_panel(panel, hooks);
        OA_CHECK(&built == &panel);
        // The program stores the uninitialised top byte of the address as the lead.
        // This screen stores 0.
        const auto* bytes = reinterpret_cast<const uint8_t*>(&panel);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const auto& change = build_empty_panel_changes[item.first_change + index];
            const bool address_lead =
                (change.offset == 121 || change.offset == 137) && change.value == 0x38;
            if (address_lead) {
                OA_CHECK(bytes[change.offset] == 0);
                continue;
            }
            OA_CHECK(change.offset < sizeof panel);
            OA_CHECK(bytes[change.offset] == change.value);
        }
        OA_CHECK(item.call_count == 1);
        OA_CHECK(build_empty_panel_calls[item.first_call].argument_count == 1);
        OA_CHECK(count_named(stage, "construct-panel") == 1);
        expect_not_held(stage);
    }
}

void check_open_named_cases() {
    for (const auto& item : open_named_screen_file_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        screens::ScreenFile file{};
        fill_object(&file, sizeof file);
        auto& opened = screens::open_named_screen_file(file, "", hooks);
        OA_CHECK(&opened == &file);
        OA_CHECK(item.call_count == 1);
        OA_CHECK(
            open_named_screen_file_calls[item.first_call].called ==
            open_named_screen_file_calls_read_screen
        );
        OA_CHECK(open_named_screen_file_calls[item.first_call].argument_count == 2);
        // The recorded file stays clear because the read was not run. This screen reads it.
        for (uint32_t index = 0; index < item.change_count; ++index)
            OA_CHECK(open_named_screen_file_changes[item.first_change + index].value == 0);
        const Note* path = named_at(stage, "file", 0);
        OA_CHECK(path != nullptr && path->text == "guis\\");
        OA_CHECK(file.bytes != 0);
        OA_CHECK(file.stream == 6);
    }
}

void check_panel_file_cases() {
    const int64_t code = held_cursor_code();
    for (const auto& item : build_panel_from_file_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        hooks.panel_calls =
            word_at(build_panel_from_file_changes, item.first_change, item.change_count, 0);
        screens::HelpPrefix panel{};
        fill_object(&panel, sizeof panel);
        screens::ScreenMenuState menu{};
        auto& built = screens::build_panel_from_file(panel, "", item.flag, menu, hooks);
        OA_CHECK(&built == &panel);
        expect_listed(
            &panel,
            sizeof panel,
            build_panel_from_file_changes,
            item.first_change,
            item.change_count
        );
        OA_CHECK(item.call_count == 2);
        OA_CHECK(build_panel_from_file_calls[item.first_call].argument_count == 1);
        OA_CHECK(
            build_panel_from_file_calls[item.first_call + 1].called ==
            build_panel_from_file_calls_submit
        );
        OA_CHECK(panel.window.enabled == 1);
        OA_CHECK(count_named(stage, "construct-panel") == 1);
        if (static_cast<uint8_t>(item.flag) != 0)
            expect_held(stage, code);
        else
            expect_not_held(stage);
    }
}

void check_empty_dialog_cases() {
    for (const auto& item : build_empty_dialog_cases) {
        Stage stage;
        stage.brush_return = 77;
        auto hooks = hooks_for(stage);
        hooks.dialog_calls =
            word_at(build_empty_dialog_changes, item.first_change, item.change_count, 0);
        screens::HelpDialog dialog{};
        fill_object(&dialog, sizeof dialog);
        auto& built =
            screens::build_empty_dialog(dialog, item.first, item.second, item.third, hooks);
        OA_CHECK(&built == &dialog);
        expect_listed(
            &dialog, sizeof dialog, build_empty_dialog_changes, item.first_change, item.change_count
        );
        OA_CHECK(item.call_count == 2);
        OA_CHECK(
            build_empty_dialog_calls[item.first_call + 1].called == build_empty_dialog_calls_brush
        );
        OA_CHECK(build_empty_dialog_calls[item.first_call + 1].result.offset == 77);
        OA_CHECK(count_named(stage, "brush") == 1);
        expect_not_held(stage);
    }
}

void check_dialog_file_cases() {
    const int64_t code = held_cursor_code();
    for (const auto& item : build_dialog_from_file_cases) {
        Stage stage;
        stage.brush_return = 77;
        stage.parent_returns = {1, 1};
        auto hooks = hooks_for(stage);
        hooks.dialog_calls =
            word_at(build_dialog_from_file_changes, item.first_change, item.change_count, 0);
        screens::HelpDialog dialog{};
        fill_object(&dialog, sizeof dialog);
        auto game = new_game();
        screens::ScreenMenuState menu{};
        auto& built = screens::build_dialog_from_file(
            dialog, "", item.flag, item.place, item.dismiss, *game, menu, hooks
        );
        OA_CHECK(&built == &dialog);
        expect_listed(
            &dialog,
            sizeof dialog,
            build_dialog_from_file_changes,
            item.first_change,
            item.change_count
        );
        OA_CHECK(item.call_count == 3);
        OA_CHECK(
            build_dialog_from_file_calls[item.first_call + 1].called ==
            build_dialog_from_file_calls_commit
        );
        OA_CHECK(count_named(stage, "brush") == 1);
        expect_held(stage, code);
    }
}

void check_submit_cases() {
    for (const auto& item : ui_submit_help_line_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        screens::HelpPrefix panel{};
        fill_object(&panel, sizeof panel);
        screens::ScreenMenuState menu{};
        auto& built = screens::ui_submit_help_line(panel, "", item.flag, menu, hooks);
        OA_CHECK(&built == &panel);
        expect_listed(
            &panel, sizeof panel, ui_submit_help_line_changes, item.first_change, item.change_count
        );
        OA_CHECK(item.call_count == 17);
        OA_CHECK(
            ui_submit_help_line_calls[item.first_call].called ==
            ui_submit_help_line_calls_read_screen
        );
        OA_CHECK(ui_submit_help_line_calls[item.first_call].argument_count == 2);
        if (static_cast<uint8_t>(item.flag) != 0)
            expect_held(stage, held_cursor_code());
        else
            expect_not_held(stage);
    }
}

void check_commit_cases() {
    for (const auto& item : ui_commit_help_text_cases) {
        Stage stage;
        stage.parent_returns = {1};
        auto hooks = hooks_for(stage);
        screens::HelpDialog dialog{};
        auto game = new_game();
        screens::ScreenMenuState menu{};
        menu.open_dialogs = static_cast<int32_t>(item.open_count);
        menu.counted_dialogs = static_cast<int32_t>(item.counted);
        auto& built = screens::ui_commit_help_text(dialog, "", *game, menu, hooks);
        OA_CHECK(&built == &dialog);
        OA_CHECK(item.call_count == 20);
        const auto& hold = ui_commit_help_text_calls[item.first_call];
        OA_CHECK(hold.called == ui_commit_help_text_calls_hold);
        expect_held(stage, hold.arguments[1].offset);
        const auto& applied = ui_commit_help_text_calls[item.first_call + item.call_count - 1];
        OA_CHECK(applied.called == ui_commit_help_text_calls_apply);
        if (item.open_count_written)
            OA_CHECK(menu.open_dialogs == static_cast<int32_t>(item.open_count_after));
        else
            OA_CHECK(menu.open_dialogs == static_cast<int32_t>(item.open_count));
        if (item.counted_written)
            OA_CHECK(menu.counted_dialogs == static_cast<int32_t>(item.counted_after));
        else
            OA_CHECK(menu.counted_dialogs == static_cast<int32_t>(item.counted));
        expect_before(stage, "select-cursor", "load-dialog");
        expect_before(stage, "load-dialog", "apply");
    }
}

void check_widget_file_cases() {
    for (const auto& item : open_widget_file_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        oa_ref32 widget{};
        fill_object(&widget, sizeof widget);
        auto& built = screens::open_widget_file(widget, "", hooks);
        OA_CHECK(&built == &widget);
        expect_listed(
            &widget, sizeof widget, open_widget_file_changes, item.first_change, item.change_count
        );
        OA_CHECK(item.call_count == 3);
        OA_CHECK(open_widget_file_calls[item.first_call].argument_count == 2);
        OA_CHECK(
            open_widget_file_calls[item.first_call + 1].called == open_widget_file_calls_build
        );
        OA_CHECK(
            open_widget_file_calls[item.first_call + 2].called == open_widget_file_calls_close_file
        );
        OA_CHECK(count_named(stage, "build") == 1);
        OA_CHECK(count_named(stage, "finish") == 1);
        const Note* path = named_at(stage, "file", 0);
        OA_CHECK(path != nullptr && path->text == "guis\\");
    }
}

void check_group_cases() {
    for (const auto& item : build_group_box_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        hooks.group_calls =
            word_at(build_group_box_changes, item.first_change, item.change_count, 0);
        kd::KingdomsWindow group{};
        fill_object(&group, sizeof group);
        auto& built = screens::build_group_box(group, "", hooks);
        OA_CHECK(&built == &group);
        expect_listed(
            &group, sizeof group, build_group_box_changes, item.first_change, item.change_count
        );
        OA_CHECK(item.call_count == 6);
        OA_CHECK(build_group_box_calls[item.first_call].called == build_group_box_calls_construct);
        OA_CHECK(
            build_group_box_calls[item.first_call + 5].called == build_group_box_calls_close_file
        );
        OA_CHECK(count_named(stage, "construct-group") == 1);
        OA_CHECK(count_named(stage, "prepare") == 1);
        OA_CHECK(count_named(stage, "load-group") == 1);
        OA_CHECK(count_named(stage, "active") == 1);
        OA_CHECK(count_named(stage, "finish") == 1);
    }
}

void check_help_static_cases() {
    for (const auto& item : build_help_static_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        hooks.help_calls =
            word_at(build_help_static_changes, item.first_change, item.change_count, 0);
        kd::KingdomsWindow created{};
        kd::KingdomsWindow replaced{};
        fill_object(&created, sizeof created);
        screens::ScreenMenuState menu{};
        screens::build_help_static(created, replaced, menu, hooks);
        expect_listed(
            &created,
            sizeof created,
            build_help_static_changes,
            item.first_change,
            item.change_count
        );
        OA_CHECK(item.call_count == 12);
        OA_CHECK(
            build_help_static_calls[item.first_call].called == build_help_static_calls_construct
        );
        OA_CHECK(count_named(stage, "construct-static") == 1);
        OA_CHECK(count_named(stage, "load-static") == 1);
        OA_CHECK(menu.help_statics == 1);
        expect_before(stage, "construct-static", "load-static");
    }
}

void check_surrender_once_cases() {
    for (const auto& item : open_surrender_once_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        auto game = new_game();
        screens::ScreenMenuState menu{};
        menu.surrender_open = 0;
        stage.surrender = nullptr;
        screens::open_surrender_once(*game, static_cast<int32_t>(item.choice), menu, hooks);
        OA_CHECK(item.call_count == 1);
        const auto& call = open_surrender_once_calls[item.first_call];
        OA_CHECK(call.called == open_surrender_once_calls_take);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(call.result.offset == 0);
        const Note* made = named_at(stage, "make-surrender", 0);
        OA_CHECK(made != nullptr && made->a == static_cast<int32_t>(call.arguments[0].offset));
        OA_CHECK(menu.surrender_open == 0);
        OA_CHECK(count_named(stage, "construct-dialog") == 0);
    }
}

void check_confirm_cases() {
    for (const auto& item : ui_confirm_surrender_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        hooks.surrender_calls =
            word_at(ui_confirm_surrender_changes, item.first_change, item.change_count, 0);
        screens::ConfirmDialog dialog{};
        fill_object(&dialog, sizeof dialog);
        auto game = new_game();
        screens::ScreenMenuState menu{};
        menu.surrender_open = item.surrender_open;
        menu.surrender_choice = static_cast<int32_t>(item.surrender_choice);
        screens::ui_confirm_surrender(
            dialog, *game, static_cast<int32_t>(item.choice), menu, hooks
        );
        expect_listed(
            &dialog,
            sizeof dialog,
            ui_confirm_surrender_changes,
            item.first_change,
            item.change_count
        );
        OA_CHECK(item.call_count == 1);
        const auto& call = ui_confirm_surrender_calls[item.first_call];
        OA_CHECK(call.called == ui_confirm_surrender_calls_empty_dialog);
        OA_CHECK(call.argument_count == 4);
        OA_CHECK(dialog.dialog.count_when_open == static_cast<uint8_t>(call.arguments[1].offset));
        OA_CHECK(dialog.dialog.place_when_open == static_cast<uint8_t>(call.arguments[2].offset));
        OA_CHECK(dialog.dialog.dismiss_on_close == static_cast<uint8_t>(call.arguments[3].offset));
        OA_CHECK(count_named(stage, "construct-dialog") == 1);
        OA_CHECK(count_named(stage, "lookup") == 0);
        if (item.surrender_open_written)
            OA_CHECK(menu.surrender_open == item.surrender_open_after);
        if (item.surrender_choice_written)
            OA_CHECK(menu.surrender_choice == static_cast<int32_t>(item.surrender_choice_after));
    }
}

void arm_page(Stage& stage, kd::KingdomsWindow& guide) {
    guide.left = 1;
    guide.top = 2;
    stage.guide = &guide;
}

void check_interface_cases() {
    const int64_t code = held_cursor_code();
    for (const auto& item : ui_bind_interface_options_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        hooks.interface_calls =
            word_at(ui_bind_interface_options_changes, item.first_change, item.change_count, 0);
        screens::InterfaceChoices choices{};
        choices.text_lines = 1;
        stage.choices = &choices;
        kd::KingdomsWindow control_store{};
        kd::KingdomsSlider slider_store{};
        controls[0] = &control_store;
        sliders[0] = &slider_store;
        kd::KingdomsWindow parent{};
        kd::KingdomsWindow guide{};
        arm_page(stage, guide);
        screens::InterfacePage page{};
        screens::ScreenMenuState menu{};
        auto& built = screens::ui_bind_interface_options(page, parent, choices, menu, hooks);
        OA_CHECK(&built == &page);
        OA_CHECK(page.help.window.calls == hooks.interface_calls);
        OA_CHECK(page.options == item.options);
        OA_CHECK(
            page.options ==
            word_at(ui_bind_interface_options_changes, item.first_change, item.change_count, 0x99)
        );
        OA_CHECK(ui_bind_interface_options_changes[item.first_change + 4].offset == 121);
        OA_CHECK(ui_bind_interface_options_changes[item.first_change + 4].value == 0x38);
        OA_CHECK(page.help.enter.lead == 0);
        OA_CHECK(page.help.escape.lead == 0);
        OA_CHECK(item.call_count == 20);
        OA_CHECK(item.change_count == 75);
        OA_CHECK(
            ui_bind_interface_options_calls[item.first_call].called ==
            ui_bind_interface_options_calls_construct
        );
        OA_CHECK(count_named(stage, "construct-panel") == 1);
        OA_CHECK(count_named(stage, "slider-max") == 4);
        expect_held(stage, code);
    }
}

void check_sound_cases() {
    const int64_t code = held_cursor_code();
    for (const auto& item : ui_open_sound_options_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        hooks.sound_calls =
            word_at(ui_open_sound_options_changes, item.first_change, item.change_count, 0);
        screens::SoundChoices sound_choices{};
        kd::KingdomsWindow control_store{};
        kd::KingdomsSlider slider_store{};
        controls[0] = &control_store;
        sliders[0] = &slider_store;
        kd::KingdomsWindow parent{};
        kd::KingdomsWindow guide{};
        arm_page(stage, guide);
        screens::SoundPage page{};
        screens::ScreenMenuState menu{};
        auto& built = screens::ui_open_sound_options(page, parent, sound_choices, menu, hooks);
        OA_CHECK(&built == &page);
        OA_CHECK(page.help.window.calls == hooks.sound_calls);
        OA_CHECK(page.options == item.options);
        uint32_t loud = 0;
        std::memcpy(&loud, reinterpret_cast<const uint8_t*>(&page) + 0xad, sizeof loud);
        OA_CHECK(
            loud ==
            word_at(ui_open_sound_options_changes, item.first_change, item.change_count, 0xad)
        );
        std::memcpy(&loud, reinterpret_cast<const uint8_t*>(&page) + 0xb1, sizeof loud);
        OA_CHECK(
            loud ==
            word_at(ui_open_sound_options_changes, item.first_change, item.change_count, 0xb1)
        );
        OA_CHECK(page.help.enter.lead == 0);
        OA_CHECK(ui_open_sound_options_changes[item.first_change + 4].value == 0x38);
        OA_CHECK(item.call_count == 11);
        OA_CHECK(item.change_count == 59);
        OA_CHECK(
            ui_open_sound_options_calls[item.first_call].called ==
            ui_open_sound_options_calls_construct
        );
        OA_CHECK(count_named(stage, "slider-max") == 1);
        OA_CHECK(count_named(stage, "refresh") == 1);
        expect_before(stage, "slider-max", "refresh");
        expect_held(stage, code);
    }
}

void check_key_cases() {
    const int64_t code = held_cursor_code();
    for (const auto& item : build_key_bindings_cases) {
        Stage stage;
        auto hooks = hooks_for(stage);
        hooks.keys_calls =
            word_at(build_key_bindings_changes, item.first_change, item.change_count, 0);
        kd::KingdomsListBox box{};
        lists[0] = &box;
        kd::KingdomsWindow parent{};
        kd::KingdomsWindow guide{};
        kd::KingdomsWindow templ{};
        kd::KingdomsWindow function_label{};
        kd::KingdomsWindow list_window{};
        arm_page(stage, guide);
        stage.templ = &templ;
        stage.function_label = &function_label;
        stage.list_window = &list_window;
        stage.key_rows = 0;
        screens::KeyBindingsPage page{};
        screens::ScreenMenuState menu{};
        auto& built = screens::build_key_bindings(page, parent, menu, hooks);
        OA_CHECK(&built == &page);
        OA_CHECK(item.parent == 0);
        OA_CHECK(page.help.window.calls == hooks.keys_calls);
        const auto* bytes = reinterpret_cast<const uint8_t*>(&page);
        uint32_t seen = 0;
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const auto& change = build_key_bindings_changes[item.first_change + index];
            if (change.offset < 4)
                OA_CHECK(bytes[change.offset] == change.value);
            ++seen;
        }
        OA_CHECK(seen == item.change_count);
        OA_CHECK(item.call_count == 14);
        OA_CHECK(build_key_bindings_calls[item.first_call].argument_count == 3);
        const Note* count = named_at(stage, "key-count", 0);
        OA_CHECK(count != nullptr && count->a == 0);
        OA_CHECK(count_named(stage, "reserve-phrase") == 0);
        expect_held(stage, code);
    }
}

void check_recorded_builds() {
    check_empty_panel_cases();
    check_open_named_cases();
    check_panel_file_cases();
    check_empty_dialog_cases();
    check_dialog_file_cases();
    check_submit_cases();
    check_commit_cases();
    check_widget_file_cases();
    check_group_cases();
    check_help_static_cases();
    check_surrender_once_cases();
    check_confirm_cases();
    check_interface_cases();
    check_sound_cases();
    check_key_cases();
}

void check_screens() {
    OA_CHECK(screens::not_implemented_routines().empty());
    check_clear_cases();
    check_expand_cases();
    check_help_cases();
    check_count_cases();
    check_click_cases();
    check_panel_keys();
    check_recorded_builds();
    check_screen_file();
    check_panels_and_help();
    check_dialogs();
    check_widget_group_confirm();
    check_help_static_and_keys();
    check_leave_and_surrender();
    check_options();
    check_stops();
    pin_recorded_tables();
    check_pins();
}

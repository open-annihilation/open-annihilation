// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Map and player dialog notifications, edits and the installed controls.
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"

#include "oa/kingdoms/ui/screens_skirmish/room.hpp"

#include "../src/window_store.hpp"
#include "pointer.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using oa::kingdoms::ui::gui::panel::find_deep;
using namespace oa::kingdoms::ui::screens_skirmish;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;

// Reference cases, generated: set kqsvxzqtzj, 6 cases. Do not edit by hand.
enum MapClickBuffer : int8_t {
    map_click_menu,
    map_click_event,
    map_click_widget,
    map_click_label_ok,
    map_click_label_cancel,
    map_click_world,
    map_click_name_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MapClickCase {
    const char* name{};
    MapClickRef self{};
    MapClickRef click{};
    MapClickRef menu_name_ok{};
    MapClickRef menu_name_cancel{};
    uint8_t menu_locked{};
    uint32_t event_code{};
    MapClickRef event_widget{};
    MapClickRef world_ref{};
    /// Index into map_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into map_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MapClickCase map_click_cases[] = {
    {"MapInfo",
     {map_click_menu, 0},
     {map_click_event, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {map_click_widget, 0},
     {-1, 0},
     0,
     0,
     0,
     0},
    {"Cancel",
     {map_click_menu, 0},
     {map_click_event, 0},
     {-1, 0},
     {map_click_label_cancel, 0},
     0u,
     0u,
     {map_click_widget, 0},
     {map_click_world, 0},
     0,
     1,
     0,
     1},
    {"OK",
     {map_click_menu, 0},
     {map_click_event, 0},
     {map_click_label_ok, 0},
     {-1, 0},
     1u,
     0u,
     {map_click_widget, 0},
     {-1, 0},
     1,
     1,
     1,
     0},
    {"OK",
     {map_click_menu, 0},
     {map_click_event, 0},
     {map_click_label_ok, 0},
     {-1, 0},
     0u,
     0u,
     {map_click_widget, 0},
     {map_click_world, 0},
     2,
     1,
     1,
     2},
    {"MapList",
     {map_click_menu, 0},
     {map_click_event, 0},
     {map_click_label_ok, 0},
     {-1, 0},
     0u,
     1u,
     {map_click_widget, 0},
     {-1, 0},
     3,
     0,
     3,
     1},
    {"MapList",
     {map_click_menu, 0},
     {map_click_event, 0},
     {map_click_label_ok, 0},
     {-1, 0},
     0u,
     2u,
     {map_click_widget, 0},
     {map_click_world, 0},
     3,
     1,
     4,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapClickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MapClickChange map_click_changes[] = {
    {map_click_menu, 23, 0x01},
    {map_click_menu, 23, 0x01},
    {map_click_menu, 23, 0x01},
    {map_click_menu, 23, 0x01},
};

enum MapClickCalled : uint8_t {
    map_click_calls_choose,
    map_click_calls_refresh,
    map_click_calls_map_click
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MapClickCall {
    MapClickCalled called{};
    uint8_t argument_count{};
    MapClickRef arguments[2]{};
    MapClickRef result{};
};

inline constexpr MapClickCall map_click_calls[] = {
    {map_click_calls_choose, 2, {{-1, 0}, {map_click_label_cancel, 0}}, {-1, 0}},
    {map_click_calls_choose, 2, {{-1, 0}, {map_click_label_ok, 0}}, {-1, 0}},
    {map_click_calls_refresh, 1, {{map_click_menu, 0}}, {-1, 0}},
    {map_click_calls_map_click, 1, {{map_click_menu, 0}}, {-1, 0}},
    {map_click_calls_map_click, 1, {{map_click_menu, 0}}, {-1, 0}},
    {map_click_calls_choose, 2, {{-1, 0}, {map_click_label_ok, 0}}, {-1, 0}},
    {map_click_calls_refresh, 1, {{map_click_menu, 0}}, {-1, 0}},
};

// End of reference cases kqsvxzqtzj.
// Reference cases, generated: set qsgzvppvhv, 7 cases. Do not edit by hand.
enum PlayerClickBuffer : int8_t {
    player_click_dialog,
    player_click_event,
    player_click_label,
    player_click_button,
    player_click_players,
    player_click_campaigns,
    player_click_edit,
    player_click_player_row,
    player_click_campaign_row,
    player_click_player_label,
    player_click_campaign_label,
    player_click_player_text,
    player_click_campaign_text,
    player_click_manager,
    player_click_ui,
    player_click_ada,
    player_click_realm,
    player_click_pattern,
    player_click_panel,
    player_click_table,
    player_click_popup
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayerClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlayerClickCase {
    const char* name{};
    PlayerClickRef self{};
    PlayerClickRef click{};
    int32_t event_kind{};
    int32_t players_count{};
    int32_t players_selection{};
    int32_t campaigns_count{};
    int32_t campaigns_selection{};
    uint32_t edit_length{};
    uint32_t account_length{};
    uint32_t empty{};
    /// Index into player_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into player_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlayerClickCase player_click_cases[] = {
    {"Cancel",
     {player_click_dialog, 0},
     {player_click_event, 0},
     2,
     1,
     0,
     1,
     5,
     0u,
     3u,
     4294967295u,
     0,
     1,
     0,
     0},
    {"OK",
     {player_click_dialog, 0},
     {player_click_event, 0},
     2,
     1,
     0,
     1,
     5,
     0u,
     3u,
     4294967295u,
     1,
     1,
     0,
     13},
    {"Delete",
     {player_click_dialog, 0},
     {player_click_event, 0},
     2,
     1,
     0,
     1,
     5,
     0u,
     3u,
     4294967295u,
     2,
     0,
     13,
     13},
    {"PlayerList",
     {player_click_dialog, 0},
     {player_click_event, 0},
     1,
     1,
     0,
     1,
     5,
     0u,
     3u,
     4294967295u,
     2,
     0,
     26,
     13},
    {"PlayerList",
     {player_click_dialog, 0},
     {player_click_event, 0},
     2,
     1,
     0,
     1,
     5,
     0u,
     3u,
     4294967295u,
     2,
     1,
     39,
     14},
    {"Cancel",
     {player_click_dialog, 0},
     {player_click_event, 0},
     2,
     1,
     0,
     1,
     5,
     0u,
     0u,
     4294967295u,
     3,
     1,
     53,
     4},
    {"OK",
     {player_click_dialog, 0},
     {player_click_event, 0},
     2,
     1,
     0,
     1,
     5,
     3u,
     0u,
     4294967295u,
     4,
     1,
     57,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlayerClickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlayerClickChange player_click_changes[] = {
    {player_click_dialog, 23, 0x01},
    {player_click_dialog, 23, 0x01},
    {player_click_dialog, 23, 0x01},
    {player_click_dialog, 23, 0x01},
    {player_click_dialog, 23, 0x01},
};

enum PlayerClickCalled : uint8_t {
    player_click_calls_child,
    player_click_calls_cast,
    player_click_calls_row,
    player_click_calls_manager,
    player_click_calls_lock,
    player_click_calls_unlock,
    player_click_calls_text,
    player_click_calls_notify,
    player_click_calls_submit,
    player_click_calls_free,
    player_click_calls_lookup,
    player_click_calls_allocate,
    player_click_calls_prompt,
    player_click_calls_panel,
    player_click_calls_detach,
    player_click_calls_destroy,
    player_click_calls_make,
    player_click_calls_menu,
    player_click_calls_assign,
    player_click_calls_edit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlayerClickCall {
    PlayerClickCalled called{};
    uint8_t argument_count{};
    PlayerClickRef arguments[5]{};
    PlayerClickRef result{};
};

inline constexpr PlayerClickCall player_click_calls[] = {
    {player_click_calls_child, 3, {{player_click_dialog, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {player_click_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {player_click_calls_child,
     3,
     {{player_click_dialog, 0}, {-3, 0}, {-1, 0}},
     {player_click_players, 0}},
    {player_click_calls_cast,
     5,
     {{player_click_players, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {player_click_players, 0}},
    {player_click_calls_row, 2, {{player_click_players, 0}, {-1, 0}}, {player_click_player_row, 0}},
    {player_click_calls_child,
     3,
     {{player_click_player_row, 0}, {-3, 0}, {-1, 0}},
     {player_click_player_label, 0}},
    {player_click_calls_manager, 0, {}, {player_click_manager, 0}},
    {player_click_calls_lock, 1, {{player_click_manager, 0}}, {player_click_ui, 0}},
    {player_click_calls_text, 3, {{player_click_ui, 0}, {-1, 312}, {-2, 0}}, {player_click_ada, 0}},
    {player_click_calls_notify, 2, {{player_click_dialog, 0}, {player_click_ada, 0}}, {-1, 0}},
    {player_click_calls_free, 1, {{player_click_ada, 0}}, {-1, 0}},
    {player_click_calls_manager, 0, {}, {player_click_manager, 0}},
    {player_click_calls_unlock, 1, {{player_click_manager, 0}}, {-1, 0}},
    {player_click_calls_child,
     3,
     {{player_click_dialog, 0}, {-3, 0}, {-1, 0}},
     {player_click_players, 0}},
    {player_click_calls_cast,
     5,
     {{player_click_players, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {player_click_players, 0}},
    {player_click_calls_row, 2, {{player_click_players, 0}, {-1, 0}}, {player_click_player_row, 0}},
    {player_click_calls_child,
     3,
     {{player_click_player_row, 0}, {-3, 0}, {-1, 0}},
     {player_click_player_label, 0}},
    {player_click_calls_manager, 0, {}, {player_click_manager, 0}},
    {player_click_calls_lock, 1, {{player_click_manager, 0}}, {player_click_ui, 0}},
    {player_click_calls_text, 3, {{player_click_ui, 0}, {-1, 312}, {-2, 0}}, {player_click_ada, 0}},
    {player_click_calls_lookup, 1, {{-3, 0}}, {player_click_pattern, 0}},
    {player_click_calls_allocate, 1, {{-1, 171}}, {player_click_popup, 0}},
    {player_click_calls_prompt, 4, {{player_click_popup, 0}, {-2, 0}, {-1, 4}, {-3, 0}}, {-1, 0}},
    {player_click_calls_free, 1, {{player_click_ada, 0}}, {-1, 0}},
    {player_click_calls_manager, 0, {}, {player_click_manager, 0}},
    {player_click_calls_unlock, 1, {{player_click_manager, 0}}, {-1, 0}},
    {player_click_calls_cast,
     5,
     {{player_click_players, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {player_click_players, 0}},
    {player_click_calls_row, 2, {{player_click_players, 0}, {-1, 0}}, {player_click_player_row, 0}},
    {player_click_calls_child,
     3,
     {{player_click_player_row, 0}, {-3, 0}, {-1, 0}},
     {player_click_player_label, 0}},
    {player_click_calls_manager, 0, {}, {player_click_manager, 0}},
    {player_click_calls_lock, 1, {{player_click_manager, 0}}, {player_click_ui, 0}},
    {player_click_calls_text, 3, {{player_click_ui, 0}, {-1, 312}, {-2, 0}}, {player_click_ada, 0}},
    {player_click_calls_child,
     3,
     {{player_click_dialog, 0}, {-3, 0}, {-1, 0}},
     {player_click_edit, 0}},
    {player_click_calls_cast,
     5,
     {{player_click_edit, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {player_click_edit, 0}},
    {player_click_calls_assign, 3, {{-2, 0}, {player_click_ada, 0}, {-1, 3}}, {-1, 0}},
    {player_click_calls_edit,
     5,
     {{player_click_edit, 0}, {-1, 56}, {player_click_ada, 0}, {-1, 3}, {-1, 3}},
     {-1, 0}},
    {player_click_calls_free, 1, {{player_click_ada, 0}}, {-1, 0}},
    {player_click_calls_manager, 0, {}, {player_click_manager, 0}},
    {player_click_calls_unlock, 1, {{player_click_manager, 0}}, {-1, 0}},
    {player_click_calls_cast,
     5,
     {{player_click_players, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {player_click_players, 0}},
    {player_click_calls_row, 2, {{player_click_players, 0}, {-1, 0}}, {player_click_player_row, 0}},
    {player_click_calls_child,
     3,
     {{player_click_player_row, 0}, {-3, 0}, {-1, 0}},
     {player_click_player_label, 0}},
    {player_click_calls_manager, 0, {}, {player_click_manager, 0}},
    {player_click_calls_lock, 1, {{player_click_manager, 0}}, {player_click_ui, 0}},
    {player_click_calls_text, 3, {{player_click_ui, 0}, {-1, 312}, {-2, 0}}, {player_click_ada, 0}},
    {player_click_calls_child,
     3,
     {{player_click_dialog, 0}, {-3, 0}, {-1, 0}},
     {player_click_edit, 0}},
    {player_click_calls_cast,
     5,
     {{player_click_edit, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {player_click_edit, 0}},
    {player_click_calls_assign, 3, {{-2, 0}, {player_click_ada, 0}, {-1, 3}}, {-1, 0}},
    {player_click_calls_edit,
     5,
     {{player_click_edit, 0}, {-1, 56}, {player_click_ada, 0}, {-1, 3}, {-1, 3}},
     {-1, 0}},
    {player_click_calls_notify, 2, {{player_click_dialog, 0}, {player_click_ada, 0}}, {-1, 0}},
    {player_click_calls_free, 1, {{player_click_ada, 0}}, {-1, 0}},
    {player_click_calls_manager, 0, {}, {player_click_manager, 0}},
    {player_click_calls_unlock, 1, {{player_click_manager, 0}}, {-1, 0}},
    {player_click_calls_panel, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {player_click_calls_allocate, 1, {{-1, 153}}, {player_click_popup, 0}},
    {player_click_calls_make, 3, {{player_click_popup, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {player_click_calls_menu, 1, {{player_click_popup, 0}}, {-1, 0}},
    {player_click_calls_child,
     3,
     {{player_click_dialog, 0}, {-3, 0}, {-1, 0}},
     {player_click_edit, 0}},
    {player_click_calls_cast,
     5,
     {{player_click_edit, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {player_click_edit, 0}},
    {player_click_calls_notify, 2, {{player_click_dialog, 0}, {player_click_ada, 0}}, {-1, 0}},
};
// End of reference cases qsgzvppvhv.

// Reference cases, generated: set gygszxpytz, 2 cases. Do not edit by hand.
enum ProfileAnswerBuffer : int8_t {
    profile_answer_players,
    profile_answer_edit,
    profile_answer_player_row,
    profile_answer_player_label,
    profile_answer_player_text,
    profile_answer_manager,
    profile_answer_ui,
    profile_answer_ada,
    profile_answer_panel
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProfileAnswerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProfileAnswerCase {
    const char* name{};
    int32_t choice{};
    int32_t players_count{};
    int32_t players_selection{};
    uint32_t edit_length{};
    /// Index into profile_answer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProfileAnswerCase profile_answer_cases[] = {
    {"yes", 4, 1, 0, 0u, 0, 27},
    {"no", 8, 1, 0, 0u, 27, 0},
};

enum ProfileAnswerCalled : uint8_t {
    profile_answer_calls_child,
    profile_answer_calls_cast,
    profile_answer_calls_row,
    profile_answer_calls_manager,
    profile_answer_calls_lock,
    profile_answer_calls_unlock,
    profile_answer_calls_text,
    profile_answer_calls_free,
    profile_answer_calls_panel,
    profile_answer_calls_edit,
    profile_answer_calls_format_name,
    profile_answer_calls_make_path,
    profile_answer_calls_resolve,
    profile_answer_calls_count_files,
    profile_answer_calls_retire,
    profile_answer_calls_reload,
    profile_answer_calls_empty,
    profile_answer_calls_text_copy
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProfileAnswerCall {
    ProfileAnswerCalled called{};
    uint8_t argument_count{};
    ProfileAnswerRef arguments[5]{};
    ProfileAnswerRef result{};
};

inline constexpr ProfileAnswerCall profile_answer_calls[] = {
    {profile_answer_calls_manager, 0, {}, {profile_answer_manager, 0}},
    {profile_answer_calls_lock, 1, {{profile_answer_manager, 0}}, {profile_answer_ui, 0}},
    {profile_answer_calls_panel, 2, {{-3, 0}, {-1, 0}}, {profile_answer_panel, 0}},
    {profile_answer_calls_cast,
     5,
     {{profile_answer_panel, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {profile_answer_panel, 0}},
    {profile_answer_calls_child,
     3,
     {{profile_answer_panel, 0}, {-3, 0}, {-1, 0}},
     {profile_answer_players, 0}},
    {profile_answer_calls_cast,
     5,
     {{profile_answer_players, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {profile_answer_players, 0}},
    {profile_answer_calls_row,
     2,
     {{profile_answer_players, 0}, {-1, 0}},
     {profile_answer_player_row, 0}},
    {profile_answer_calls_child,
     3,
     {{profile_answer_player_row, 0}, {-3, 0}, {-1, 0}},
     {profile_answer_player_label, 0}},
    {profile_answer_calls_manager, 0, {}, {profile_answer_manager, 0}},
    {profile_answer_calls_lock, 1, {{profile_answer_manager, 0}}, {profile_answer_ui, 0}},
    {profile_answer_calls_text,
     3,
     {{profile_answer_ui, 0}, {-1, 312}, {-2, 0}},
     {profile_answer_ada, 0}},
    {profile_answer_calls_format_name,
     4,
     {{-2, 0}, {-3, 0}, {-3, 0}, {profile_answer_ada, 0}},
     {-1, 0}},
    {profile_answer_calls_make_path, 4, {{-2, 0}, {-2, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {profile_answer_calls_resolve, 1, {{-1, 0}}, {-1, 0}},
    {profile_answer_calls_count_files, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {profile_answer_calls_retire, 1, {{-2, 0}}, {-1, 0}},
    {profile_answer_calls_free, 1, {{profile_answer_ada, 0}}, {-1, 0}},
    {profile_answer_calls_reload, 1, {{profile_answer_panel, 0}}, {-1, 0}},
    {profile_answer_calls_child,
     3,
     {{profile_answer_panel, 0}, {-3, 0}, {-1, 0}},
     {profile_answer_edit, 0}},
    {profile_answer_calls_cast,
     5,
     {{profile_answer_edit, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {profile_answer_edit, 0}},
    {profile_answer_calls_empty, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {profile_answer_calls_text_copy, 4, {{-2, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {profile_answer_calls_edit,
     5,
     {{profile_answer_edit, 0}, {-1, 56}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {profile_answer_calls_manager, 0, {}, {profile_answer_manager, 0}},
    {profile_answer_calls_unlock, 1, {{profile_answer_manager, 0}}, {-1, 0}},
    {profile_answer_calls_manager, 0, {}, {profile_answer_manager, 0}},
    {profile_answer_calls_unlock, 1, {{profile_answer_manager, 0}}, {-1, 0}},
};
// End of reference cases gygszxpytz.

Widget control(Kind kind, std::string_view name) {
    Widget made{};
    made.kind = kind;
    made.name.text = name;
    made.enabled = 1;
    made.state = 2;
    made.state_count = 3;
    made.height = 19;
    return made;
}

Widget fixture(std::string_view name) {
    auto root = control(Kind::dialog, name);
    root.children = {control(Kind::button, "OK"), control(Kind::button, "Cancel")};
    if (name == "playerdialogue") {
        root.children.push_back(control(Kind::button, "Delete"));
        root.children.push_back(control(Kind::list_box, "PlayerList"));
        root.children.push_back(control(Kind::single_edit, "PlayerEditName"));
        root.children.push_back(control(Kind::group_box, "ListNameTemplate"));
        root.children.back().children.push_back(control(Kind::static_widget, "PlayerName"));
    } else {
        if (name == "choosemap") {
            root.children.push_back(control(Kind::list_box, "MapList"));
            root.children.push_back(control(Kind::group_box, "MapNameEntryTemplate"));
        } else {
            root.children.pop_back();
        }
        root.children.push_back(control(Kind::static_widget, "MapView"));
        root.children.push_back(control(Kind::list_box, "MapInfo"));
        root.children.back().height = 97;
        root.children.push_back(control(Kind::group_box, "LineTemplate"));
    }
    return root;
}

Widget* named(Widget& root, std::string_view name) {
    for (auto& child : root.children) {
        if (child.name.text == name)
            return &child;
        if (auto* found = named(child, name))
            return found;
    }
    return nullptr;
}

void map_notifications(Widget& chooser, Widget& viewer) {
    for (const auto& item : map_click_cases) {
        PlayerProfiles players{};
        Dialogs dialog(nullptr, players);
        auto& root = item.menu_locked ? viewer : chooser;
        OA_CHECK(dialog.open_map(root, item.menu_locked != 0, "Castle"));
        auto* sender = named(root, item.name);
        OA_CHECK(sender);
        if (!sender)
            continue;
        dialog.select_map("Iapur Narrows");
        const auto reply = dialog.click(*sender, item.event_code == 2);
        DialogAction expected = item.menu_locked ? DialogAction::accept : DialogAction::none;
        std::string_view map = item.menu_locked ? "Castle" : "Iapur Narrows";
        for (const auto& call :
             std::span(map_click_calls).subspan(item.first_call, item.call_count)) {
            if (call.called == map_click_calls_map_click)
                expected = DialogAction::changed;
            else if (call.called == map_click_calls_refresh)
                expected = DialogAction::accept;
            else if (call.arguments[1].buffer == map_click_label_cancel) {
                expected = DialogAction::cancel;
                map = "Castle";
            }
        }
        OA_CHECK(reply == expected);
        OA_CHECK(dialog.map() == map);
        const bool closed = reply == DialogAction::accept || reply == DialogAction::cancel;
        OA_CHECK(closed == (item.change_count && map_click_changes[item.first_change].value == 1));
        if (closed)
            OA_CHECK(dialog.key(13) == DialogAction::none);
        OA_CHECK(named(root, "LineTemplate")->enabled == 0);
        OA_CHECK(named(root, "MapInfo")->last_row == 4);
        OA_CHECK(named(root, "MapInfo")->selection == -1);
        OA_CHECK(named(root, "MapInfo")->first_row == 0);
        OA_CHECK(named(root, "MapInfo")->item_count == 0);
        OA_CHECK(named(root, "MapView")->enabled == 1);
        if (!item.menu_locked)
            OA_CHECK(named(root, "MapNameEntryTemplate")->enabled == 0);
    }
}

void player_notifications(Widget& root) {
    for (const auto& item : player_click_cases) {
        PlayerProfiles players{};
        Dialogs dialog(nullptr, players);
        OA_CHECK(dialog.open_players(root, item.account_length ? "Ada" : ""));
        auto* sender = named(root, item.name);
        auto* line = named(root, "PlayerEditName");
        auto* list = named(root, "PlayerList");
        OA_CHECK(sender && line && list);
        if (!sender || !line || !list)
            continue;
        list->selection = item.players_selection;
        if (item.edit_length) {
            for (char letter : std::string_view("Ada"))
                OA_CHECK(dialog.key(letter) == DialogAction::changed);
            OA_CHECK(line->edit_text.length == static_cast<int32_t>(item.edit_length));
        }
        auto reply = dialog.click(*sender, item.event_kind == 2);
        auto expected = DialogAction::cancel;
        for (const auto& call :
             std::span(player_click_calls).subspan(item.first_call, item.call_count)) {
            if (call.called == player_click_calls_notify) {
                OA_CHECK(dialog.player() == "Ada");
                expected = DialogAction::accept;
            } else if (call.called == player_click_calls_prompt) {
                OA_CHECK(dialog.question() == "Delete Ada?");
                expected = DialogAction::changed;
            } else if (call.called == player_click_calls_edit) {
                OA_CHECK(line->edit_text.text == "Ada");
                OA_CHECK(line->caret == call.arguments[3].offset);
                expected = DialogAction::changed;
            } else if (call.called == player_click_calls_menu) {
                expected = DialogAction::main_menu;
            }
        }
        OA_CHECK(reply == expected);
        const bool closed = reply == DialogAction::accept || reply == DialogAction::cancel ||
                            reply == DialogAction::main_menu;
        OA_CHECK(
            closed == (item.change_count && player_click_changes[item.first_change].value == 1)
        );
        if (closed)
            OA_CHECK(dialog.key(27) == DialogAction::none);
    }
}

void profile_list(Widget& root) {
    PlayerProfiles players{};
    Dialogs dialog(nullptr, players);
    OA_CHECK(dialog.key(13) == DialogAction::none);
    OA_CHECK(dialog.open_players(root, ""));
    auto* list = named(root, "PlayerList");
    auto* ok = named(root, "OK");
    auto* remove = named(root, "Delete");
    auto* line = named(root, "PlayerEditName");
    OA_CHECK(list && ok && remove && line);
    if (!list || !ok || !remove || !line)
        return;
    OA_CHECK(ok->state == 0 && list->selection == -1);
    OA_CHECK(dialog.key(13) == DialogAction::none);
    OA_CHECK(dialog.key(8) == DialogAction::changed);
    OA_CHECK(dialog.key(31) == DialogAction::none);
    OA_CHECK(dialog.key(256) == DialogAction::none);
    OA_CHECK(dialog.key(' ') == DialogAction::changed);
    OA_CHECK(dialog.key(255) == DialogAction::changed);
    OA_CHECK(line->edit_text.length == 2);
    OA_CHECK(dialog.key(8) == DialogAction::changed);
    OA_CHECK(dialog.key(8) == DialogAction::changed);
    OA_CHECK(ok->state == 0);
    OA_CHECK(dialog.key('A') == DialogAction::changed);
    OA_CHECK(dialog.key('d') == DialogAction::changed);
    OA_CHECK(dialog.key('a') == DialogAction::changed);
    OA_CHECK(ok->state == 2 && line->edit_text.text == "Ada");
    OA_CHECK(line->caret == 3 && line->edit_text.length == 3);
    // The caret keys, as the application hands them over.
    const auto press = [&](int32_t device) {
        return dialog.key(oa::kingdoms::app::setup_key(device));
    };
    OA_CHECK(press(0x4000004a) == DialogAction::changed && line->caret == 0);
    OA_CHECK(press(0x7f) == DialogAction::changed && line->edit_text.text == "da");
    OA_CHECK(dialog.key('A') == DialogAction::changed && line->caret == 1);
    OA_CHECK(line->edit_text.text == "Ada");
    OA_CHECK(press(0x4000004f) == DialogAction::changed && line->caret == 2);
    OA_CHECK(press(0x4000004d) == DialogAction::changed && line->caret == 3);
    OA_CHECK(press(0x40000052) == DialogAction::none);
    OA_CHECK(dialog.key(13) == DialogAction::accept);
    OA_CHECK(dialog.player() == "Ada");
    OA_CHECK(dialog.open_players(root, "Tom"));
    OA_CHECK(dialog.players() == std::vector<std::string>({"Ada", "Tom"}));
    OA_CHECK(list->item_count == 2 && list->selection == 0 && list->first_row == 0);
    list->selection = -1;
    OA_CHECK(dialog.click(*remove) == DialogAction::none);
    list->selection = 2;
    OA_CHECK(dialog.click(*remove) == DialogAction::none);
    list->selection = 1;
    OA_CHECK(dialog.click(*list) == DialogAction::changed);
    OA_CHECK(line->edit_text.text == "Tom");
    OA_CHECK(dialog.click(*remove) == DialogAction::changed);
    OA_CHECK(dialog.question() == "Delete Tom?");
    OA_CHECK(dialog.key('x') == DialogAction::none);
    OA_CHECK(dialog.click(*ok) == DialogAction::none);
    OA_CHECK(dialog.key(27) == DialogAction::changed);
    OA_CHECK(dialog.question().empty());
    OA_CHECK(list->item_count == 2);
    OA_CHECK(dialog.click(*remove) == DialogAction::changed);
    OA_CHECK(dialog.key(13) == DialogAction::changed);
    OA_CHECK(dialog.question().empty() && line->edit_text.text.empty());
    OA_CHECK(dialog.players() == std::vector<std::string>({"Ada"}));
    OA_CHECK(list->item_count == 1 && list->selection == 0);
    OA_CHECK(dialog.key(13) == DialogAction::accept);
    OA_CHECK(dialog.player() == "Ada");
    OA_CHECK(dialog.open_players(root, "Ada"));
    OA_CHECK(dialog.players().size() == 1);
    OA_CHECK(dialog.key(27) == DialogAction::cancel);
}

void invalid_controls() {
    PlayerProfiles players{};
    Dialogs dialog(nullptr, players);
    for (const auto* name :
         {"OK", "Cancel", "PlayerEditName", "ListNameTemplate", "PlayerList", "PlayerName"}) {
        auto root = fixture("playerdialogue");
        named(root, name)->kind = Kind::window;
        OA_CHECK(!dialog.open_players(root, "Ada"));
    }
    for (const auto* name : {"OK", "Cancel", "MapList", "LineTemplate", "MapInfo", "MapView"}) {
        auto root = fixture("choosemap");
        named(root, name)->kind = Kind::window;
        OA_CHECK(!dialog.open_map(root, false, "Castle"));
    }
    // A negative extent cannot define a visible range.
    auto malformed = fixture("viewmap");
    auto* info = named(malformed, "MapInfo");
    info->height = -19;
    info->last_row = -1;
    OA_CHECK(dialog.open_map(malformed, true, "Castle"));
    OA_CHECK(info->last_row == -1);
    auto player = fixture("playerdialogue");
    auto* ok = named(player, "OK");
    ok->state_count = 1;
    OA_CHECK(dialog.open_players(player, {}));
    OA_CHECK(ok->state == 0);
    OA_CHECK(dialog.key('A') == DialogAction::changed);
    for (int key : {0, 7, 9, 31, 256, 512}) {
        OA_CHECK(dialog.key(key) == DialogAction::none);
        OA_CHECK(named(player, "PlayerEditName")->edit_text.text == "A");
    }
    OA_CHECK(ok->state == 0);
    auto view = fixture("viewmap");
    OA_CHECK(dialog.open_map(view, true, "Castle"));
    OA_CHECK(dialog.key('a') == DialogAction::none);
    auto copy = *named(view, "OK");
    OA_CHECK(dialog.click(copy) == DialogAction::none);
    OA_CHECK(dialog.key(27) == DialogAction::cancel);
    OA_CHECK(dialog.key(13) == DialogAction::none);
}

namespace fs = std::filesystem;

void profile_answers() {
    for (const auto& answer : profile_answer_cases) {
        const auto folder = oa::test::make_scratch_directory("player-dialog");
        const auto profile = folder / "Ada";
        fs::create_directory(profile);
        auto root = fixture("playerdialogue");
        PlayerProfiles account{};
        account.folder = folder;
        Dialogs dialog(nullptr, account);
        OA_CHECK(dialog.open_players(root, {}));
        const auto* list = named(root, "PlayerList");
        auto* line = named(root, "PlayerEditName");
        OA_CHECK(list->item_count == answer.players_count);
        OA_CHECK(list->selection == answer.players_selection);
        OA_CHECK(line->edit_text.text.size() == answer.edit_length);
        OA_CHECK(dialog.click(*named(root, "Delete")) == DialogAction::changed);
        OA_CHECK(dialog.question() == "Delete Ada?");
        OA_CHECK(dialog.key(answer.choice == 4 ? 13 : 27) == DialogAction::changed);
        OA_CHECK(dialog.question().empty());
        bool removed = false;
        for (const auto& call :
             std::span(profile_answer_calls).subspan(answer.first_call, answer.call_count)) {
            if (call.called == profile_answer_calls_row)
                OA_CHECK(call.arguments[1].offset == answer.players_selection);
            if (call.called == profile_answer_calls_retire)
                removed = true;
            if (call.called == profile_answer_calls_reload)
                OA_CHECK(list->item_count == 0 && list->selection == -1);
            if (call.called == profile_answer_calls_edit)
                OA_CHECK(line->edit_text.length == call.arguments[3].offset);
        }
        OA_CHECK(fs::is_directory(profile) == !removed);
        OA_CHECK(dialog.players().empty() == removed);
        OA_CHECK(dialog.open_players(root, {}));
        OA_CHECK(dialog.players().empty() == removed);
        fs::remove_all(folder);
    }
}

void profile_storage() {
    const auto scratch = oa::test::make_scratch_directory("campaign-players");
    const auto folder = scratch / "users";
    auto root = fixture("playerdialogue");
    PlayerProfiles account{};
    account.folder = folder;
    {
        Dialogs dialog(nullptr, account);
        OA_CHECK(dialog.open_players(root, {}));
        for (char key : std::string_view("Ada"))
            OA_CHECK(dialog.key(key) == DialogAction::changed);
        OA_CHECK(dialog.key(13) == DialogAction::accept);
        OA_CHECK(dialog.key(13) == DialogAction::none);
        OA_CHECK(account.current == "Ada");
        OA_CHECK(fs::is_directory(folder / "Ada"));
    }
    {
        std::ofstream(folder / "Ada" / "chapter.tak") << "campaign";
        fs::create_directory(folder / ".removed-1");
        std::ofstream(folder / "existing") << "keep";
        fs::create_directory(scratch / "elsewhere");
        std::error_code link_error;
        fs::create_directory_symlink(scratch / "elsewhere", folder / "link", link_error);
        PlayerProfiles reopened{};
        reopened.folder = folder;
        Dialogs dialog(nullptr, reopened);
        for (const auto* invalid :
             {"../escape", "x/y", "x\\y", "x:y", ".hidden", "x ", "x.", "existing"}) {
            OA_CHECK(dialog.open_players(root, {}));
            OA_CHECK(reopened.names == std::vector<std::string>{"Ada"});
            for (char key : std::string_view(invalid))
                OA_CHECK(dialog.key(key) == DialogAction::changed);
            OA_CHECK(dialog.key(13) == DialogAction::changed);
            OA_CHECK(dialog.key(27) == DialogAction::main_menu);
            OA_CHECK(reopened.current.empty());
        }
        OA_CHECK(!fs::exists(scratch / "escape"));
        if (!link_error && fs::is_symlink(fs::symlink_status(folder / "link", link_error))) {
            OA_CHECK(dialog.open_players(root, {}));
            for (char key : std::string_view("link"))
                OA_CHECK(dialog.key(key) == DialogAction::changed);
            OA_CHECK(dialog.key(13) == DialogAction::changed);
            OA_CHECK(reopened.current.empty());
            // The same check applies to the parent of a new profile.
            reopened.folder = folder / "link";
            OA_CHECK(dialog.open_players(root, {}));
            for (char key : std::string_view("Bob"))
                OA_CHECK(dialog.key(key) == DialogAction::changed);
            OA_CHECK(dialog.key(13) == DialogAction::changed);
            OA_CHECK(reopened.current.empty());
            OA_CHECK(!fs::exists(scratch / "elsewhere" / "Bob"));
            reopened.folder = folder;
            // Confirming a pending removal must recheck the save directory.
            // The profile list was opened before the root changed.
            OA_CHECK(dialog.open_players(root, {}));
            OA_CHECK(dialog.click(*named(root, "Delete")) == DialogAction::changed);
            fs::create_directory(scratch / "elsewhere" / "Ada");
            reopened.folder = folder / "link";
            OA_CHECK(dialog.key(13) == DialogAction::changed);
            OA_CHECK(fs::is_directory(scratch / "elsewhere" / "Ada"));
            OA_CHECK(reopened.names == std::vector<std::string>{"Ada"});
            reopened.folder = folder;
        }
        OA_CHECK(dialog.open_players(root, {}));
        OA_CHECK(dialog.click(*named(root, "PlayerList"), true) == DialogAction::accept);
        OA_CHECK(reopened.current == "Ada");
        OA_CHECK(dialog.open_players(root, {}));
        OA_CHECK(dialog.click(*named(root, "Delete")) == DialogAction::changed);
        OA_CHECK(dialog.key(13) == DialogAction::changed);
        OA_CHECK(reopened.current.empty() && reopened.names.empty());
        OA_CHECK(!fs::exists(folder / "Ada"));
        OA_CHECK(fs::is_regular_file(folder / ".removed-2" / "Ada" / "chapter.tak"));
        OA_CHECK(dialog.open_players(root, {}));
        OA_CHECK(reopened.names.empty());

        fs::create_directory(folder / "walk");
        OA_CHECK(dialog.open_players(root, {}));
        for (char key : std::string_view("Walk"))
            OA_CHECK(dialog.key(key) == DialogAction::changed);
        OA_CHECK(dialog.key(13) == DialogAction::accept);
        OA_CHECK(reopened.current == "Walk");
        OA_CHECK(reopened.names == std::vector<std::string>{"walk"});
        OA_CHECK(dialog.open_players(root, {}));
        OA_CHECK(reopened.names == std::vector<std::string>{"walk"});
        OA_CHECK(dialog.click(*named(root, "Delete")) == DialogAction::changed);
        OA_CHECK(dialog.key(13) == DialogAction::changed);
        OA_CHECK(reopened.current.empty() && reopened.names.empty());
    }
    fs::remove_all(scratch);
}

void controls(const Widget& root, std::vector<std::string_view>& result) {
    for (const auto& child : root.children) {
        result.emplace_back(child.name.text);
        controls(child, result);
    }
}

const Widget& shown(const Setup& setup, std::string_view name) {
    for (const auto& item : setup.panel().children)
        if (item.name.text == name)
            return item;
    OA_CHECK(false);
    return setup.panel();
}

std::string_view shown_text(const Setup& setup, std::string_view name) {
    const auto& item = shown(setup, name);
    const auto state = static_cast<size_t>(item.state);
    OA_CHECK(state < item.texts.size());
    return state < item.texts.size() ? item.texts[state].text.text : std::string_view{};
}

/// Press the list, the exposed margin of its row template and its text,
/// then each slider child. Neither description list selects a row.
void description(Setup& setup) {
    OA_CHECK(shown(setup, "MapInfo").item_count == 10);
    OA_CHECK(shown_text(setup, "TextLine") == "Alpha");
    OA_CHECK(press_at(setup, "MapInfo", 350, 362) == Outcome::stay);
    OA_CHECK(press_at(setup, "MapInfo", 131, 273) == Outcome::stay);
    OA_CHECK(press_at(setup, "MapInfo", 151, 273) == Outcome::stay);
    OA_CHECK(shown(setup, "MapInfo").selection == -1);
    OA_CHECK(press_at(setup, "decbutton", 503, 352) == Outcome::stay);
    OA_CHECK(shown_text(setup, "TextLine") == "Bravo");
    OA_CHECK(press_at(setup, "incbutton", 503, 277) == Outcome::stay);
    OA_CHECK(shown_text(setup, "TextLine") == "Alpha");
    OA_CHECK(press_at(setup, "sbutton", 503, 294) == Outcome::stay);
    OA_CHECK(shown_text(setup, "TextLine") == "Alpha");
    OA_CHECK(press_at(setup, "slider", 503, 334) == Outcome::stay);
    OA_CHECK(shown_text(setup, "TextLine") == "Bravo");
    OA_CHECK(press_at(setup, "sbutton", 503, 300, 344) == Outcome::stay);
    OA_CHECK(shown_text(setup, "TextLine") == "Foxtrot");
    OA_CHECK(press_at(setup, "decbutton", 503, 352) == Outcome::stay);
    OA_CHECK(shown_text(setup, "TextLine") == "Foxtrot");
    OA_CHECK(setup.selection() == "Zzz Test");
}

void live_maps(
    const oa::AssetStore& store, Battle& battle, const Widget& chooser, const Widget& viewer
) {
    std::vector<std::string_view> names;
    controls(chooser, names);
    OA_CHECK(
        names == std::vector<std::string_view>(
                     {"OK",
                      "Cancel",
                      "MapView",
                      "Static0",
                      "HelpText",
                      "MapList",
                      "slider",
                      "incbutton",
                      "sbutton",
                      "decbutton",
                      "MapNameEntryTemplate",
                      "MapName",
                      "Static0",
                      "MapInfo",
                      "slider",
                      "incbutton",
                      "sbutton",
                      "decbutton",
                      "LineTemplate",
                      "TextLine"}
                 )
    );
    names.clear();
    controls(viewer, names);
    OA_CHECK(
        names == std::vector<std::string_view>(
                     {"OK",
                      "MapView",
                      "HelpText",
                      "MapName",
                      "MapInfo",
                      "slider",
                      "incbutton",
                      "sbutton",
                      "decbutton",
                      "LineTemplate",
                      "TextLine"}
                 )
    );
    PlayerProfiles account{};
    oa::kingdoms::platform::Options options{};
    Setup setup(store, battle, account, options);
    OA_CHECK(setup.open(Page::choose_map, "Abnar's Terrace"));
    const auto end = setup.panel().children.size();
    OA_CHECK(setup.list_row(end, 0, 0) == -1);
    OA_CHECK(!setup.press(end, 0, 0));
    OA_CHECK(setup.click(end, 0, 0) == Outcome::stay);
    OA_CHECK(setup.panel().x == 77 && setup.panel().y == 32);
    OA_CHECK(shown(setup, "MapList").y == 93);
    OA_CHECK(shown(setup, "TextLine").x == 139);
    oa::kingdoms::present::surface::Frame canvas(640, 480);
    setup.draw(canvas);
    const auto pixel = [&](int x, int y) { return canvas.pixels()[y * canvas.stride() + x]; };
    // Abnar's Terrace fills a centred strip. The radar's border remains black.
    OA_CHECK(pixel(378, 111) == 0x8000);
    OA_CHECK(pixel(378, 112) == 0xa98a);
    OA_CHECK(pixel(411, 165) == 0xa508);
    OA_CHECK(pixel(442, 161) == 0x9d05);
    OA_CHECK(pixel(505, 148) == 0x8000);
    OA_CHECK(pixel(502, 207) == 0xa907);
    OA_CHECK(pixel(384, 208) == 0x8000);
    OA_CHECK(press_at(setup, "", 150, 70) == Outcome::stay);
    OA_CHECK(press_at(setup, "", 390, 70) == Outcome::stay);
    OA_CHECK(press_at(setup, "", 440, 152) == Outcome::stay);
    OA_CHECK(press_at(setup, "", 248, 425) == Outcome::stay);
    OA_CHECK(setup.selection() == "Abnar's Terrace");
    // Seven 19-pixel rows leave the last pixel of this 134-pixel list empty.
    OA_CHECK(press_at(setup, "MapList", 151, 226) == Outcome::stay);
    OA_CHECK(setup.selection() == "Abnar's Terrace");
    OA_CHECK(press_at(setup, "MapList", 180, 118) == Outcome::stay);
    OA_CHECK(setup.selection() == "Alkhest Quadrille");
    // Row templates close when the list opens. Both the left margin and
    // the caption belong to the list and follow its scroll position.
    OA_CHECK(press_at(setup, "MapList", 134, 101) == Outcome::stay);
    OA_CHECK(setup.selection() == "Abnar's Terrace");
    OA_CHECK(press_at(setup, "decbutton", 320, 215) == Outcome::stay);
    OA_CHECK(shown_text(setup, "MapName") == "Alkhest Quadrille");
    oa::kingdoms::present::surface::Frame scrolled(640, 480);
    const auto at = 93 * scrolled.stride() + 151;
    const auto blank = scrolled.pixels()[at];
    setup.draw(scrolled);
    OA_CHECK(scrolled.pixels()[at] == blank);
    OA_CHECK(pixel(151, 93) != blank);
    OA_CHECK(press_at(setup, "MapList", 151, 101) == Outcome::stay);
    OA_CHECK(setup.selection() == "Alkhest Quadrille");
    OA_CHECK(press_at(setup, "incbutton", 320, 105) == Outcome::stay);
    OA_CHECK(shown_text(setup, "MapName") == "Abnar's Terrace");
    OA_CHECK(press_at(setup, "sbutton", 320, 124) == Outcome::stay);
    OA_CHECK(shown(setup, "MapList").first_row == 0);
    OA_CHECK(press_at(setup, "slider", 320, 187) == Outcome::stay);
    OA_CHECK(shown(setup, "MapList").first_row == 1);
    OA_CHECK(shown_text(setup, "MapName") == "Alkhest Quadrille");
    OA_CHECK(setup.selection() == "Alkhest Quadrille");
    OA_CHECK(press_at(setup, "Cancel", 139, 412) == Outcome::cancelled);
    OA_CHECK(setup.selection() == "Abnar's Terrace");
    OA_CHECK(setup.open(Page::choose_map, "Zzz Test"));
    description(setup);
    OA_CHECK(press_at(setup, "OK", 497, 412) == Outcome::accepted);
    OA_CHECK(setup.selection() == "Zzz Test");
    OA_CHECK(setup.open(Page::view_map, "Zzz Test"));
    OA_CHECK(press_at(setup, "", 420, 152) == Outcome::stay);
    OA_CHECK(press_at(setup, "", 248, 425) == Outcome::stay);
    OA_CHECK(press_at(setup, "", 152, 235) == Outcome::stay);
    OA_CHECK(shown_text(setup, "MapName") == "Zzz Test");
    description(setup);
    OA_CHECK(press_at(setup, "OK", 497, 412) == Outcome::accepted);
    OA_CHECK(setup.selection() == "Zzz Test");
    OA_CHECK(setup.open(Page::choose_map, "Athri Cay"));
    OA_CHECK(setup.list_row(setup.panel().children.size(), 151, 118) == -1);
    OA_CHECK(press_at(setup, "MapList", 151, 118) == Outcome::stay);
    OA_CHECK(setup.selection() != "Athri Cay");
    OA_CHECK(setup.key(27) == Outcome::cancelled);
    OA_CHECK(setup.selection() == "Athri Cay");
    OA_CHECK(setup.open(Page::choose_map, "Abnar's Terrace"));
    OA_CHECK(press_at(setup, "MapList", 151, 118) == Outcome::stay);
    OA_CHECK(setup.key(13) == Outcome::accepted);
    OA_CHECK(setup.selection() == "Alkhest Quadrille");
    OA_CHECK(setup.open(Page::view_map, "Abnar's Terrace"));
    OA_CHECK(setup.key(13) == Outcome::accepted);
    OA_CHECK(setup.open(Page::view_map, "Athri Cay"));
    OA_CHECK(setup.panel().escape_key == "OK");
    OA_CHECK(setup.key(27) == Outcome::accepted);
    OA_CHECK(setup.selection() == "Athri Cay");

    OA_CHECK(!setup.open(Page::view_map, "Not Installed"));
    for (const auto page : {Page::choose_map, Page::view_map}) {
        OA_CHECK(setup.open(page, " Waterworks"));
        OA_CHECK(shown_text(setup, "TextLine").starts_with("18 x 4, 2 players, 32MB, Darien"));
        OA_CHECK(setup.open(page, "Cairbray Coast Landing"));
        OA_CHECK(shown_text(setup, "TextLine").starts_with("Player 1 (Host) must storm"));
        OA_CHECK(setup.open(page, "Zzz Unbriefed"));
        OA_CHECK(shown(setup, "MapInfo").item_count == 0);
        for (const auto& row : setup.panel().children)
            OA_CHECK(row.name.text != "TextLine");
    }
}

void live_players(const oa::AssetStore& store, Battle& battle, const Widget& players) {
    std::vector<std::string_view> names;
    controls(players, names);
    OA_CHECK(
        names == std::vector<std::string_view>(
                     {"OK",
                      "Cancel",
                      "PlayerList",
                      "slider",
                      "incbutton",
                      "sbutton",
                      "decbutton",
                      "ListNameTemplate",
                      "PlayerName",
                      "Static0",
                      "Static0",
                      "HelpText",
                      "Delete",
                      "PlayerEditName"}
                 )
    );
    PlayerProfiles account{};
    account.names = {
        "Ada", "Birch", "Cora", "Darien", "Eve", "Fern", "Gale", "Henri", "Ivy", "Jon"
    };
    {
        oa::kingdoms::platform::Options options{};
        Setup setup(store, battle, account, options);
        OA_CHECK(setup.open(Page::players));
        OA_CHECK(press_at(setup, "Cancel", 140, 370) == Outcome::back);
        OA_CHECK(setup.open(Page::players, "Ada"));
        OA_CHECK(press_at(setup, "", 163, 116) == Outcome::stay);
        OA_CHECK(press_at(setup, "", 163, 185) == Outcome::stay);
        OA_CHECK(press_at(setup, "", 260, 390) == Outcome::stay);
        OA_CHECK(shown_text(setup, "PlayerEditName").empty());
        OA_CHECK(press_at(setup, "PlayerEditName", 151, 133) == Outcome::stay);
        OA_CHECK(setup.key('Q') == Outcome::stay);
        OA_CHECK(shown_text(setup, "PlayerEditName") == "Q");
        OA_CHECK(press_at(setup, "Cancel", 140, 370) == Outcome::cancelled);
        OA_CHECK(account.current == "Ada");
        OA_CHECK(setup.open(Page::players));
        OA_CHECK(shown_text(setup, "PlayerEditName").empty());
        OA_CHECK(press_at(setup, "PlayerList", 409, 235) == Outcome::stay);
        OA_CHECK(shown_text(setup, "PlayerEditName") == "Birch");
        OA_CHECK(press_at(setup, "PlayerList", 132, 212) == Outcome::stay);
        OA_CHECK(shown_text(setup, "PlayerEditName") == "Ada");
        OA_CHECK(press_at(setup, "decbutton", 503, 311) == Outcome::stay);
        OA_CHECK(shown_text(setup, "PlayerName") == "Birch");
        OA_CHECK(press_at(setup, "PlayerList", 154, 212) == Outcome::stay);
        OA_CHECK(shown_text(setup, "PlayerEditName") == "Birch");
        OA_CHECK(press_at(setup, "incbutton", 503, 214) == Outcome::stay);
        OA_CHECK(shown_text(setup, "PlayerName") == "Ada");
        OA_CHECK(press_at(setup, "sbutton", 503, 234) == Outcome::stay);
        OA_CHECK(shown(setup, "PlayerList").first_row == 0);
        OA_CHECK(press_at(setup, "slider", 503, 288) == Outcome::stay);
        OA_CHECK(shown_text(setup, "PlayerName") == "Birch");
        OA_CHECK(press_at(setup, "sbutton", 503, 244, 298) == Outcome::stay);
        OA_CHECK(shown_text(setup, "PlayerName") == "Fern");
        OA_CHECK(press_at(setup, "OK", 499, 370) == Outcome::accepted);
        OA_CHECK(account.current == "Birch");
    }
    oa::kingdoms::platform::Options options{};
    Setup reopened(store, battle, account, options);
    OA_CHECK(reopened.open(Page::players));
    OA_CHECK(reopened.selection() == "Birch");
    OA_CHECK(press_at(reopened, "PlayerList", 154, 212) == Outcome::stay);
    OA_CHECK(press_at(reopened, "Delete", 318, 336) == Outcome::stay);
    OA_CHECK(shown_text(reopened, "HelpText").find("Ada") != std::string_view::npos);
    // The confirmation owns the pointer, even over the previous list's bar.
    const auto& controls = reopened.panel().children;
    const auto arrow = std::find_if(controls.begin(), controls.end(), [](const Widget& w) {
        return w.name.text == "decbutton";
    });
    OA_CHECK(arrow != controls.end());
    if (arrow != controls.end())
        OA_CHECK(
            !reopened.press(static_cast<size_t>(arrow - controls.begin()), arrow->x, arrow->y)
        );
    OA_CHECK(press_at(reopened, "Cancel", 140, 370) == Outcome::stay);
    OA_CHECK(shown_text(reopened, "HelpText").empty());
    OA_CHECK(shown_text(reopened, "PlayerName") == "Ada");
    OA_CHECK(press_at(reopened, "Delete", 318, 336) == Outcome::stay);
    OA_CHECK(press_at(reopened, "OK", 499, 370) == Outcome::stay);
    OA_CHECK(shown_text(reopened, "PlayerEditName").empty());
    OA_CHECK(shown_text(reopened, "PlayerName") == "Birch");
    OA_CHECK(press_at(reopened, "Cancel", 140, 370) == Outcome::cancelled);
    OA_CHECK(reopened.open(Page::players));
    OA_CHECK(reopened.selection() == "Birch");
    OA_CHECK(shown(reopened, "PlayerList").item_count == 9);
}

// A press on a rule's slider keeps the keys on it after the mouse is released. The next
// press in another list transfers them, and the map list gives its bar none.
void keyboard(Setup& setup, Battle& battle) {
    namespace app = oa::kingdoms::app;
    const auto key = [&](uint32_t device) {
        OA_CHECK(setup.key(app::setup_key(app::menu_key(device))) == Outcome::stay);
    };
    OA_CHECK(setup.open(Page::room));
    OA_CHECK(press_at(setup, "incbutton", 565, 221) == Outcome::stay);
    OA_CHECK(shown_text(setup, "NumberOfUnits") == "151");
    OA_CHECK(shown(setup, "MaxUnits").step == 1);
    key(0x4000004e);
    OA_CHECK(shown_text(setup, "NumberOfUnits") == "150");
    OA_CHECK(shown(setup, "MaxUnits").value == 130);
    OA_CHECK(battle.rules.unit_modulus == 150);
    key(0x4000004b);
    OA_CHECK(shown_text(setup, "NumberOfUnits") == "151");
    key(0x4000004b);
    OA_CHECK(shown_text(setup, "NumberOfUnits") == "152");
    OA_CHECK(shown(setup, "MaxUnits").value == 132);
    OA_CHECK(battle.rules.unit_modulus == 152);
    // Tab leaves the slider. Page Up must no longer raise the limit.
    OA_CHECK(setup.key(9) == Outcome::stay);
    key(0x4000004b);
    OA_CHECK(battle.rules.unit_modulus == 152);
    OA_CHECK(press_at(setup, "Play", 560, 424) == Outcome::play);
    OA_CHECK(battle.rules.favorite_units == 152);
    OA_CHECK(setup.open(Page::choose_map, "Zzz Test"));
    OA_CHECK(press_at(setup, "decbutton", 503, 352) == Outcome::stay);
    OA_CHECK(shown_text(setup, "TextLine") == "Bravo");
    const auto first = shown(setup, "MapList").first_row;
    key(0x4000004e);
    OA_CHECK(shown_text(setup, "TextLine") == "Charlie");
    OA_CHECK(shown(setup, "MapList").first_row == first);
    OA_CHECK(press_at(setup, "incbutton", 320, 105) == Outcome::stay);
    OA_CHECK(shown(setup, "MapList").first_row == first - 1);
    // The keys choose maps (Setup::navigate_maps) and never move this bar, pressed or not.
    key(0x4000004b);
    OA_CHECK(shown(setup, "MapList").first_row == first - 1);
    OA_CHECK(shown_text(setup, "TextLine") == "Charlie");
    OA_CHECK(battle.rules.unit_modulus == 152);
    OA_CHECK(press_at(setup, "MapInfo", 151, 273) == Outcome::stay);
    key(0x40000052);
    OA_CHECK(shown_text(setup, "TextLine") == "Bravo");
    OA_CHECK(shown(setup, "MapList").first_row == first - 1);
    OA_CHECK(setup.selection() == "Zzz Test");
    key(app::menu_keys::tab);
    key(app::menu_keys::page_up);
    OA_CHECK(shown_text(setup, "TextLine") == "Bravo");
    OA_CHECK(shown(setup, "MapList").first_row == first - 1);
}

void owner_references() {
    oa::kingdoms::KingdomsWindow window{};
    auto store = window_store(window);
    auto* bytes = reinterpret_cast<uint8_t*>(&window);
    const auto end = sizeof(window);
    OA_CHECK(!store.bytes(store.context, 0));
    OA_CHECK(store.bytes(store.context, 1) == bytes);
    OA_CHECK(store.bytes(store.context, end) == bytes + end - 1);
    OA_CHECK(!store.bytes(store.context, end + 1));
    OA_CHECK(store.reference_of(store.context, bytes + end - 1) == end);
    OA_CHECK(!store.reference_of(store.context, bytes + end));
    OA_CHECK(!store.reference_of(store.context, nullptr));
    OA_CHECK(!store.reference_of(store.context, &store));
}

// Use a copy of the shipped chooser so all records except the malformed
// list remain the same. The desktop must reject it before handling input.
void check_chooser_files(Widget chooser, const fs::path& folder) {
    const auto scratch = oa::test::make_scratch_directory("incomplete-chooser");
    fs::create_directory(scratch / "guis");
    const auto write = [&](const Widget& panel) {
        std::ofstream one(scratch / "guis" / "choosemap.gui", std::ios::binary);
        const oa::formats::gui::Document doc{{panel}};
        for (const auto& token : oa::formats::gui::tokens(doc))
            one << token << ' ';
    };
    // The dialog supplies default OK and Cancel actions even when the panel
    // provides no help key bindings. List names keep their specified alignment.
    chooser.help.text = {};
    for (auto& face : named(chooser, "MapName")->texts)
        face.alignment = 2;
    write(chooser);
    auto plan = oa::kingdoms_discovery_plan();
    plan.signature_key.clear();
    auto battle = std::make_unique<Battle>();
    PlayerProfiles profiles{};
    {
        oa::AssetStore installed(std::vector<fs::path>{scratch, folder});
        installed.discover(plan);
        oa::kingdoms::platform::Options options{};
        Setup setup(installed, *battle, profiles, options);
        OA_CHECK(setup.open(Page::choose_map));
        OA_CHECK(setup.panel().enter_key.empty() && setup.panel().escape_key.empty());
        const auto& name = shown(setup, "MapName");
        OA_CHECK(name.texts.at(static_cast<size_t>(name.state)).alignment == 2);
        OA_CHECK(setup.key(13) == Outcome::accepted);
        OA_CHECK(setup.open(Page::choose_map));
        OA_CHECK(setup.key(27) == Outcome::cancelled);
    }
    // A damaged palette leaves the overview untouched. The dialog still reads
    // the installed briefing, while the room shows the changed header.
    fs::create_directory(scratch / "maps");
    fs::create_directory(scratch / "palettes");
    std::ofstream(scratch / "maps" / "abnar's terrace.ota")
        << "[GlobalHeader]{MissionName=Abnar's Terrace;MissionDescription=Test;kingdom=broken;"
           "[Map Data]{[specials]{[special0]{specialwhat=StartPos1;}"
           "[special1]{specialwhat=SouthBridge;}"
           "[special2]{specialwhat=sTaRtPoS2;}}}}";
    std::ofstream(scratch / "palettes" / "broken.pcx") << "truncated";
    {
        oa::AssetStore damaged(std::vector<fs::path>{scratch, folder});
        damaged.discover(plan);
        oa::kingdoms::platform::Options options{};
        Setup setup(damaged, *battle, profiles, options);
        OA_CHECK(setup.open(Page::choose_map, "Abnar's Terrace"));
        OA_CHECK(shown_text(setup, "TextLine") == "9 x 7  4 Player  32MB");
        oa::kingdoms::present::surface::Frame canvas(640, 480);
        const auto centre = 165 * canvas.stride() + 411;
        const auto before = canvas.pixels()[centre];
        setup.draw(canvas);
        OA_CHECK(canvas.pixels()[centre] == before);
        OA_CHECK(setup.open(Page::room, "Abnar's Terrace"));
        OA_CHECK(shown_text(setup, "MapDescription") == "Test");
        OA_CHECK(battle->capacity == 2);
    }
    auto* bar = named(*named(chooser, "MapList"), "slider");
    bar->name.text = "absent";
    bar->name.length = 6;
    write(chooser);
    oa::AssetStore files(scratch);
    files.discover(plan);
    Widget root;
    OA_CHECK(load_screen(files, "choosemap", root));
    OA_CHECK(find_deep(root, "absent"));
    OA_CHECK(!find_deep(*named(root, "MapList"), "slider"));
    oa::kingdoms::platform::Options options{};
    Setup setup(files, *battle, profiles, options);
    OA_CHECK(!setup.open(Page::choose_map));
    Room room;
    OA_CHECK(!room.open(files, root, *battle));
    OA_CHECK(!Room::paint_map_caller(files, root, "", false));
    oa::AssetStore installed(folder);
    installed.discover(oa::kingdoms_discovery_plan());
    Widget host;
    OA_CHECK(load_screen(installed, "battlemenumulti", host));
    named(*named(host, "UserChat"), "slider")->maximum = 0;
    OA_CHECK(!Room::paint_map_caller(installed, host, "", false));
    // A room file must be a single complete panel. Rejection must precede
    // any attempt to bind a child or take the first root.
    Widget single;
    OA_CHECK(load_screen(installed, "battlemenusingle", single));
    const auto path = scratch / "guis" / "battlemenusingle.gui";
    // Both initial seats need a row, even if every other seat is present.
    for (const auto* missing : {"0", "1"}) {
        auto incomplete = single;
        named(incomplete, missing)->name.text = "X";
        std::ofstream out(path, std::ios::binary);
        for (const auto& token : oa::formats::gui::tokens({{incomplete}}))
            out << token << ' ';
        out.close();
        oa::AssetStore changed(std::vector<fs::path>{scratch, folder});
        changed.discover(plan);
        auto fresh = std::make_unique<Battle>();
        OA_CHECK(!room.open(changed, root, *fresh));
        OA_CHECK(named(root, "X"));
    }
    // With sides but no name list, opening the room uses the fallback
    // opponent name and consumes no shuffle draws.
    fs::create_directories(scratch / "gamedata");
    for (const auto* file : {"guis/battlemenusingle.gui", "gamedata/sidedata.tdf"}) {
        const auto data = installed.read_if_present(file);
        OA_CHECK(data.has_value());
        if (!data)
            continue;
        std::ofstream out(scratch / file, std::ios::binary);
        out.write(
            reinterpret_cast<const char*>(data->bytes.data()),
            static_cast<std::streamsize>(data->bytes.size())
        );
    }
    {
        oa::AssetStore minimal(scratch);
        minimal.discover(plan);
        auto fresh = std::make_unique<Battle>();
        const auto seed = fresh->seed;
        OA_CHECK(room.open(minimal, root, *fresh));
        OA_CHECK(fresh->seed == seed);
        OA_CHECK(fresh->game.players[1].occupied);
        OA_CHECK(fresh->game.players[1].name[0] != 0);
    }
    for (bool short_file : {true, false}) {
        std::ofstream out(path, std::ios::binary);
        if (short_file) {
            out << "    ";
        } else {
            const oa::formats::gui::Document pair{{single, single}};
            for (const auto& token : oa::formats::gui::tokens(pair))
                out << token << ' ';
        }
        out.close();
        oa::AssetStore changed(std::vector<fs::path>{scratch, folder});
        changed.discover(plan);
        auto fresh = std::make_unique<Battle>();
        const auto initial_seed = fresh->seed;
        const auto initial_limit = fresh->rules.favorite_units;
        OA_CHECK(!room.open(changed, root, *fresh));
        if (short_file) {
            OA_CHECK(fresh->seed == initial_seed);
            OA_CHECK(fresh->rules.favorite_units == initial_limit);
            OA_CHECK(fresh->game.side_count == 0);
        }
    }
    fs::remove_all(scratch);
}

void installed_dialogs() {
    const auto folder = oa::test::require_kingdoms_game_directory("the map and player dialogs");
    const auto scratch = oa::test::make_scratch_directory("map-info");
    fs::create_directory(scratch / "guis");
    std::ofstream(scratch / "guis" / "empty.gui") << " ";
    std::ofstream(scratch / "guis" / "broken.gui") << "[Panel]{";
    fs::create_directory(scratch / "maps");
    std::ofstream(scratch / "maps" / "zzz test.ota", std::ios::binary)
        << "[GlobalHeader]{MissionName=Zzz Test;MissionDescription=Short;}";
    std::ofstream(scratch / "maps" / "zzz test.txt", std::ios::binary)
        << "Alpha\r\nBravo\nCharlie\nDelta\nEcho\nFoxtrot\nGolf\nHotel\nIndia\nJuliet  \r\n";
    std::ofstream(scratch / "maps" / "zzz unbriefed.ota")
        << "[GlobalHeader]{MissionName=Zzz Unbriefed;MissionDescription=Short;}";
    oa::AssetStore store(std::vector<fs::path>{scratch, folder});
    auto plan = oa::kingdoms_discovery_plan();
    // The extra description is a loose file in the test's scratch directory.
    plan.signature_key.clear();
    store.discover(plan);
    Widget chooser, viewer, players;
    OA_CHECK(store.read_if_present("guis/broken.gui"));
    OA_CHECK(!load_screen(store, "broken", chooser));
    OA_CHECK(store.read_if_present("guis/empty.gui"));
    OA_CHECK(!load_screen(store, "empty", chooser));
    const bool loaded = load_screen(store, "choosemap", chooser) &&
                        load_screen(store, "viewmap", viewer) &&
                        load_screen(store, "playerdialogue", players);
    OA_CHECK(loaded);
    if (!loaded)
        return;
    auto battle = std::make_unique<Battle>();
    check_chooser_files(chooser, folder);
    live_maps(store, *battle, chooser, viewer);
    live_players(store, *battle, players);
    PlayerProfiles account{};
    oa::kingdoms::platform::Options options{};
    Setup setup(store, *battle, account, options);
    keyboard(setup, *battle);
    fs::remove_all(scratch);
    map_notifications(chooser, viewer);
    player_notifications(players);
    profile_list(players);
}
} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        installed_dialogs();
    } else {
        owner_references();
        auto chooser = fixture("choosemap");
        auto viewer = fixture("viewmap");
        auto players = fixture("playerdialogue");
        map_notifications(chooser, viewer);
        player_notifications(players);
        profile_list(players);
        profile_answers();
        profile_storage();
        invalid_controls();
    }
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Pausing for a mission, numbered labels and the briefing list in game information.
#include "oa/kingdoms/ui/screens_campaign/briefing.hpp"

#include "briefing_rows.hpp"
#include "oa/test/check.hpp"

#include <cstring>
#include <memory>
#include <string>

namespace {

using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsListBox;
using namespace oa::kingdoms::ui::screens_campaign;

// Reference cases, generated: set pmvstjszqz, 3 cases. Do not edit by hand.
enum PauseBriefingBuffer : int8_t { pause_briefing_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PauseBriefingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PauseBriefingCase {
    const char* name{};
    uint16_t game_pause{};
    PauseBriefingRef current{};
    uint8_t held{};
    bool held_written{};
    uint8_t held_after{};
    /// Index into pause_briefing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PauseBriefingCase pause_briefing_cases[] = {
    {"0", 0u, {pause_briefing_game, 0}, 0u, true, 1u, 0, 1},
    {"1", 1u, {pause_briefing_game, 0}, 1u, false, 0, 1, 0},
    {"65534", 65534u, {pause_briefing_game, 0}, 7u, true, 1u, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PauseBriefingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PauseBriefingChange pause_briefing_changes[] = {
    {pause_briefing_game, 106314, 0x01},
    {pause_briefing_game, 106314, 0xff},
};

// End of reference cases pmvstjszqz.
// Reference cases, generated: set kswzzvhsvy, 6 cases. Do not edit by hand.
enum BriefingLineBuffer : int8_t { briefing_line_panel, briefing_line_text, briefing_line_line };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BriefingLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BriefingLineCase {
    const char* name{};
    BriefingLineRef self{};
    BriefingLineRef message{};
    uint8_t heading{};
    uint32_t panel_line{};
    /// Index into briefing_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into briefing_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BriefingLineCase briefing_line_cases[] = {
    {"0", {briefing_line_panel, 0}, {briefing_line_text, 0}, 1u, 0u, 0, 1, 0, 3},
    {"2", {briefing_line_panel, 0}, {briefing_line_text, 0}, 0u, 2u, 1, 1, 3, 3},
    {"10", {briefing_line_panel, 0}, {briefing_line_text, 0}, 0u, 10u, 2, 1, 6, 3},
    {"11", {briefing_line_panel, 0}, {briefing_line_text, 0}, 0u, 11u, 3, 0, 9, 2},
    {"-1", {briefing_line_panel, 0}, {briefing_line_text, 0}, 1u, 4294967295u, 3, 4, 11, 3},
    {"-2147483648",
     {briefing_line_panel, 0},
     {briefing_line_text, 0},
     0u,
     2147483648u,
     7,
     1,
     14,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BriefingLineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BriefingLineChange briefing_line_changes[] = {
    {briefing_line_panel, 161, 0x01},
    {briefing_line_panel, 161, 0x03},
    {briefing_line_panel, 161, 0x0b},
    {briefing_line_panel, 161, 0x00},
    {briefing_line_panel, 162, 0x00},
    {briefing_line_panel, 163, 0x00},
    {briefing_line_panel, 164, 0x00},
    {briefing_line_panel, 161, 0x01},
};

enum BriefingLineCalled : uint8_t {
    briefing_line_calls_format,
    briefing_line_calls_find,
    briefing_line_calls_caption
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BriefingLineCall {
    BriefingLineCalled called{};
    uint8_t argument_count{};
    BriefingLineRef arguments[4]{};
    BriefingLineRef result{};
};

inline constexpr BriefingLineCall briefing_line_calls[] = {
    {briefing_line_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {briefing_line_calls_find,
     3,
     {{briefing_line_panel, 0}, {-2, 0}, {-3, 0}},
     {briefing_line_line, 0}},
    {briefing_line_calls_caption,
     4,
     {{briefing_line_line, 0}, {-1, 1}, {briefing_line_text, 0}, {-1, 0}},
     {-1, 0}},
    {briefing_line_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {briefing_line_calls_find,
     3,
     {{briefing_line_panel, 0}, {-2, 0}, {-3, 0}},
     {briefing_line_line, 0}},
    {briefing_line_calls_caption,
     4,
     {{briefing_line_line, 0}, {-1, 1}, {briefing_line_text, 0}, {-1, 1}},
     {-1, 0}},
    {briefing_line_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 10}}, {-1, 0}},
    {briefing_line_calls_find,
     3,
     {{briefing_line_panel, 0}, {-2, 0}, {-3, 0}},
     {briefing_line_line, 0}},
    {briefing_line_calls_caption,
     4,
     {{briefing_line_line, 0}, {-1, 1}, {briefing_line_text, 0}, {-1, 1}},
     {-1, 0}},
    {briefing_line_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 11}}, {-1, 0}},
    {briefing_line_calls_find, 3, {{briefing_line_panel, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {briefing_line_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {briefing_line_calls_find,
     3,
     {{briefing_line_panel, 0}, {-2, 0}, {-3, 0}},
     {briefing_line_line, 0}},
    {briefing_line_calls_caption,
     4,
     {{briefing_line_line, 0}, {-1, 1}, {briefing_line_text, 0}, {-1, 0}},
     {-1, 0}},
    {briefing_line_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 2147483648}}, {-1, 0}},
    {briefing_line_calls_find,
     3,
     {{briefing_line_panel, 0}, {-2, 0}, {-3, 0}},
     {briefing_line_line, 0}},
    {briefing_line_calls_caption,
     4,
     {{briefing_line_line, 0}, {-1, 1}, {briefing_line_text, 0}, {-1, 1}},
     {-1, 0}},
};

// End of reference cases kswzzvhsvy.
// Reference cases, generated: set qnsjhxsghy, 2 cases. Do not edit by hand.
enum ShowBriefingBuffer : int8_t {
    show_briefing_panel,
    show_briefing_game,
    show_briefing_scenario,
    show_briefing_interface,
    show_briefing_lock,
    show_briefing_store,
    show_briefing_label,
    show_briefing_text,
    show_briefing_title,
    show_briefing_copy,
    show_briefing_settings,
    show_briefing_display
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShowBriefingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShowBriefingCase {
    const char* name{};
    ShowBriefingRef self{};
    uint32_t panel_line{};
    int32_t panel_width{};
    int32_t panel_height{};
    ShowBriefingRef game_mission{};
    int32_t label_width{};
    int32_t label_font{};
    ShowBriefingRef settings_display{};
    int32_t display_width{};
    int32_t display_height{};
    ShowBriefingRef active{};
    ShowBriefingRef options{};
    /// Index into show_briefing_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShowBriefingCase show_briefing_cases[] = {
    {"campaign",
     {show_briefing_panel, 0},
     9u,
     510,
     339,
     {show_briefing_scenario, 0},
     400,
     3,
     {show_briefing_display, 0},
     640,
     480,
     {show_briefing_game, 0},
     {show_briefing_settings, 0},
     0,
     26},
    {"map",
     {show_briefing_panel, 0},
     9u,
     510,
     339,
     {show_briefing_scenario, 0},
     400,
     3,
     {show_briefing_display, 0},
     800,
     600,
     {show_briefing_game, 0},
     {show_briefing_settings, 0},
     26,
     22},
};

enum ShowBriefingCalled : uint8_t {
    show_briefing_calls_open,
    show_briefing_calls_pause,
    show_briefing_calls_kind,
    show_briefing_calls_chapter,
    show_briefing_calls_name,
    show_briefing_calls_lookup,
    show_briefing_calls_format,
    show_briefing_calls_put,
    show_briefing_calls_body,
    show_briefing_calls_allocate,
    show_briefing_calls_acquire,
    show_briefing_calls_bind,
    show_briefing_calls_find,
    show_briefing_calls_wrap,
    show_briefing_calls_local_storage,
    show_briefing_calls_free,
    show_briefing_calls_centre,
    show_briefing_calls_clear,
    show_briefing_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShowBriefingCall {
    ShowBriefingCalled called{};
    uint8_t argument_count{};
    ShowBriefingRef arguments[5]{};
    ShowBriefingRef result{};
};

inline constexpr ShowBriefingCall show_briefing_calls[] = {
    {show_briefing_calls_open,
     5,
     {{show_briefing_panel, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {show_briefing_panel, 0}},
    {show_briefing_calls_pause, 0, {}, {-1, 0}},
    {show_briefing_calls_kind, 1, {{show_briefing_scenario, 0}}, {-1, 1}},
    {show_briefing_calls_chapter, 1, {{show_briefing_scenario, 0}}, {-1, 7}},
    {show_briefing_calls_lookup, 1, {{-3, 0}}, {show_briefing_title, 0}},
    {show_briefing_calls_format, 4, {{-2, 0}, {-3, 0}, {show_briefing_title, 0}, {-1, 8}}, {-1, 0}},
    {show_briefing_calls_put, 3, {{show_briefing_panel, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {show_briefing_calls_name, 1, {{show_briefing_scenario, 0}}, {show_briefing_title, 0}},
    {show_briefing_calls_lookup, 1, {{show_briefing_title, 0}}, {show_briefing_title, 0}},
    {show_briefing_calls_put,
     3,
     {{show_briefing_panel, 0}, {show_briefing_title, 0}, {-1, 1}},
     {-1, 0}},
    {show_briefing_calls_body, 1, {{show_briefing_scenario, 0}}, {show_briefing_text, 0}},
    {show_briefing_calls_allocate, 2, {{-3, 0}, {-1, 16}}, {show_briefing_copy, 0}},
    {show_briefing_calls_acquire, 0, {}, {show_briefing_lock, 0}},
    {show_briefing_calls_bind, 1, {{show_briefing_lock, 0}}, {show_briefing_interface, 0}},
    {show_briefing_calls_find,
     3,
     {{show_briefing_panel, 0}, {-3, 0}, {-3, 0}},
     {show_briefing_label, 0}},
    {show_briefing_calls_wrap,
     4,
     {{show_briefing_interface, 0}, {-1, 400}, {show_briefing_copy, 0}, {-1, 3}},
     {-1, 0}},
    {show_briefing_calls_local_storage, 0, {}, {show_briefing_store, 0}},
    {show_briefing_calls_put,
     3,
     {{show_briefing_panel, 0}, {show_briefing_copy, 1}, {-1, 0}},
     {-1, 0}},
    {show_briefing_calls_local_storage, 0, {}, {show_briefing_store, 0}},
    {show_briefing_calls_put,
     3,
     {{show_briefing_panel, 0}, {show_briefing_copy, 8}, {-1, 0}},
     {-1, 0}},
    {show_briefing_calls_local_storage, 0, {}, {show_briefing_store, 0}},
    {show_briefing_calls_free, 1, {{show_briefing_copy, 0}}, {-1, 0}},
    {show_briefing_calls_centre, 3, {{show_briefing_panel, 0}, {-1, 1}, {-1, 46}}, {-1, 0}},
    {show_briefing_calls_clear, 0, {}, {-1, 0}},
    {show_briefing_calls_acquire, 0, {}, {show_briefing_lock, 0}},
    {show_briefing_calls_release, 1, {{show_briefing_lock, 0}}, {-1, 0}},
    {show_briefing_calls_open,
     5,
     {{show_briefing_panel, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {show_briefing_panel, 0}},
    {show_briefing_calls_pause, 0, {}, {-1, 0}},
    {show_briefing_calls_kind, 1, {{show_briefing_scenario, 0}}, {-1, 2}},
    {show_briefing_calls_name, 1, {{show_briefing_scenario, 0}}, {show_briefing_title, 0}},
    {show_briefing_calls_lookup, 1, {{show_briefing_title, 0}}, {show_briefing_title, 0}},
    {show_briefing_calls_put,
     3,
     {{show_briefing_panel, 0}, {show_briefing_title, 0}, {-1, 1}},
     {-1, 0}},
    {show_briefing_calls_body, 1, {{show_briefing_scenario, 0}}, {show_briefing_text, 0}},
    {show_briefing_calls_allocate, 2, {{-3, 0}, {-1, 16}}, {show_briefing_copy, 0}},
    {show_briefing_calls_acquire, 0, {}, {show_briefing_lock, 0}},
    {show_briefing_calls_bind, 1, {{show_briefing_lock, 0}}, {show_briefing_interface, 0}},
    {show_briefing_calls_find,
     3,
     {{show_briefing_panel, 0}, {-3, 0}, {-3, 0}},
     {show_briefing_label, 0}},
    {show_briefing_calls_wrap,
     4,
     {{show_briefing_interface, 0}, {-1, 400}, {show_briefing_copy, 0}, {-1, 3}},
     {-1, 0}},
    {show_briefing_calls_local_storage, 0, {}, {show_briefing_store, 0}},
    {show_briefing_calls_put,
     3,
     {{show_briefing_panel, 0}, {show_briefing_copy, 1}, {-1, 0}},
     {-1, 0}},
    {show_briefing_calls_local_storage, 0, {}, {show_briefing_store, 0}},
    {show_briefing_calls_put,
     3,
     {{show_briefing_panel, 0}, {show_briefing_copy, 8}, {-1, 0}},
     {-1, 0}},
    {show_briefing_calls_local_storage, 0, {}, {show_briefing_store, 0}},
    {show_briefing_calls_free, 1, {{show_briefing_copy, 0}}, {-1, 0}},
    {show_briefing_calls_centre, 3, {{show_briefing_panel, 0}, {-1, 81}, {-1, 106}}, {-1, 0}},
    {show_briefing_calls_clear, 0, {}, {-1, 0}},
    {show_briefing_calls_acquire, 0, {}, {show_briefing_lock, 0}},
    {show_briefing_calls_release, 1, {{show_briefing_lock, 0}}, {-1, 0}},
};
// End of reference cases qnsjhxsghy.

// Reference cases, generated: set nrgghqnhmm, 2 cases. Do not edit by hand.
enum ShowInformationBuffer : int8_t {
    show_information_panel,
    show_information_game,
    show_information_scenario,
    show_information_interface,
    show_information_lock,
    show_information_store,
    show_information_label,
    show_information_text,
    show_information_title,
    show_information_copy,
    show_information_parent,
    show_information_guide,
    show_information_list,
    show_information_pattern,
    show_information_line_a,
    show_information_line_b,
    show_information_first,
    show_information_second
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShowInformationRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShowInformationCase {
    const char* name{};
    ShowInformationRef self{};
    ShowInformationRef owner{};
    uint32_t panel_line{};
    ShowInformationRef game_mission{};
    int32_t label_width{};
    int32_t label_font{};
    int32_t guide_x{};
    int32_t guide_y{};
    uint8_t list_hide{};
    uint8_t pattern_close{};
    ShowInformationRef active{};
    /// Index into show_information_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into show_information_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShowInformationCase show_information_cases[] = {
    {"campaign",
     {show_information_panel, 0},
     {show_information_parent, 0},
     9u,
     {show_information_scenario, 0},
     400,
     3,
     75,
     80,
     0u,
     0u,
     {show_information_game, 0},
     0,
     2,
     0,
     40},
    {"moved",
     {show_information_panel, 0},
     {show_information_parent, 0},
     9u,
     {show_information_scenario, 0},
     281,
     5,
     101,
     166,
     0u,
     0u,
     {show_information_game, 0},
     2,
     2,
     40,
     40},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShowInformationChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShowInformationChange show_information_changes[] = {
    {show_information_list, 150, 0x01},
    {show_information_pattern, 23, 0x01},
    {show_information_list, 150, 0x01},
    {show_information_pattern, 23, 0x01},
};

enum ShowInformationCalled : uint8_t {
    show_information_calls_body,
    show_information_calls_allocate,
    show_information_calls_acquire,
    show_information_calls_bind,
    show_information_calls_wrap,
    show_information_calls_local_storage,
    show_information_calls_free,
    show_information_calls_release,
    show_information_calls_open,
    show_information_calls_find,
    show_information_calls_attach,
    show_information_calls_place,
    show_information_calls_format,
    show_information_calls_stream,
    show_information_calls_buffer,
    show_information_calls_write,
    show_information_calls_clear,
    show_information_calls_make,
    show_information_calls_construct,
    show_information_calls_integer,
    show_information_calls_read,
    show_information_calls_set,
    show_information_calls_append,
    show_information_calls_select,
    show_information_calls_dispose,
    show_information_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShowInformationCall {
    ShowInformationCalled called{};
    uint8_t argument_count{};
    ShowInformationRef arguments[4]{};
    ShowInformationRef result{};
};

inline constexpr ShowInformationCall show_information_calls[] = {
    {show_information_calls_open,
     3,
     {{show_information_panel, 0}, {-3, 0}, {-1, 1}},
     {show_information_panel, 0}},
    {show_information_calls_find,
     3,
     {{show_information_parent, 0}, {-3, 0}, {-3, 0}},
     {show_information_guide, 0}},
    {show_information_calls_attach,
     2,
     {{show_information_panel, 0}, {show_information_guide, 0}},
     {-1, 0}},
    {show_information_calls_place, 3, {{show_information_panel, 0}, {-1, 75}, {-1, 80}}, {-1, 0}},
    {show_information_calls_find,
     3,
     {{show_information_panel, 0}, {-3, 0}, {-3, 0}},
     {show_information_list, 0}},
    {show_information_calls_find,
     3,
     {{show_information_panel, 0}, {-3, 0}, {-3, 0}},
     {show_information_pattern, 0}},
    {show_information_calls_format, 1, {{-2, 0}}, {-1, 0}},
    {show_information_calls_stream, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {show_information_calls_buffer, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {show_information_calls_write, 2, {{-2, 0}, {show_information_pattern, 0}}, {-1, 0}},
    {show_information_calls_body, 1, {{show_information_scenario, 0}}, {show_information_text, 0}},
    {show_information_calls_allocate, 2, {{-3, 0}, {-1, 16}}, {show_information_copy, 0}},
    {show_information_calls_find,
     3,
     {{show_information_pattern, 0}, {-3, 0}, {-3, 0}},
     {show_information_label, 0}},
    {show_information_calls_acquire, 0, {}, {show_information_lock, 0}},
    {show_information_calls_bind, 1, {{show_information_lock, 0}}, {show_information_interface, 0}},
    {show_information_calls_wrap,
     4,
     {{show_information_interface, 0}, {-1, 400}, {show_information_copy, 0}, {-1, 3}},
     {-1, 0}},
    {show_information_calls_clear, 1, {{show_information_list, 0}}, {-1, 0}},
    {show_information_calls_local_storage, 0, {}, {show_information_store, 0}},
    {show_information_calls_make, 1, {{-1, 121}}, {show_information_first, 0}},
    {show_information_calls_construct, 1, {{show_information_first, 0}}, {-1, 0}},
    {show_information_calls_integer, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {show_information_calls_read, 2, {{show_information_first, 0}, {-2, 0}}, {-1, 0}},
    {show_information_calls_find,
     3,
     {{show_information_first, 0}, {-3, 0}, {-3, 0}},
     {show_information_line_a, 0}},
    {show_information_calls_set,
     4,
     {{show_information_line_a, 0}, {-1, 1}, {show_information_copy, 1}, {-1, 1}},
     {-1, 0}},
    {show_information_calls_append,
     2,
     {{show_information_list, 0}, {show_information_first, 0}},
     {-1, 0}},
    {show_information_calls_local_storage, 0, {}, {show_information_store, 0}},
    {show_information_calls_make, 1, {{-1, 121}}, {show_information_second, 0}},
    {show_information_calls_construct, 1, {{show_information_second, 0}}, {-1, 0}},
    {show_information_calls_integer, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {show_information_calls_read, 2, {{show_information_second, 0}, {-2, 0}}, {-1, 0}},
    {show_information_calls_find,
     3,
     {{show_information_second, 0}, {-3, 0}, {-3, 0}},
     {show_information_line_b, 0}},
    {show_information_calls_set,
     4,
     {{show_information_line_b, 0}, {-1, 1}, {show_information_copy, 8}, {-1, 1}},
     {-1, 0}},
    {show_information_calls_append,
     2,
     {{show_information_list, 0}, {show_information_second, 0}},
     {-1, 0}},
    {show_information_calls_local_storage, 0, {}, {show_information_store, 0}},
    {show_information_calls_select, 2, {{show_information_list, 0}, {-1, 0}}, {-1, 0}},
    {show_information_calls_free, 1, {{show_information_copy, 0}}, {-1, 0}},
    {show_information_calls_acquire, 0, {}, {show_information_lock, 0}},
    {show_information_calls_release, 1, {{show_information_lock, 0}}, {-1, 0}},
    {show_information_calls_dispose, 1, {{-2, 0}}, {-1, 0}},
    {show_information_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {show_information_calls_open,
     3,
     {{show_information_panel, 0}, {-3, 0}, {-1, 1}},
     {show_information_panel, 0}},
    {show_information_calls_find,
     3,
     {{show_information_parent, 0}, {-3, 0}, {-3, 0}},
     {show_information_guide, 0}},
    {show_information_calls_attach,
     2,
     {{show_information_panel, 0}, {show_information_guide, 0}},
     {-1, 0}},
    {show_information_calls_place, 3, {{show_information_panel, 0}, {-1, 101}, {-1, 166}}, {-1, 0}},
    {show_information_calls_find,
     3,
     {{show_information_panel, 0}, {-3, 0}, {-3, 0}},
     {show_information_list, 0}},
    {show_information_calls_find,
     3,
     {{show_information_panel, 0}, {-3, 0}, {-3, 0}},
     {show_information_pattern, 0}},
    {show_information_calls_format, 1, {{-2, 0}}, {-1, 0}},
    {show_information_calls_stream, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {show_information_calls_buffer, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {show_information_calls_write, 2, {{-2, 0}, {show_information_pattern, 0}}, {-1, 0}},
    {show_information_calls_body, 1, {{show_information_scenario, 0}}, {show_information_text, 0}},
    {show_information_calls_allocate, 2, {{-3, 0}, {-1, 16}}, {show_information_copy, 0}},
    {show_information_calls_find,
     3,
     {{show_information_pattern, 0}, {-3, 0}, {-3, 0}},
     {show_information_label, 0}},
    {show_information_calls_acquire, 0, {}, {show_information_lock, 0}},
    {show_information_calls_bind, 1, {{show_information_lock, 0}}, {show_information_interface, 0}},
    {show_information_calls_wrap,
     4,
     {{show_information_interface, 0}, {-1, 281}, {show_information_copy, 0}, {-1, 5}},
     {-1, 0}},
    {show_information_calls_clear, 1, {{show_information_list, 0}}, {-1, 0}},
    {show_information_calls_local_storage, 0, {}, {show_information_store, 0}},
    {show_information_calls_make, 1, {{-1, 121}}, {show_information_first, 0}},
    {show_information_calls_construct, 1, {{show_information_first, 0}}, {-1, 0}},
    {show_information_calls_integer, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {show_information_calls_read, 2, {{show_information_first, 0}, {-2, 0}}, {-1, 0}},
    {show_information_calls_find,
     3,
     {{show_information_first, 0}, {-3, 0}, {-3, 0}},
     {show_information_line_a, 0}},
    {show_information_calls_set,
     4,
     {{show_information_line_a, 0}, {-1, 1}, {show_information_copy, 1}, {-1, 1}},
     {-1, 0}},
    {show_information_calls_append,
     2,
     {{show_information_list, 0}, {show_information_first, 0}},
     {-1, 0}},
    {show_information_calls_local_storage, 0, {}, {show_information_store, 0}},
    {show_information_calls_make, 1, {{-1, 121}}, {show_information_second, 0}},
    {show_information_calls_construct, 1, {{show_information_second, 0}}, {-1, 0}},
    {show_information_calls_integer, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {show_information_calls_read, 2, {{show_information_second, 0}, {-2, 0}}, {-1, 0}},
    {show_information_calls_find,
     3,
     {{show_information_second, 0}, {-3, 0}, {-3, 0}},
     {show_information_line_b, 0}},
    {show_information_calls_set,
     4,
     {{show_information_line_b, 0}, {-1, 1}, {show_information_copy, 8}, {-1, 1}},
     {-1, 0}},
    {show_information_calls_append,
     2,
     {{show_information_list, 0}, {show_information_second, 0}},
     {-1, 0}},
    {show_information_calls_local_storage, 0, {}, {show_information_store, 0}},
    {show_information_calls_select, 2, {{show_information_list, 0}, {-1, 0}}, {-1, 0}},
    {show_information_calls_free, 1, {{show_information_copy, 0}}, {-1, 0}},
    {show_information_calls_acquire, 0, {}, {show_information_lock, 0}},
    {show_information_calls_release, 1, {{show_information_lock, 0}}, {-1, 0}},
    {show_information_calls_dispose, 1, {{-2, 0}}, {-1, 0}},
    {show_information_calls_finish, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases nrgghqnhmm.

// Reference cases, generated: set wgqyhshwzv, 1 case. Do not edit by hand.
enum BriefingGuideBuffer : int8_t { briefing_guide_panel, briefing_guide_guide };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BriefingGuideRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BriefingGuideCase {
    const char* name{};
    BriefingGuideRef self{};
    int32_t left{};
    int32_t top{};
    int32_t panel_x{};
    int32_t panel_y{};
    int32_t panel_width{};
    int32_t panel_height{};
    BriefingGuideRef panel_owner{};
    int32_t guide_x{};
    int32_t guide_y{};
    int32_t guide_width{};
    int32_t guide_height{};
    /// Index into briefing_guide_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BriefingGuideCase briefing_guide_cases[] = {
    {"small",
     {briefing_guide_panel, 0},
     75,
     80,
     0,
     0,
     315,
     123,
     {briefing_guide_guide, 0},
     75,
     80,
     305,
     110,
     0,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BriefingGuideChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BriefingGuideChange briefing_guide_changes[] = {
    {briefing_guide_panel, 4, 0x41},
    {briefing_guide_panel, 8, 0x43},
};
// End of reference cases wgqyhshwzv.

/// Creates a control with separate disabled and ordinary captions.
Widget control(Kind kind, const std::string& name) {
    Widget item{};
    item.kind = kind;
    item.enabled = 1;
    item.name.text = name;
    item.state = 1;
    item.state_count = 2;
    item.texts.resize(2);
    item.texts[0].text.text = "disabled";
    return item;
}

/// Leaves already wrapped briefing text unchanged.
void keep_lines(void*, const Widget&, std::string&) {
}

/// Records the exact text and label supplied to the font handler.
struct Wrap {
    std::string name{};
    std::string font{};
    std::string text{};
    int32_t width{};
    int count{};

    /// Captures a copy before the caller splits the lines.
    static void capture(void* context, const Widget& label, std::string& body) {
        auto& call = *static_cast<Wrap*>(context);
        call.name = label.name.text;
        call.font = label.font.name.text;
        call.width = label.width;
        call.text = body;
        ++call.count;
    }
};

/// Compares every byte, including any untouched pause flags.
void check_pause() {
    Widget root{};
    for (const auto& row : pause_briefing_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->pause_bit = row.game_pause;
        auto expected = std::make_unique<KingdomsGame>(*game);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = pause_briefing_changes[row.first_change + i];
            OA_CHECK(change.buffer == pause_briefing_game);
            reinterpret_cast<unsigned char*>(expected.get())[change.offset] = change.value;
        }
        uint8_t held = row.held;
        fill_briefing(root, *game, held, 2, 0, "", "", "", {640, 480}, keep_lines, nullptr);
        OA_CHECK(held == (row.held_written ? row.held_after : row.held));
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(KingdomsGame)) == 0);
        dismiss_briefing(*game, held);
        OA_CHECK(game->pause_bit == (row.game_pause & 65534));
        OA_CHECK(held == 0);
        // A later manual pause belongs to the player.
        game->pause_bit = 1;
        dismiss_briefing(*game, held);
        OA_CHECK(game->pause_bit == 1);
    }
}

/// Checks lookup by name and class, the caption slot, alignment and counter.
void check_lines() {
    for (const auto& row : briefing_line_cases) {
        Widget root{};
        BriefingDialog dialog{};
        dialog.line = row.panel_line;
        BriefingDialog expected = dialog;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = briefing_line_changes[row.first_change + i];
            OA_CHECK(change.buffer == briefing_line_panel);
            reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
        }
        const auto* calls = briefing_line_calls + row.first_call;
        OA_CHECK(calls[0].called == briefing_line_calls_format);
        OA_CHECK(calls[0].arguments[2].offset == row.panel_line);
        OA_CHECK(calls[1].called == briefing_line_calls_find);
        const auto name = std::string("Line") + row.name;
        const bool present = calls[1].result.buffer == briefing_line_line;
        root.children.push_back(control(Kind::button, name));
        root.children.push_back(control(Kind::static_widget, "Other"));
        if (present)
            root.children.push_back(control(Kind::static_widget, name));
        OA_CHECK(briefing_line(dialog, root, "Title", row.heading != 0) == present);
        OA_CHECK(std::memcmp(&dialog, &expected, sizeof dialog) == 0);
        OA_CHECK(root.children.front().texts[1].text.text.empty());
        OA_CHECK(root.children[1].texts[1].text.text.empty());
        if (present) {
            const auto& label = root.children.back();
            const auto& caption =
                label.texts.at(static_cast<std::size_t>(calls[2].arguments[1].offset));
            OA_CHECK(label.texts[0].text.text == "disabled");
            OA_CHECK(caption.text.text == "Title");
            OA_CHECK(caption.text.length == 5);
            OA_CHECK(caption.alignment == calls[2].arguments[3].offset);
        }
    }
}

/// Checks both title layouts, including leading, doubled and trailing line breaks.
void check_headings() {
    constexpr std::string_view body = "\nfirst\n\nsecond\n";
    auto game = std::make_unique<KingdomsGame>();
    uint8_t held{};
    for (const auto& row : show_briefing_cases) {
        Widget root{};
        for (const char* name : {"Line3", "Line2", "Line1", "Line0"})
            root.children.push_back(control(Kind::static_widget, name));
        root.width = row.panel_width;
        root.height = row.panel_height;
        root.children[1].width = row.label_width;
        root.children[1].font.name.text = std::to_string(row.label_font);
        const auto* calls = show_briefing_calls + row.first_call;
        OA_CHECK(calls[1].called == show_briefing_calls_pause);
        OA_CHECK(calls[2].called == show_briefing_calls_kind);
        const auto kind = static_cast<int32_t>(calls[2].result.offset);
        const auto page = calls[3].called == show_briefing_calls_chapter
                              ? static_cast<int32_t>(calls[3].result.offset)
                              : 0;
        Wrap wrapped{};
        fill_briefing(
            root,
            *game,
            held,
            kind,
            page,
            "Capitolo",
            "Title",
            body,
            {row.display_width, row.display_height},
            Wrap::capture,
            &wrapped
        );
        OA_CHECK(game->pause_bit == 1 && held == 1);
        std::string chapter;
        std::size_t left = root.children.size();
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = show_briefing_calls[row.first_call + i];
            if (call.called == show_briefing_calls_format)
                chapter = "Capitolo " + std::to_string(call.arguments[3].offset);
            if (call.called == show_briefing_calls_wrap) {
                OA_CHECK(wrapped.name == "Line2");
                OA_CHECK(wrapped.width == call.arguments[1].offset);
                OA_CHECK(wrapped.font == std::to_string(call.arguments[3].offset));
                OA_CHECK(wrapped.count == 1 && wrapped.text == body);
            }
            if (call.called == show_briefing_calls_centre) {
                OA_CHECK(root.x == call.arguments[1].offset);
                OA_CHECK(root.y == call.arguments[2].offset);
                for (const auto& item : root.children)
                    OA_CHECK(item.x == root.x && item.y == root.y);
            }
            if (call.called != show_briefing_calls_put)
                continue;
            const auto& label = root.children.at(--left).texts[1];
            const auto source = call.arguments[1];
            if (source.buffer == show_briefing_copy) {
                const auto text = body.substr(static_cast<std::size_t>(source.offset));
                OA_CHECK(label.text.text == text.substr(0, text.find('\n')));
            } else {
                OA_CHECK(
                    label.text.text == (source.buffer == show_briefing_title ? "Title" : chapter)
                );
            }
            OA_CHECK(label.alignment == (call.arguments[2].offset ? 0 : 1));
        }
        while (left)
            OA_CHECK(root.children.at(--left).texts[1].text.text.empty());
        dismiss_briefing(*game, held);
        OA_CHECK(held == 0 && game->pause_bit == 0);
    }
    Widget root{};
    auto label = control(Kind::static_widget, "Line0");
    label.texts.resize(1);
    root.children = {
        label,
        control(Kind::static_widget, "Line1"),
        control(Kind::static_widget, "Line3"),
        control(Kind::static_widget, "Line2")
    };
    Wrap fallback{};
    fill_briefing(
        root, *game, held, 3, 6, "Chapter", "Title", {}, {640, 480}, Wrap::capture, &fallback
    );
    OA_CHECK(fallback.text == "WARNING: This mission does not have any briefing text!!!\n");
    OA_CHECK(root.children[0].texts.size() == 1);
    OA_CHECK(
        root.children[1].texts[1].text.text ==
        "WARNING: This mission does not have any briefing text!!!"
    );
    OA_CHECK(root.children[2].texts[1].text.text.empty());
    auto wrap = [](void*, const Widget&, std::string& text) {
        OA_CHECK(text == "Hold ground");
        text[4] = '\n';
    };
    fill_briefing(
        root,
        *game,
        held,
        2,
        0,
        "",
        "Title",
        std::string_view("Hold ground\0ignore", 18),
        {640, 480},
        wrap,
        nullptr
    );
    OA_CHECK(root.children[1].texts[1].text.text == "Hold");
    OA_CHECK(root.children[3].texts[1].text.text == "ground");
}

/// Creates the parent at its centred position with a movable placement guide.
Widget information(int32_t x = 75, int32_t y = 80) {
    auto parent = control(Kind::dialog, "GameInformation");
    parent.width = 512;
    parent.height = 432;
    auto guide = control(Kind::group_box, "PanelPlacementGuide");
    guide.x = x;
    guide.y = y;
    guide.width = 315;
    guide.height = 123;
    auto group = control(Kind::group_box, "GroupBox0");
    group.children = {
        control(Kind::radio_button, "Briefing"), control(Kind::radio_button, "GameSettings")
    };
    group.children[0].state = 2;
    group.children[1].state = 2;
    parent.children = {guide, group};
    return parent;
}

/// Builds the information page at a different origin to exercise placement of all children.
Widget new_page() {
    Widget list = control(Kind::list_box, "Briefing");
    list.width = 315;
    list.height = 121;
    list.y = 2;
    auto slider = control(Kind::slider, "slider");
    slider.x = 290;
    slider.y = 2;
    slider.width = 25;
    slider.height = 121;
    slider.step = 1;
    for (const char* name : {"incbutton", "sbutton", "decbutton"}) {
        auto& button = slider.children.emplace_back(control(Kind::scroll_button, name));
        button.x = 290;
        button.width = 25;
        button.height = 21;
    }
    slider.children[0].y = 2;
    slider.children[1].y = 80;
    slider.children[1].height = 22;
    slider.children[2].y = 102;
    list.children.push_back(slider);
    Widget pattern = control(Kind::group_box, "BriefingLineTemplate");
    pattern.height = 20;
    pattern.hittable = 1;
    pattern.y = 2;
    pattern.children.push_back(control(Kind::static_widget, "BriefingText"));
    pattern.children.front().x = 6;
    pattern.children.front().y = 2;
    auto page = control(Kind::panel, "BriefingPanel");
    page.width = 315;
    page.height = 123;
    list.children.push_back(pattern);
    page.children.push_back(list);
    return page;
}

/// Checks placement, label arguments, list flags and ordered row insertion.
void check_information_rows() {
    constexpr std::string_view body = "\nfirst\n\nsecond\n";
    for (const auto& row : show_information_cases) {
        auto root = information(row.guide_x, row.guide_y);
        auto page = new_page();
        page.children[0].children[1].close_byte = row.pattern_close;
        auto& label = page.children[0].children[1].children[0];
        label.width = row.label_width;
        label.font.name.text = std::to_string(row.label_font);
        page.children[0].selected_colour.component[0] = 255;
        page.children[0].children.push_back(control(Kind::group_box, "OldRow"));
        KingdomsListBox rows{};
        rows.hide_selection = row.list_hide;
        Wrap wrapped{};
        OA_CHECK(fill_game_info(root, page, rows, body, {640, 480}, Wrap::capture, &wrapped));
        const auto& guide = root.children.at(0);
        const auto& mounted = guide.children.at(0);
        const auto& pattern = mounted.children.at(1);
        const auto& list = mounted.children.at(0);
        OA_CHECK(info_list(root) == &list);
        OA_CHECK(list.selected_colour.component[0] == 255);
        OA_CHECK(
            root.children[1].children[0].state == 1 && root.children[1].children[1].state == 2
        );
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = show_information_changes[row.first_change + i];
            if (change.buffer == show_information_list) {
                OA_CHECK(rows.hide_selection == change.value);
            } else {
                OA_CHECK(change.buffer == show_information_pattern);
                OA_CHECK(
                    pattern.close_byte == change.value && !pattern.enabled && !pattern.hittable
                );
            }
        }
        int32_t appended = 0;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = show_information_calls[row.first_call + i];
            if (call.called == show_information_calls_attach) {
                OA_CHECK(guide.children.size() == 1 && mounted.name.text == "BriefingPanel");
            } else if (call.called == show_information_calls_place) {
                OA_CHECK(mounted.x == call.arguments[1].offset);
                OA_CHECK(mounted.y == call.arguments[2].offset);
                OA_CHECK(list.x == mounted.x && list.y == mounted.y + 2);
                OA_CHECK(list.children.front().x == mounted.x + 290);
                OA_CHECK(list.children.front().children.front().y == mounted.y + 2);
            } else if (call.called == show_information_calls_wrap) {
                OA_CHECK(wrapped.name == "BriefingText" && wrapped.text == body);
                OA_CHECK(wrapped.width == call.arguments[1].offset);
                OA_CHECK(wrapped.font == std::to_string(call.arguments[3].offset));
                OA_CHECK(wrapped.count == 1);
            } else if (call.called == show_information_calls_set) {
                const auto& line =
                    list.children.at(static_cast<std::size_t>(appended + 1)).children.at(0);
                const auto& caption =
                    line.texts.at(static_cast<std::size_t>(call.arguments[1].offset));
                const auto text = body.substr(static_cast<std::size_t>(call.arguments[2].offset));
                OA_CHECK(caption.text.text == text.substr(0, text.find('\n')));
                OA_CHECK(caption.alignment == call.arguments[3].offset);
                OA_CHECK(line.x == mounted.x + 6 && line.y == list.y + 20 * appended);
            } else if (call.called == show_information_calls_append) {
                ++appended;
            } else if (call.called == show_information_calls_select) {
                OA_CHECK(
                    list.selection == call.arguments[1].offset && rows.selection == list.selection
                );
            }
        }
        OA_CHECK(list.item_count == appended && rows.item_count == appended);
        OA_CHECK(list.children.size() == 3);
    }
}

/// Checks the guide edges when the page is wider and taller than its parent.
void check_small_guide() {
    KingdomsListBox rows{};
    for (const auto& row : briefing_guide_cases) {
        auto parent = information(row.guide_x, row.guide_y);
        auto& guide = parent.children.at(0);
        guide.width = row.guide_width;
        guide.height = row.guide_height;
        auto page = new_page();
        page.width = row.panel_width;
        page.height = row.panel_height;
        page.x = row.panel_x;
        page.y = row.panel_y;
        oa::kingdoms::KingdomsWindow expected{};
        expected.left = row.panel_x;
        expected.top = row.panel_y;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = briefing_guide_changes[row.first_change + i];
            OA_CHECK(change.buffer == briefing_guide_panel);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        OA_CHECK(fill_game_info(parent, page, rows, "Orders", {640, 480}, keep_lines, nullptr));
        const auto& placed = guide.children.at(0);
        OA_CHECK(placed.x == expected.left && placed.y == expected.top);
    }
}

/// Checks the viewport, scroll range, both end stops and reopening the same page.
void check_information() {
    auto panel = information();
    KingdomsListBox rows{};
    OA_CHECK(fill_game_info(
        panel, new_page(), rows, "A\nB\nC\nD\nE\nF\nG\nH\n\n", {640, 480}, keep_lines, nullptr
    ));
    auto& list = *info_list(panel);
    const auto& bar = list.children.at(0);
    OA_CHECK(list.item_count == 8 && list.children.size() == 9);
    OA_CHECK(list.selection == 0 && list.first_row == 0 && list.last_row == 5);
    OA_CHECK(bar.enabled && bar.maximum == 2 && bar.value == 2);
    OA_CHECK(list.children.at(6).enabled && list.children.at(6).y == 182);
    OA_CHECK(!list.children.at(7).enabled);
    scroll_game_info(panel, 1, rows);
    OA_CHECK(!list.children.at(1).enabled && list.children.at(2).enabled);
    OA_CHECK(list.first_row == 1 && list.last_row == 6 && bar.value == 1);
    OA_CHECK(rows.first_visible == 1 && rows.last_visible == 6 && rows.hide_selection == 1);
    OA_CHECK(list.children.at(7).children.at(0).y == 182);
    scroll_game_info(panel, 80, rows);
    OA_CHECK(list.first_row == 2 && list.last_row == 7 && bar.value == 0);
    const auto& last = list.children.at(8).children.at(0);
    OA_CHECK(last.y == 182 && last.texts[1].text.text == "H" && last.texts[1].alignment == 1);
    list.height = 120;
    scroll_game_info(panel, -1, rows);
    OA_CHECK(list.first_row == 0 && list.last_row == 4 && bar.maximum == 3);
    OA_CHECK(!list.children.at(6).enabled);
    OA_CHECK(fill_game_info(panel, new_page(), rows, "A\n\nB", {640, 480}, keep_lines, nullptr));
    OA_CHECK(panel.children[0].children.size() == 1);
    const auto& reopened = *info_list(panel);
    OA_CHECK(reopened.item_count == 2 && reopened.children.size() == 3 && reopened.last_row == 1);
    OA_CHECK(!reopened.children.at(0).enabled && reopened.children.at(0).maximum == 0);
    OA_CHECK(reopened.children.at(2).children.at(0).texts[1].text.text == "B");
    auto stale = new_page();
    stale.children.at(0).first_row = 7;
    stale.children.at(0).last_row = 8;
    stale.children.at(0).selection = 7;
    OA_CHECK(fill_game_info(panel, stale, rows, "", {640, 480}, keep_lines, nullptr));
    const auto& empty = *info_list(panel);
    OA_CHECK(empty.item_count == 0 && empty.children.size() == 1 && empty.selection == -1);
    OA_CHECK(!empty.children.front().enabled && rows.last_visible == -1);
    OA_CHECK(empty.first_row == 0 && empty.last_row == -1 && rows.selection == -1);
    auto truncate = [](void*, const Widget&, std::string& text) { text.at(1) = '\0'; };
    OA_CHECK(fill_game_info(panel, new_page(), rows, "A B", {640, 480}, truncate, nullptr));
    OA_CHECK(info_list(panel)->children.at(1).children.at(0).texts.at(1).text.text == "A");
}

/// Checks every line, including the last append before the list's first selection.
void check_long_orders() {
    using namespace briefing_rows;
    for (const auto& entry : orders_cases) {
        auto panel = information(entry.guide_x, entry.guide_y);
        auto page = new_page();
        auto& pattern = page.children[0].children[1];
        pattern.close_byte = entry.pattern_close;
        pattern.children[0].width = entry.label_width;
        pattern.children[0].font.name.text = std::to_string(entry.label_font);
        const std::string_view text(reinterpret_cast<const char*>(entry.text_body));
        KingdomsListBox rows{};
        rows.hide_selection = entry.list_hide;
        Wrap wrapped{};
        OA_CHECK(fill_game_info(panel, page, rows, text, {640, 480}, Wrap::capture, &wrapped));
        auto& list = *info_list(panel);
        const auto& slider = list.children.at(0);
        OA_CHECK(slider.kind == Kind::slider && slider.enabled);
        OA_CHECK(rows.item_limit == 65535 && rows.item_count == 505);
        OA_CHECK(list.item_count == 505 && list.children.size() == 506);
        if (list.children.size() != 506)
            continue;
        OA_CHECK(list.children.at(1).children.at(0).texts.at(1).text.text == "000");
        OA_CHECK(!list.children.back().enabled);
        const auto& mounted = panel.children[0].children.at(0);
        for (uint32_t i = 0; i < entry.change_count; ++i) {
            const auto& change = orders_changes[entry.first_change + i];
            if (change.buffer == orders_list)
                OA_CHECK(rows.hide_selection == change.value);
            else {
                OA_CHECK(change.buffer == orders_pattern);
                OA_CHECK(mounted.children.at(1).close_byte == change.value);
            }
        }
        int32_t captions = 0, appended = 0;
        for (uint32_t i = 0; i < entry.call_count; ++i) {
            const auto& call = orders_calls[entry.first_call + i];
            if (call.called == orders_calls_place) {
                OA_CHECK(
                    mounted.x == call.arguments[1].offset && mounted.y == call.arguments[2].offset
                );
            } else if (call.called == orders_calls_wrap) {
                OA_CHECK(wrapped.text == text && wrapped.count == 1);
                OA_CHECK(wrapped.width == call.arguments[1].offset);
                OA_CHECK(wrapped.font == std::to_string(call.arguments[3].offset));
            } else if (call.called == orders_calls_set) {
                OA_CHECK(captions == appended);
                ++captions;
                OA_CHECK(
                    call.arguments[0].buffer == (captions == 505 ? orders_line_b : orders_line_a)
                );
                OA_CHECK(call.arguments[2].buffer == orders_copy);
                const auto line = text.substr(static_cast<std::size_t>(call.arguments[2].offset));
                const auto& label =
                    list.children.at(static_cast<std::size_t>(captions)).children.at(0);
                const auto& shown =
                    label.texts.at(static_cast<std::size_t>(call.arguments[1].offset));
                OA_CHECK(shown.text.text == line.substr(0, line.find('\n')));
                OA_CHECK(shown.alignment == call.arguments[3].offset);
            } else if (call.called == orders_calls_append) {
                ++appended;
                OA_CHECK(captions == appended && call.arguments[0].buffer == orders_list);
                OA_CHECK(
                    call.arguments[1].buffer == (appended == 505 ? orders_second : orders_first)
                );
            } else if (call.called == orders_calls_select) {
                OA_CHECK(captions == 505 && appended == 505);
                OA_CHECK(
                    rows.selection == call.arguments[1].offset && list.selection == rows.selection
                );
            }
        }
        OA_CHECK(rows.item_count == appended && captions == appended);
        scroll_game_info(panel, 504, rows);
        OA_CHECK(rows.first_visible == 499 && rows.last_visible == 504);
        OA_CHECK(list.first_row == 499 && list.last_row == 504);
        OA_CHECK(slider.maximum == 499 && slider.value == 0);
        OA_CHECK(!list.children.at(1).enabled && list.children.back().enabled);
        const auto& final_label = list.children.back().children.at(0);
        OA_CHECK(final_label.y == 182 && final_label.texts.at(1).text.text == "504");
    }
}

/// The slider stays in front when a loaded list drops its oldest row.
void check_order_limit() {
    using namespace briefing_rows;
    for (const auto& entry : order_insert_cases) {
        std::string text = "Oldest\n";
        for (int32_t i = 1; i < entry.box_count; ++i)
            text += "Row\n";
        text += "Last\n";
        auto panel = information();
        KingdomsListBox rows{}, expected{};
        expected.item_count = entry.box_count;
        for (uint32_t i = 0; i < entry.change_count; ++i) {
            const auto& change = order_insert_changes[entry.first_change + i];
            OA_CHECK(change.buffer == order_insert_box);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        OA_CHECK(fill_game_info(panel, new_page(), rows, text, {640, 480}, keep_lines, nullptr));
        const auto& list = *info_list(panel);
        OA_CHECK(rows.item_limit == entry.box_limit && rows.item_count == expected.item_count);
        OA_CHECK(list.item_count == expected.item_count);
        OA_CHECK(list.children.size() == static_cast<std::size_t>(expected.item_count) + 1);
        OA_CHECK(list.children.at(0).kind == Kind::slider);
        bool removed = false;
        for (uint32_t i = 0; i < entry.call_count; ++i) {
            const auto& call = order_insert_calls[entry.first_call + i];
            if (call.called == order_insert_calls_attach) {
                OA_CHECK(
                    call.arguments[0].buffer == entry.item.buffer &&
                    call.arguments[1].buffer == entry.self.buffer
                );
                OA_CHECK(list.children.back().children.at(0).texts.at(1).text.text == "Last");
            } else if (call.called == order_insert_calls_find) {
                OA_CHECK(call.result.buffer == entry.items_slider.buffer);
            } else if (call.called == order_insert_calls_detach) {
                OA_CHECK(call.arguments[0].buffer == entry.items_old.buffer);
                removed = true;
            } else if (call.called == order_insert_calls_destroy) {
                OA_CHECK(removed && call.arguments[0].buffer == entry.items_old.buffer);
            }
        }
        const auto& first = list.children.at(1).children.at(0).texts.at(1);
        OA_CHECK(first.text.text == (removed ? "Row" : "Oldest"));
    }
}

/// Checks incomplete controls without discarding the page already attached.
void check_limits() {
    KingdomsListBox rows{};
    Widget empty{};
    OA_CHECK(!fill_game_info(empty, new_page(), rows, "Text", {640, 480}, keep_lines, nullptr));
    scroll_game_info(empty, 0, rows);
    OA_CHECK(empty.children.empty() && !info_list(empty));
    auto panel = information();
    OA_CHECK(!info_list(panel));
    auto page = new_page();
    page.children.push_back(control(Kind::group_box, "Other"));
    OA_CHECK(fill_game_info(panel, page, rows, "A\nB", {640, 480}, keep_lines, nullptr));
    const auto& attached = panel.children[0].children.front();
    OA_CHECK(attached.children.size() == 3 && attached.children.at(1).name.text == "Other");
    auto& list = *info_list(panel);
    list.height = 0;
    scroll_game_info(panel, 1, rows);
    OA_CHECK(list.first_row == 0 && list.last_row == 1);
    list.height = 121;
    list.children[1].height = 0;
    scroll_game_info(panel, 1, rows);
    OA_CHECK(list.first_row == 0 && list.last_row == 1);
    list.children[1].height = 1;
    list.height = 1;
    scroll_game_info(panel, 0, rows);
    OA_CHECK(list.last_row == -1 && !list.children[1].enabled);
    list.height = 2;
    scroll_game_info(panel, 0, rows);
    OA_CHECK(list.last_row == 0 && list.children[1].enabled);
    page = new_page();
    auto reject = [&] {
        OA_CHECK(!fill_game_info(panel, page, rows, "Text", {640, 480}, keep_lines, nullptr));
        OA_CHECK(info_list(panel)->item_count == 2);
    };
    page.children[0].children[1].children.clear();
    reject();
    page = new_page();
    page.children[0].children[1].children.push_back(control(Kind::button, "Other"));
    reject();
    page = new_page();
    page.children[0].children[1].children.front().children.push_back(
        control(Kind::button, "Other")
    );
    reject();
    page = new_page();
    page.children[0].children[1].children.front().kind = Kind::button;
    reject();
    page = new_page();
    page.children[0].children[1].name.text = "Wrong";
    reject();
    page = new_page();
    page.children[0].kind = Kind::radio_button;
    reject();
}

} // namespace

int main() {
    check_pause();
    check_lines();
    check_headings();
    check_information_rows();
    check_small_guide();
    check_information();
    check_long_orders();
    check_order_limit();
    check_limits();
    return oa::test::check_exit_status();
}

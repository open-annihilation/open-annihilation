// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog focus, clicks, visibility, message pumping and child hit testing.

#include "oa/kingdoms/ui/gui/dialog.hpp"

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#ifndef _WIN32
#include <cstdio>
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Reference cases, generated: set nkyrggpskr, 9 cases. Do not edit by hand.
enum CloseWindowBuffer : int8_t { close_window_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseWindowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseWindowCase {
    const char* name{};
    CloseWindowRef window_ref{};
    uint8_t window_shown{};
    uint8_t window_backdrop{};
    int32_t shown_count{};
    int32_t cover_count{};
    bool shown_count_written{};
    int32_t shown_count_after{};
    bool cover_count_written{};
    int32_t cover_count_after{};
    /// Index into close_window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CloseWindowCase close_window_cases[] = {
    {"both counts drop", {close_window_window, 0}, 7u, 1u, 4, 2, true, 3, true, 1, 0, 1, 0, 2},
    {"hidden then covering", {close_window_window, 0}, 7u, 1u, 4, 2, false, 0, true, 1, 1, 1, 2, 2},
    {"shown then not covering",
     {close_window_window, 0},
     7u,
     1u,
     4,
     2,
     true,
     3,
     false,
     0,
     2,
     1,
     4,
     2},
    {"no backdrop", {close_window_window, 0}, 7u, 0u, 4, 2, true, 3, false, 0, 3, 1, 6, 1},
    {"hidden no backdrop", {close_window_window, 0}, 7u, 0u, 4, 2, false, 0, false, 0, 4, 1, 7, 1},
    {"counts pass zero", {close_window_window, 0}, 1u, 2u, 0, 0, true, -1, true, -1, 5, 1, 8, 2},
    {"high byte of the first result",
     {close_window_window, 0},
     3u,
     255u,
     9,
     8,
     false,
     0,
     true,
     7,
     6,
     1,
     10,
     2},
    {"high byte of the second result",
     {close_window_window, 0},
     3u,
     128u,
     9,
     8,
     true,
     8,
     false,
     0,
     7,
     1,
     12,
     2},
    {"low byte set above 255",
     {close_window_window, 0},
     3u,
     1u,
     1,
     -5,
     true,
     0,
     true,
     -6,
     8,
     1,
     14,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseWindowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CloseWindowChange close_window_changes[] = {
    {close_window_window, 20, 0x00},
    {close_window_window, 20, 0x00},
    {close_window_window, 20, 0x00},
    {close_window_window, 20, 0x00},
    {close_window_window, 20, 0x00},
    {close_window_window, 20, 0x00},
    {close_window_window, 20, 0x00},
    {close_window_window, 20, 0x00},
    {close_window_window, 20, 0x00},
};

enum CloseWindowCalled : uint8_t { close_window_calls_is_shown };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseWindowCall {
    CloseWindowCalled called{};
    uint8_t argument_count{};
    CloseWindowRef arguments[1]{};
    CloseWindowRef result{};
};

inline constexpr CloseWindowCall close_window_calls[] = {
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 1}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 1}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 0}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 1}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 1}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 0}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 1}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 0}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 1}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 1}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 256}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 1}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 1}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 256}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 257}},
    {close_window_calls_is_shown, 1, {{close_window_window, 0}}, {-1, 257}},
};

// End of reference cases nkyrggpskr.
// Reference cases, generated: set rwtzpjxnps, 5 cases. Do not edit by hand.
enum CloseFrameBuffer : int8_t { close_frame_window, close_frame_parent };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseFrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseFrameCase {
    const char* name{};
    CloseFrameRef window_ref{};
    uint8_t window_shown{};
    CloseFrameRef window_parent{};
    uint8_t window_filled{};
    uint8_t parent_shown{};
    int32_t shown_count{};
    int32_t cover_count{};
    bool shown_count_written{};
    int32_t shown_count_after{};
    bool cover_count_written{};
    int32_t cover_count_after{};
    /// Index into close_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CloseFrameCase close_frame_cases[] = {
    {"already clear", {close_frame_window, 0}, 0u, {-1, 0}, 1u, 0u, 6, 6, false, 0, false, 0, 0, 0},
    {"hidden by parent",
     {close_frame_window, 0},
     7u,
     {close_frame_parent, 0},
     1u,
     0u,
     4,
     2,
     false,
     0,
     false,
     0,
     0,
     1},
    {"shown through parent",
     {close_frame_window, 0},
     7u,
     {close_frame_parent, 0},
     128u,
     2u,
     4,
     2,
     true,
     3,
     true,
     1,
     1,
     1},
    {"plain", {close_frame_window, 0}, 1u, {-1, 0}, 0u, 0u, 1, 0, true, 0, false, 0, 2, 1},
    {"wrap",
     {close_frame_window, 0},
     255u,
     {-1, 0},
     255u,
     0u,
     (-2147483647 - 1),
     (-2147483647 - 1),
     true,
     2147483647,
     true,
     2147483647,
     3,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseFrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CloseFrameChange close_frame_changes[] = {
    {close_frame_window, 20, 0x00},
    {close_frame_window, 20, 0x00},
    {close_frame_window, 20, 0x00},
    {close_frame_window, 20, 0x00},
};

// End of reference cases rwtzpjxnps.
// Reference cases, generated: set mtthsjzkmn, 7 cases. Do not edit by hand.
enum PumpMessagesBuffer : int8_t {
    pump_messages_ui,
    pump_messages_input_a,
    pump_messages_input_b,
    pump_messages_desktop
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PumpMessagesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PumpMessagesCase {
    const char* name{};
    PumpMessagesRef ui_ref{};
    PumpMessagesRef ui_desktop{};
    PumpMessagesRef ui_input{};
    /// Index into pump_messages_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pump_messages_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PumpMessagesCase pump_messages_cases[] = {
    {"nothing waiting",
     {pump_messages_ui, 0},
     {pump_messages_desktop, 0},
     {pump_messages_input_a, 0},
     0,
     0,
     0,
     1},
    {"route refuses",
     {pump_messages_ui, 0},
     {pump_messages_desktop, 0},
     {pump_messages_input_a, 0},
     0,
     0,
     1,
     2},
    {"one message",
     {pump_messages_ui, 0},
     {pump_messages_desktop, 0},
     {pump_messages_input_a, 0},
     0,
     0,
     3,
     4},
    {"three messages",
     {pump_messages_ui, 0},
     {pump_messages_desktop, 0},
     {pump_messages_input_a, 0},
     0,
     0,
     7,
     10},
    {"peek low byte clear",
     {pump_messages_ui, 0},
     {pump_messages_desktop, 0},
     {pump_messages_input_a, 0},
     0,
     0,
     17,
     1},
    {"route low byte clear",
     {pump_messages_ui, 0},
     {pump_messages_desktop, 0},
     {pump_messages_input_a, 0},
     0,
     0,
     18,
     2},
    {"input read again",
     {pump_messages_ui, 0},
     {pump_messages_desktop, 0},
     {pump_messages_input_a, 0},
     0,
     1,
     20,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PumpMessagesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PumpMessagesChange pump_messages_changes[] = {
    {pump_messages_ui, 33, 0x12},
};

enum PumpMessagesCalled : uint8_t {
    pump_messages_calls_peek,
    pump_messages_calls_route,
    pump_messages_calls_pop
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PumpMessagesCall {
    PumpMessagesCalled called{};
    uint8_t argument_count{};
    PumpMessagesRef arguments[2]{};
    PumpMessagesRef result{};
};

inline constexpr PumpMessagesCall pump_messages_calls[] = {
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 0}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_route, 2, {{pump_messages_desktop, 0}, {-2, 0}}, {-1, 0}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_route, 2, {{pump_messages_desktop, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_pop, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 0}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 0}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_route, 2, {{pump_messages_desktop, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_pop, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 0}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_route, 2, {{pump_messages_desktop, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_pop, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 0}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_route, 2, {{pump_messages_desktop, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_pop, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 0}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 0}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 256}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_route, 2, {{pump_messages_desktop, 0}, {-2, 0}}, {-1, 256}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_a, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_route, 2, {{pump_messages_desktop, 0}, {-2, 0}}, {-1, 1}},
    {pump_messages_calls_pop, 2, {{pump_messages_input_b, 0}, {-2, 0}}, {-1, 0}},
    {pump_messages_calls_peek, 2, {{pump_messages_input_b, 0}, {-2, 0}}, {-1, 0}},
};

// End of reference cases mtthsjzkmn.
// Reference cases, generated: set nyqwyxqjzx, 4 cases. Do not edit by hand.
enum SendLeftClickBuffer : int8_t {
    send_left_click_label,
    send_left_click_found,
    send_left_click_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SendLeftClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SendLeftClickCase {
    const char* name{};
    SendLeftClickRef label_ref{};
    SendLeftClickRef found_calls{};
    int32_t found_left{};
    int32_t found_top{};
    uint32_t table_down{};
    uint32_t table_up{};
    /// Index into send_left_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SendLeftClickCase send_left_click_cases[] = {
    {"missing window", {send_left_click_label, 0}, {-1, 0}, 0, 0, 0u, 0u, 0, 1},
    {"ordinary point",
     {send_left_click_label, 0},
     {send_left_click_table, 0},
     11,
     -4,
     14317840u,
     15254800u,
     1,
     3},
    {"origin",
     {send_left_click_label, 0},
     {send_left_click_table, 0},
     0,
     0,
     14317840u,
     15254800u,
     4,
     3},
    {"negative edges",
     {send_left_click_label, 0},
     {send_left_click_table, 0},
     -8,
     400,
     14317840u,
     15254800u,
     7,
     3},
};

enum SendLeftClickCalled : uint8_t {
    send_left_click_calls_find,
    send_left_click_calls_left_down,
    send_left_click_calls_left_up
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SendLeftClickCall {
    SendLeftClickCalled called{};
    uint8_t argument_count{};
    SendLeftClickRef arguments[2]{};
    SendLeftClickRef result{};
};

inline constexpr SendLeftClickCall send_left_click_calls[] = {
    {send_left_click_calls_find, 2, {{send_left_click_label, 0}, {-1, 0}}, {-1, 0}},
    {send_left_click_calls_find,
     2,
     {{send_left_click_label, 0}, {-1, 0}},
     {send_left_click_found, 0}},
    {send_left_click_calls_left_down, 2, {{send_left_click_found, 0}, {-2, 0}}, {-1, 0}},
    {send_left_click_calls_left_up, 2, {{send_left_click_found, 0}, {-2, 0}}, {-1, 7}},
    {send_left_click_calls_find,
     2,
     {{send_left_click_label, 0}, {-1, 0}},
     {send_left_click_found, 0}},
    {send_left_click_calls_left_down, 2, {{send_left_click_found, 0}, {-2, 0}}, {-1, 0}},
    {send_left_click_calls_left_up, 2, {{send_left_click_found, 0}, {-2, 0}}, {-1, 7}},
    {send_left_click_calls_find,
     2,
     {{send_left_click_label, 0}, {-1, 0}},
     {send_left_click_found, 0}},
    {send_left_click_calls_left_down, 2, {{send_left_click_found, 0}, {-2, 0}}, {-1, 0}},
    {send_left_click_calls_left_up, 2, {{send_left_click_found, 0}, {-2, 0}}, {-1, 7}},
};

// End of reference cases nyqwyxqjzx.
// Reference cases, generated: set wxjjpnsjxy, 12 cases. Do not edit by hand.
enum HitTestChildrenBuffer : int8_t {
    hit_test_children_window,
    hit_test_children_table,
    hit_test_children_child_table,
    hit_test_children_child_a,
    hit_test_children_child_b,
    hit_test_children_child_c,
    hit_test_children_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HitTestChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HitTestChildrenCase {
    const char* name{};
    HitTestChildrenRef window_ref{};
    int32_t x{};
    int32_t y{};
    HitTestChildrenRef window_calls{};
    HitTestChildrenRef window_children_begin{};
    HitTestChildrenRef window_children_end{};
    uint32_t table_contains{};
    uint32_t child_table_child_at{};
    HitTestChildrenRef child_a_calls{};
    HitTestChildrenRef child_b_calls{};
    HitTestChildrenRef child_c_calls{};
    HitTestChildrenRef slots_s0{};
    HitTestChildrenRef slots_s1{};
    HitTestChildrenRef slots_s2{};
    HitTestChildrenRef result{};
    /// Index into hit_test_children_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into hit_test_children_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HitTestChildrenCase hit_test_children_cases[] = {
    {"hidden",
     {hit_test_children_window, 0},
     3,
     9,
     {hit_test_children_table, 0},
     {-1, 0},
     {-1, 0},
     16754960u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0,
     0,
     1},
    {"shown but missed",
     {hit_test_children_window, 0},
     3,
     9,
     {hit_test_children_table, 0},
     {-1, 0},
     {-1, 0},
     16754960u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_window, 0},
     0,
     0,
     1,
     2},
    {"hit and no children",
     {hit_test_children_window, 0},
     -1,
     0,
     {hit_test_children_table, 0},
     {-1, 0},
     {-1, 0},
     16754960u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_window, 0},
     0,
     0,
     3,
     2},
    {"last child wins",
     {hit_test_children_window, 0},
     3,
     9,
     {hit_test_children_table, 0},
     {hit_test_children_slots, 0},
     {hit_test_children_slots, 8},
     16754960u,
     14673936u,
     {hit_test_children_child_table, 0},
     {hit_test_children_child_table, 0},
     {-1, 0},
     {hit_test_children_child_a, 0},
     {hit_test_children_child_b, 0},
     {-1, 0},
     {hit_test_children_child_b, 0},
     0,
     0,
     5,
     4},
    {"empty slot keeps the earlier hit",
     {hit_test_children_window, 0},
     20,
     21,
     {hit_test_children_table, 0},
     {hit_test_children_slots, 0},
     {hit_test_children_slots, 12},
     16754960u,
     14673936u,
     {hit_test_children_child_table, 0},
     {-1, 0},
     {hit_test_children_child_table, 0},
     {hit_test_children_child_a, 0},
     {-1, 0},
     {hit_test_children_child_c, 0},
     {hit_test_children_child_a, 0},
     0,
     0,
     9,
     4},
    {"contains low byte clear",
     {hit_test_children_window, 0},
     3,
     9,
     {hit_test_children_table, 0},
     {hit_test_children_slots, 0},
     {hit_test_children_slots, 4},
     16754960u,
     14673936u,
     {hit_test_children_child_table, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_child_a, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_window, 0},
     0,
     0,
     13,
     2},
    {"shown low byte clear",
     {hit_test_children_window, 0},
     3,
     9,
     {hit_test_children_table, 0},
     {-1, 0},
     {-1, 0},
     16754960u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0,
     15,
     1},
    {"one child is walked",
     {hit_test_children_window, 0},
     4,
     5,
     {hit_test_children_table, 0},
     {hit_test_children_slots, 0},
     {hit_test_children_slots, 4},
     16754960u,
     14673936u,
     {hit_test_children_child_table, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_child_a, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_child_a, 0},
     0,
     0,
     16,
     3},
    {"child shortens the list",
     {hit_test_children_window, 0},
     6,
     7,
     {hit_test_children_table, 0},
     {hit_test_children_slots, 0},
     {hit_test_children_slots, 12},
     16754960u,
     14673936u,
     {hit_test_children_child_table, 0},
     {hit_test_children_child_table, 0},
     {hit_test_children_child_table, 0},
     {hit_test_children_child_a, 0},
     {hit_test_children_child_b, 0},
     {hit_test_children_child_c, 0},
     {hit_test_children_child_a, 0},
     0,
     1,
     19,
     3},
    {"one byte is not walked",
     {hit_test_children_window, 0},
     8,
     9,
     {hit_test_children_table, 0},
     {hit_test_children_slots, 0},
     {hit_test_children_slots, 1},
     16754960u,
     14673936u,
     {hit_test_children_child_table, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_child_a, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_window, 0},
     1,
     0,
     22,
     2},
    {"short vector is not walked",
     {hit_test_children_window, 0},
     1,
     2,
     {hit_test_children_table, 0},
     {hit_test_children_slots, 0},
     {hit_test_children_slots, 2},
     16754960u,
     14673936u,
     {hit_test_children_child_table, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_child_a, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_window, 0},
     1,
     0,
     24,
     2},
    {"null list is not walked",
     {hit_test_children_window, 0},
     12,
     13,
     {hit_test_children_table, 0},
     {-1, 0},
     {hit_test_children_slots, 4},
     16754960u,
     14673936u,
     {hit_test_children_child_table, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_child_a, 0},
     {-1, 0},
     {-1, 0},
     {hit_test_children_window, 0},
     1,
     0,
     26,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HitTestChildrenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HitTestChildrenChange hit_test_children_changes[] = {
    {hit_test_children_window, 52, 0x04},
};

enum HitTestChildrenCalled : uint8_t {
    hit_test_children_calls_is_shown,
    hit_test_children_calls_contains,
    hit_test_children_calls_child_at
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HitTestChildrenCall {
    HitTestChildrenCalled called{};
    uint8_t argument_count{};
    HitTestChildrenRef arguments[3]{};
    HitTestChildrenRef result{};
};

inline constexpr HitTestChildrenCall hit_test_children_calls[] = {
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 0}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 1}},
    {hit_test_children_calls_contains,
     3,
     {{hit_test_children_window, 0}, {-1, 3}, {-1, 9}},
     {-1, 0}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 1}},
    {hit_test_children_calls_contains,
     3,
     {{hit_test_children_window, 0}, {-1, 4294967295}, {-1, 0}},
     {-1, 1}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 1}},
    {hit_test_children_calls_contains,
     3,
     {{hit_test_children_window, 0}, {-1, 3}, {-1, 9}},
     {-1, 1}},
    {hit_test_children_calls_child_at,
     3,
     {{hit_test_children_child_a, 0}, {-1, 3}, {-1, 9}},
     {-1, 0}},
    {hit_test_children_calls_child_at,
     3,
     {{hit_test_children_child_b, 0}, {-1, 3}, {-1, 9}},
     {hit_test_children_child_b, 0}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 1}},
    {hit_test_children_calls_contains,
     3,
     {{hit_test_children_window, 0}, {-1, 20}, {-1, 21}},
     {-1, 1}},
    {hit_test_children_calls_child_at,
     3,
     {{hit_test_children_child_a, 0}, {-1, 20}, {-1, 21}},
     {hit_test_children_child_a, 0}},
    {hit_test_children_calls_child_at,
     3,
     {{hit_test_children_child_c, 0}, {-1, 20}, {-1, 21}},
     {-1, 0}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 1}},
    {hit_test_children_calls_contains,
     3,
     {{hit_test_children_window, 0}, {-1, 3}, {-1, 9}},
     {-1, 256}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 256}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 1}},
    {hit_test_children_calls_contains,
     3,
     {{hit_test_children_window, 0}, {-1, 4}, {-1, 5}},
     {-1, 1}},
    {hit_test_children_calls_child_at,
     3,
     {{hit_test_children_child_a, 0}, {-1, 4}, {-1, 5}},
     {hit_test_children_child_a, 0}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 1}},
    {hit_test_children_calls_contains,
     3,
     {{hit_test_children_window, 0}, {-1, 6}, {-1, 7}},
     {-1, 1}},
    {hit_test_children_calls_child_at,
     3,
     {{hit_test_children_child_a, 0}, {-1, 6}, {-1, 7}},
     {hit_test_children_child_a, 0}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 1}},
    {hit_test_children_calls_contains,
     3,
     {{hit_test_children_window, 0}, {-1, 8}, {-1, 9}},
     {-1, 1}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 1}},
    {hit_test_children_calls_contains,
     3,
     {{hit_test_children_window, 0}, {-1, 1}, {-1, 2}},
     {-1, 1}},
    {hit_test_children_calls_is_shown, 1, {{hit_test_children_window, 0}}, {-1, 1}},
    {hit_test_children_calls_contains,
     3,
     {{hit_test_children_window, 0}, {-1, 12}, {-1, 13}},
     {-1, 1}},
};

// End of reference cases wxjjpnsjxy.

// Reference cases, generated: set hvsnqhynnq, 15 cases. Do not edit by hand.
enum CycleChildBuffer : int8_t {
    cycle_child_dialog,
    cycle_child_slots,
    cycle_child_table,
    cycle_child_first,
    cycle_child_second,
    cycle_child_third,
    cycle_child_parent
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CycleChildRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CycleChildCase {
    const char* name{};
    CycleChildRef self{};
    CycleChildRef from_window{};
    uint8_t backwards{};
    uint8_t dialog_shown{};
    CycleChildRef dialog_parent{};
    CycleChildRef dialog_begin{};
    CycleChildRef dialog_end{};
    CycleChildRef slots_a{};
    CycleChildRef slots_b{};
    CycleChildRef slots_c{};
    uint32_t table_focus{};
    CycleChildRef first_calls{};
    uint8_t first_shown{};
    CycleChildRef second_calls{};
    uint8_t second_shown{};
    CycleChildRef third_calls{};
    uint8_t third_shown{};
    CycleChildRef parent_calls{};
    uint8_t parent_shown{};
    CycleChildRef result{};
    /// Index into cycle_child_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CycleChildCase cycle_child_cases[] = {
    {"no list",
     {cycle_child_dialog, 0},
     {-1, 0},
     0u,
     1u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {cycle_child_dialog, 0},
     0,
     0},
    {"empty list",
     {cycle_child_dialog, 0},
     {cycle_child_first, 0},
     1u,
     1u,
     {-1, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {cycle_child_dialog, 0},
     0,
     0},
    {"forward from last",
     {cycle_child_dialog, 0},
     {cycle_child_third, 0},
     0u,
     1u,
     {-1, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {cycle_child_first, 0},
     0,
     1},
    {"back from first",
     {cycle_child_dialog, 0},
     {cycle_child_first, 0},
     1u,
     1u,
     {-1, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {cycle_child_second, 0},
     1,
     1},
    {"skip null and wrap",
     {cycle_child_dialog, 0},
     {cycle_child_first, 0},
     0u,
     1u,
     {-1, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {-1, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {cycle_child_third, 0},
     2,
     2},
    {"backward after refusal",
     {cycle_child_dialog, 0},
     {cycle_child_third, 0},
     1u,
     1u,
     {-1, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {cycle_child_first, 0},
     4,
     2},
    {"unknown caller forward",
     {cycle_child_dialog, 0},
     {cycle_child_parent, 0},
     0u,
     1u,
     {-1, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {cycle_child_third, 0},
     6,
     1},
    {"unknown caller backward",
     {cycle_child_dialog, 0},
     {-1, 0},
     1u,
     1u,
     {-1, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {cycle_child_third, 0},
     7,
     1},
    {"no target forwards",
     {cycle_child_dialog, 0},
     {cycle_child_second, 0},
     0u,
     1u,
     {-1, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {cycle_child_dialog, 0},
     8,
     3},
    {"no target backwards",
     {cycle_child_dialog, 0},
     {cycle_child_second, 0},
     1u,
     1u,
     {-1, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {cycle_child_dialog, 0},
     11,
     3},
    {"hidden root",
     {cycle_child_dialog, 0},
     {-1, 0},
     1u,
     0u,
     {-1, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {-1, 0},
     14,
     0},
    {"hidden child asks forwards",
     {cycle_child_dialog, 0},
     {cycle_child_second, 0},
     1u,
     0u,
     {cycle_child_parent, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_first, 0},
     14,
     1},
    {"hidden parent refuses",
     {cycle_child_dialog, 0},
     {cycle_child_third, 0},
     1u,
     1u,
     {cycle_child_parent, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     0u,
     {-1, 0},
     15,
     1},
    {"parent asked first",
     {cycle_child_dialog, 0},
     {cycle_child_parent, 0},
     1u,
     0u,
     {cycle_child_parent, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {-1, 0},
     16,
     0},
    {"shown parent",
     {cycle_child_dialog, 0},
     {cycle_child_first, 0},
     0u,
     1u,
     {cycle_child_parent, 0},
     {cycle_child_slots, 0},
     {cycle_child_slots, 12},
     {cycle_child_first, 0},
     {cycle_child_second, 0},
     {cycle_child_third, 0},
     14673936u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_table, 0},
     1u,
     {cycle_child_second, 0},
     16,
     1},
};

enum CycleChildCalled : uint8_t { cycle_child_calls_target };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CycleChildCall {
    CycleChildCalled called{};
    uint8_t argument_count{};
    CycleChildRef arguments[3]{};
    CycleChildRef result{};
};

inline constexpr CycleChildCall cycle_child_calls[] = {
    {cycle_child_calls_target,
     3,
     {{cycle_child_first, 0}, {cycle_child_dialog, 0}, {-1, 0}},
     {cycle_child_first, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_third, 0}, {cycle_child_dialog, 0}, {-1, 1}},
     {cycle_child_second, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_third, 0}, {cycle_child_dialog, 0}, {-1, 0}},
     {-1, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_first, 0}, {cycle_child_dialog, 0}, {-1, 0}},
     {cycle_child_third, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_second, 0}, {cycle_child_dialog, 0}, {-1, 1}},
     {-1, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_first, 0}, {cycle_child_dialog, 0}, {-1, 1}},
     {cycle_child_first, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_first, 0}, {cycle_child_dialog, 0}, {-1, 0}},
     {cycle_child_third, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_third, 0}, {cycle_child_dialog, 0}, {-1, 1}},
     {cycle_child_third, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_third, 0}, {cycle_child_dialog, 0}, {-1, 0}},
     {-1, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_first, 0}, {cycle_child_dialog, 0}, {-1, 0}},
     {-1, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_second, 0}, {cycle_child_dialog, 0}, {-1, 0}},
     {-1, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_first, 0}, {cycle_child_dialog, 0}, {-1, 1}},
     {-1, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_third, 0}, {cycle_child_dialog, 0}, {-1, 1}},
     {-1, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_second, 0}, {cycle_child_dialog, 0}, {-1, 1}},
     {-1, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_parent, 0}, {cycle_child_dialog, 0}, {-1, 0}},
     {cycle_child_first, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_parent, 0}, {cycle_child_dialog, 0}, {-1, 0}},
     {-1, 0}},
    {cycle_child_calls_target,
     3,
     {{cycle_child_second, 0}, {cycle_child_dialog, 0}, {-1, 0}},
     {cycle_child_second, 0}},
};

// End of reference cases hvsnqhynnq.
// Reference cases, generated: set nhgtzzvnwx, 5 cases. Do not edit by hand.
enum DialogLeftBuffer : int8_t { dialog_left_window, dialog_left_table, dialog_left_message };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogLeftRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DialogLeftCase {
    const char* name{};
    DialogLeftRef self{};
    DialogLeftRef event{};
    DialogLeftRef window_calls{};
    uint32_t table_contains{};
    int32_t message_code{};
    int32_t message_key{};
    int32_t message_x{};
    int32_t message_y{};
    uint32_t message_buttons{};
    uint32_t result{};
    /// Index into dialog_left_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DialogLeftCase dialog_left_cases[] = {
    {"inside",
     {dialog_left_window, 0},
     {dialog_left_message, 0},
     {dialog_left_table, 0},
     16754960u,
     513,
     42,
     -19,
     351,
     3u,
     1u,
     0,
     1},
    {"outside",
     {dialog_left_window, 0},
     {dialog_left_message, 0},
     {dialog_left_table, 0},
     16754960u,
     513,
     42,
     2147483647,
     (-2147483647 - 1),
     3u,
     1u,
     1,
     2},
    {"low byte clear",
     {dialog_left_window, 0},
     {dialog_left_message, 0},
     {dialog_left_table, 0},
     16754960u,
     513,
     42,
     58,
     -46,
     3u,
     1u,
     3,
     2},
    {"low byte set",
     {dialog_left_window, 0},
     {dialog_left_message, 0},
     {dialog_left_table, 0},
     16754960u,
     513,
     42,
     0,
     9,
     3u,
     1u,
     5,
     1},
    {"upper byte retained",
     {dialog_left_window, 0},
     {dialog_left_message, 0},
     {dialog_left_table, 0},
     16754960u,
     513,
     42,
     0,
     9,
     3u,
     257u,
     6,
     1},
};

enum DialogLeftCalled : uint8_t { dialog_left_calls_contains, dialog_left_calls_beep };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DialogLeftCall {
    DialogLeftCalled called{};
    uint8_t argument_count{};
    DialogLeftRef arguments[3]{};
    DialogLeftRef result{};
};

inline constexpr DialogLeftCall dialog_left_calls[] = {
    {dialog_left_calls_contains,
     3,
     {{dialog_left_window, 0}, {-1, 4294967277}, {-1, 351}},
     {-1, 1}},
    {dialog_left_calls_contains,
     3,
     {{dialog_left_window, 0}, {-1, 2147483647}, {-1, 2147483648}},
     {-1, 0}},
    {dialog_left_calls_beep, 0, {}, {-1, 0}},
    {dialog_left_calls_contains,
     3,
     {{dialog_left_window, 0}, {-1, 58}, {-1, 4294967250}},
     {-1, 256}},
    {dialog_left_calls_beep, 0, {}, {-1, 0}},
    {dialog_left_calls_contains, 3, {{dialog_left_window, 0}, {-1, 0}, {-1, 9}}, {-1, 255}},
    {dialog_left_calls_contains, 3, {{dialog_left_window, 0}, {-1, 0}, {-1, 9}}, {-1, 257}},
};

// End of reference cases nhgtzzvnwx.
// Reference cases, generated: set qyvjjjwzgp, 5 cases. Do not edit by hand.
enum DialogRightBuffer : int8_t { dialog_right_window, dialog_right_table, dialog_right_message };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogRightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DialogRightCase {
    const char* name{};
    DialogRightRef self{};
    DialogRightRef event{};
    DialogRightRef window_calls{};
    uint32_t table_contains{};
    int32_t message_code{};
    int32_t message_key{};
    int32_t message_x{};
    int32_t message_y{};
    uint32_t message_buttons{};
    uint32_t result{};
    /// Index into dialog_right_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DialogRightCase dialog_right_cases[] = {
    {"inside",
     {dialog_right_window, 0},
     {dialog_right_message, 0},
     {dialog_right_table, 0},
     16754960u,
     516,
     42,
     -19,
     351,
     3u,
     1u,
     0,
     1},
    {"outside",
     {dialog_right_window, 0},
     {dialog_right_message, 0},
     {dialog_right_table, 0},
     16754960u,
     516,
     42,
     2147483647,
     (-2147483647 - 1),
     3u,
     1u,
     1,
     2},
    {"low byte clear",
     {dialog_right_window, 0},
     {dialog_right_message, 0},
     {dialog_right_table, 0},
     16754960u,
     516,
     42,
     58,
     -46,
     3u,
     1u,
     3,
     2},
    {"low byte set",
     {dialog_right_window, 0},
     {dialog_right_message, 0},
     {dialog_right_table, 0},
     16754960u,
     516,
     42,
     0,
     9,
     3u,
     1u,
     5,
     1},
    {"upper byte retained",
     {dialog_right_window, 0},
     {dialog_right_message, 0},
     {dialog_right_table, 0},
     16754960u,
     516,
     42,
     0,
     9,
     3u,
     257u,
     6,
     1},
};

enum DialogRightCalled : uint8_t { dialog_right_calls_contains, dialog_right_calls_beep };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DialogRightCall {
    DialogRightCalled called{};
    uint8_t argument_count{};
    DialogRightRef arguments[3]{};
    DialogRightRef result{};
};

inline constexpr DialogRightCall dialog_right_calls[] = {
    {dialog_right_calls_contains,
     3,
     {{dialog_right_window, 0}, {-1, 4294967277}, {-1, 351}},
     {-1, 1}},
    {dialog_right_calls_contains,
     3,
     {{dialog_right_window, 0}, {-1, 2147483647}, {-1, 2147483648}},
     {-1, 0}},
    {dialog_right_calls_beep, 0, {}, {-1, 0}},
    {dialog_right_calls_contains,
     3,
     {{dialog_right_window, 0}, {-1, 58}, {-1, 4294967250}},
     {-1, 256}},
    {dialog_right_calls_beep, 0, {}, {-1, 0}},
    {dialog_right_calls_contains, 3, {{dialog_right_window, 0}, {-1, 0}, {-1, 9}}, {-1, 255}},
    {dialog_right_calls_contains, 3, {{dialog_right_window, 0}, {-1, 0}, {-1, 9}}, {-1, 257}},
};

// End of reference cases qyvjjjwzgp.
// Reference cases, generated: set rjzqjgyjrw, 5 cases. Do not edit by hand.
enum DialogMiddleBuffer : int8_t {
    dialog_middle_window,
    dialog_middle_table,
    dialog_middle_message
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogMiddleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DialogMiddleCase {
    const char* name{};
    DialogMiddleRef self{};
    DialogMiddleRef event{};
    DialogMiddleRef window_calls{};
    uint32_t table_contains{};
    int32_t message_code{};
    int32_t message_key{};
    int32_t message_x{};
    int32_t message_y{};
    uint32_t message_buttons{};
    uint32_t result{};
    /// Index into dialog_middle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DialogMiddleCase dialog_middle_cases[] = {
    {"inside",
     {dialog_middle_window, 0},
     {dialog_middle_message, 0},
     {dialog_middle_table, 0},
     16754960u,
     519,
     42,
     -19,
     351,
     3u,
     1u,
     0,
     1},
    {"outside",
     {dialog_middle_window, 0},
     {dialog_middle_message, 0},
     {dialog_middle_table, 0},
     16754960u,
     519,
     42,
     2147483647,
     (-2147483647 - 1),
     3u,
     1u,
     1,
     2},
    {"low byte clear",
     {dialog_middle_window, 0},
     {dialog_middle_message, 0},
     {dialog_middle_table, 0},
     16754960u,
     519,
     42,
     58,
     -46,
     3u,
     1u,
     3,
     2},
    {"low byte set",
     {dialog_middle_window, 0},
     {dialog_middle_message, 0},
     {dialog_middle_table, 0},
     16754960u,
     519,
     42,
     0,
     9,
     3u,
     1u,
     5,
     1},
    {"upper byte retained",
     {dialog_middle_window, 0},
     {dialog_middle_message, 0},
     {dialog_middle_table, 0},
     16754960u,
     519,
     42,
     0,
     9,
     3u,
     257u,
     6,
     1},
};

enum DialogMiddleCalled : uint8_t { dialog_middle_calls_contains, dialog_middle_calls_beep };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DialogMiddleCall {
    DialogMiddleCalled called{};
    uint8_t argument_count{};
    DialogMiddleRef arguments[3]{};
    DialogMiddleRef result{};
};

inline constexpr DialogMiddleCall dialog_middle_calls[] = {
    {dialog_middle_calls_contains,
     3,
     {{dialog_middle_window, 0}, {-1, 4294967277}, {-1, 351}},
     {-1, 1}},
    {dialog_middle_calls_contains,
     3,
     {{dialog_middle_window, 0}, {-1, 2147483647}, {-1, 2147483648}},
     {-1, 0}},
    {dialog_middle_calls_beep, 0, {}, {-1, 0}},
    {dialog_middle_calls_contains,
     3,
     {{dialog_middle_window, 0}, {-1, 58}, {-1, 4294967250}},
     {-1, 256}},
    {dialog_middle_calls_beep, 0, {}, {-1, 0}},
    {dialog_middle_calls_contains, 3, {{dialog_middle_window, 0}, {-1, 0}, {-1, 9}}, {-1, 255}},
    {dialog_middle_calls_contains, 3, {{dialog_middle_window, 0}, {-1, 0}, {-1, 9}}, {-1, 257}},
};
// End of reference cases rjzqjgyjrw.

template <typename Record, typename Change>
void apply_changes(
    Record& record, uint32_t first, uint32_t count, const Change* changes, int8_t buffer
) {
    auto* bytes = reinterpret_cast<uint8_t*>(&record);
    for (uint32_t i = 0; i < count; ++i) {
        const auto& change = changes[first + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < sizeof(Record));
        bytes[change.offset] = change.value;
    }
}

/// The scripted cases can change visibility between the two tests. Supply
/// that visibility on the parent. Each walk resolves it for the null check
/// and again for the recursive call.
struct CloseState {
    const CloseWindowCase& test;
    KingdomsWindow parent{};
    uint32_t reads{};
};

void check_close() {
    for (const auto& test : close_window_cases) {
        KingdomsIWindow window{};
        std::memset(&window, 0xa5, sizeof window);
        window.window.enabled = test.window_shown;
        window.window.parent = 1;
        window.filled = test.window_backdrop;
        KingdomsIWindow expected = window;
        apply_changes(
            expected,
            test.first_change,
            test.change_count,
            close_window_changes,
            close_window_window
        );
        OpenWindowCounts counts{test.shown_count, test.cover_count};
        CloseState state{test};
        ToolkitStore store{&state};
        store.bytes = [](void* context, oa_ref32 reference) {
            auto& current = *static_cast<CloseState*>(context);
            OA_CHECK(reference == 1);
            const uint32_t index = current.reads++ / 2;
            OA_CHECK(index < current.test.call_count);
            if (index < current.test.call_count) {
                const auto& call = close_window_calls[current.test.first_call + index];
                OA_CHECK(call.called == close_window_calls_is_shown);
                OA_CHECK(call.argument_count == 1);
                OA_CHECK(call.arguments[0].buffer == close_window_window);
                OA_CHECK(call.arguments[0].offset == 0);
                OA_CHECK(call.result.buffer == -1);
                current.parent.enabled = static_cast<uint8_t>(call.result.offset);
            }
            return reinterpret_cast<uint8_t*>(&current.parent);
        };
        gui_close_window(window, counts, store);
        OA_CHECK(state.reads == 2 * test.call_count);
        OA_CHECK(std::memcmp(&window, &expected, sizeof window) == 0);
        OA_CHECK(
            counts.shown == (test.shown_count_written ? test.shown_count_after : test.shown_count)
        );
        OA_CHECK(
            counts.covering ==
            (test.cover_count_written ? test.cover_count_after : test.cover_count)
        );
    }
}

/// Exercise the complete ancestor test with fixed records, including a disabled frame.
void check_frame() {
    for (const auto& test : close_frame_cases) {
        KingdomsIWindow window{};
        KingdomsWindow parent{};
        parent.enabled = test.parent_shown;
        window.window.enabled = test.window_shown;
        window.window.parent = test.window_parent.buffer == close_frame_parent ? 1 : 0;
        window.filled = test.window_filled;
        KingdomsIWindow expected = window;
        const KingdomsWindow before = parent;
        apply_changes(
            expected, test.first_change, test.change_count, close_frame_changes, close_frame_window
        );
        OpenWindowCounts counts{test.shown_count, test.cover_count};
        ToolkitStore store{&parent};
        store.bytes = [](void* context, oa_ref32 reference) {
            OA_CHECK(reference == 1);
            return static_cast<uint8_t*>(context);
        };
        gui_close_window(window, counts, store);
        OA_CHECK(std::memcmp(&window, &expected, sizeof window) == 0);
        OA_CHECK(std::memcmp(&parent, &before, sizeof parent) == 0);
        OA_CHECK(
            counts.shown == (test.shown_count_written ? test.shown_count_after : test.shown_count)
        );
        OA_CHECK(
            counts.covering ==
            (test.cover_count_written ? test.cover_count_after : test.cover_count)
        );
    }
}

/// The two input identities differ by the one byte the recorded change writes.
constexpr oa_ref32 k_input_a = 0x00001100;
constexpr oa_ref32 k_input_b = 0x00001200;
constexpr oa_ref32 k_desktop = 0x00003300;

oa_ref32 pump_identity(int8_t buffer) {
    switch (buffer) {
    case pump_messages_input_a:
        return k_input_a;
    case pump_messages_input_b:
        return k_input_b;
    case pump_messages_desktop:
        return k_desktop;
    default:
        OA_CHECK(false);
        return 0;
    }
}

struct PumpState {
    KingdomsUi* ui{};
    const PumpMessagesCase* test{};
    uint32_t next{};
    KingdomsUiBlock desk{};
    KingdomsWindow focus{};
    KingdomsInputHandler input_a{};
    KingdomsInputHandler input_b{};
    const PumpMessagesCall* current{};
    uint32_t taken{};

    const PumpMessagesCall& advance(oa_ref32 reference) {
        OA_CHECK(next < test->call_count);
        if (next >= test->call_count) {
            std::abort();
        }
        current = &pump_messages_calls[test->first_call + next++];
        OA_CHECK(current->argument_count == 2);
        OA_CHECK(pump_identity(current->arguments[0].buffer) == reference);
        OA_CHECK(current->arguments[1].buffer == -2);
        OA_CHECK(current->arguments[1].offset == 0);
        return *current;
    }
};

void check_pump() {
    for (const auto& test : pump_messages_cases) {
        KingdomsUi ui{};
        ui.block = pump_identity(test.ui_desktop.buffer);
        ui.input_handler = pump_identity(test.ui_input.buffer);
        KingdomsUi expected = ui;
        apply_changes(
            expected, test.first_change, test.change_count, pump_messages_changes, pump_messages_ui
        );
        PumpState state{&ui, &test};
        DesktopRecords records{};
        records.store.context = &state;
        records.store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& live = *static_cast<PumpState*>(context);
            if (ref == 1) {
                return reinterpret_cast<uint8_t*>(&live.focus);
            }
            const auto& call = live.advance(ref);
            if (ref == k_desktop) {
                OA_CHECK(call.called == pump_messages_calls_route);
                return reinterpret_cast<uint8_t*>(&live.desk);
            }
            OA_CHECK(
                call.called == pump_messages_calls_peek || call.called == pump_messages_calls_pop
            );
            return reinterpret_cast<uint8_t*>(ref == k_input_a ? &live.input_a : &live.input_b);
        };
        records.store.reference_of = [](void* context, const void* ptr) -> oa_ref32 {
            OA_CHECK(ptr == &static_cast<PumpState*>(context)->focus);
            return 1;
        };
        ToolkitAccess(records.store, {}).set_focus(&state.desk, &state.focus);
        records.hooks.context = &state;
        records.hooks.dispatch = [](void* context, oa_ref32 ref, const WindowMessage* message) {
            const auto& live = *static_cast<PumpState*>(context);
            OA_CHECK(ref == 1);
            OA_CHECK(message->code == 6 && message->key == 1);
            OA_CHECK(message->x == 0 && message->y == 0 && message->buttons == 0);
            return static_cast<uint8_t>(live.current->result.offset) != 0;
        };
        TextHooks input{};
        input.context = &state;
        input.mouse_sample = [](void*, PointerSample*) { return 0; };
        input.pending_key = [](void* context) -> uint32_t {
            auto& live = *static_cast<PumpState*>(context);
            if (live.current->called == pump_messages_calls_pop) {
                return 1;
            }
            apply_changes(
                *live.ui,
                live.test->first_change,
                live.test->change_count,
                pump_messages_changes,
                pump_messages_ui
            );
            return static_cast<uint8_t>(live.current->result.offset) == 0 ? 0U : 1U;
        };
        input.take_key = [](void* context) -> uint32_t {
            auto& live = *static_cast<PumpState*>(context);
            OA_CHECK(live.current->called == pump_messages_calls_pop);
            ++live.taken;
            return 1;
        };
        input.display_sample = [](void* context, PointerSample* sample) {
            sample->generation =
                static_cast<int32_t>(static_cast<PumpState*>(context)->current->result.offset);
        };
        input.generation = [](void* context, const KingdomsInputHandler&) {
            return static_cast<int32_t>(static_cast<PumpState*>(context)->current->result.offset);
        };
        gui_pump_mouse_messages(ui, records, input);
        uint32_t pops = 0;
        for (uint32_t i = 0; i < test.call_count; ++i) {
            if (pump_messages_calls[test.first_call + i].called == pump_messages_calls_pop) {
                ++pops;
            }
        }
        OA_CHECK(state.taken == pops);
        OA_CHECK(state.next == test.call_count);
        OA_CHECK(std::memcmp(&ui, &expected, sizeof ui) == 0);
    }
}

// Reference cases, generated: set psvwqrntsj, 7 cases. Do not edit by hand.
enum DesktopClockBuffer : int8_t {
    desktop_clock_ui,
    desktop_clock_block,
    desktop_clock_pointer,
    desktop_clock_output
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopClockRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DesktopClockCase {
    const char* name{};
    DesktopClockRef self{};
    DesktopClockRef ui_desktop{};
    DesktopClockRef ui_cursor{};
    DesktopClockRef ui_graphics{};
    uint32_t ui_previous{};
    /// Index into desktop_clock_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_clock_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DesktopClockCase desktop_clock_cases[] = {
    {"same",
     {desktop_clock_ui, 0},
     {desktop_clock_block, 0},
     {desktop_clock_pointer, 0},
     {desktop_clock_output, 0},
     41u,
     0,
     0,
     0,
     3},
    {"one",
     {desktop_clock_ui, 0},
     {desktop_clock_block, 0},
     {desktop_clock_pointer, 0},
     {desktop_clock_output, 0},
     41u,
     0,
     1,
     3,
     5},
    {"four",
     {desktop_clock_ui, 0},
     {desktop_clock_block, 0},
     {desktop_clock_pointer, 0},
     {desktop_clock_output, 0},
     41u,
     1,
     1,
     8,
     11},
    {"five",
     {desktop_clock_ui, 0},
     {desktop_clock_block, 0},
     {desktop_clock_pointer, 0},
     {desktop_clock_output, 0},
     41u,
     2,
     1,
     19,
     13},
    {"six",
     {desktop_clock_ui, 0},
     {desktop_clock_block, 0},
     {desktop_clock_pointer, 0},
     {desktop_clock_output, 0},
     41u,
     3,
     1,
     32,
     13},
    {"backward",
     {desktop_clock_ui, 0},
     {desktop_clock_block, 0},
     {desktop_clock_pointer, 0},
     {desktop_clock_output, 0},
     41u,
     4,
     1,
     45,
     13},
    {"wrap",
     {desktop_clock_ui, 0},
     {desktop_clock_block, 0},
     {desktop_clock_pointer, 0},
     {desktop_clock_output, 0},
     4294967295u,
     5,
     4,
     58,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DesktopClockChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DesktopClockChange desktop_clock_changes[] = {
    {desktop_clock_ui, 52, 0x2a},
    {desktop_clock_ui, 52, 0x2d},
    {desktop_clock_ui, 52, 0x2e},
    {desktop_clock_ui, 52, 0x2f},
    {desktop_clock_ui, 52, 0x28},
    {desktop_clock_ui, 52, 0x01},
    {desktop_clock_ui, 53, 0x00},
    {desktop_clock_ui, 54, 0x00},
    {desktop_clock_ui, 55, 0x00},
};

enum DesktopClockCalled : uint8_t {
    desktop_clock_calls_clock,
    desktop_clock_calls_messages,
    desktop_clock_calls_pulse,
    desktop_clock_calls_cursor,
    desktop_clock_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopClockCall {
    DesktopClockCalled called{};
    uint8_t argument_count{};
    DesktopClockRef arguments[1]{};
    DesktopClockRef result{};
};

inline constexpr DesktopClockCall desktop_clock_calls[] = {
    {desktop_clock_calls_clock, 0, {}, {-1, 41}},
    {desktop_clock_calls_messages, 1, {{desktop_clock_ui, 0}}, {-1, 0}},
    {desktop_clock_calls_release, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_clock, 0, {}, {-1, 42}},
    {desktop_clock_calls_messages, 1, {{desktop_clock_ui, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_release, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_clock, 0, {}, {-1, 45}},
    {desktop_clock_calls_messages, 1, {{desktop_clock_ui, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_release, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_clock, 0, {}, {-1, 46}},
    {desktop_clock_calls_messages, 1, {{desktop_clock_ui, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_release, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_clock, 0, {}, {-1, 47}},
    {desktop_clock_calls_messages, 1, {{desktop_clock_ui, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_release, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_clock, 0, {}, {-1, 40}},
    {desktop_clock_calls_messages, 1, {{desktop_clock_ui, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_release, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_clock, 0, {}, {-1, 1}},
    {desktop_clock_calls_messages, 1, {{desktop_clock_ui, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_pulse, 1, {{desktop_clock_block, 0}}, {-1, 0}},
    {desktop_clock_calls_cursor, 1, {{desktop_clock_pointer, 0}}, {-1, 0}},
    {desktop_clock_calls_release, 1, {{desktop_clock_block, 0}}, {-1, 0}},
};
// End of reference cases psvwqrntsj.

/// A closed child stays in the pulse walk until the desktop releases it.
struct FrameState {
    KingdomsUi ui{};
    KingdomsUiBlock desktop{};
    KingdomsInputHandler input{};
    KingdomsWindow panel{};
    KingdomsWindow child{};
    oa_ref32 root_entry{20};
    oa_ref32 child_entry{21};
    DesktopRecords records{};
    uint32_t stamp{};
    uint32_t next{};
    uint32_t end{};
    uint32_t visited{};

    void observe(DesktopClockCalled kind, int8_t object) {
        OA_CHECK(next < end);
        if (next >= end)
            return;
        const auto& call = desktop_clock_calls[next++];
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == object);
        OA_CHECK(call.arguments[0].offset == 0);
        OA_CHECK(ui.closing_object == stamp);
    }
};

void check_desktop_clock() {
    for (const auto& test : desktop_clock_cases) {
        FrameState state{};
        state.next = test.first_call;
        state.end = test.first_call + test.call_count;
        const auto& sample = desktop_clock_calls[state.next++];
        OA_CHECK(sample.called == desktop_clock_calls_clock);
        OA_CHECK(sample.argument_count == 0);
        state.stamp = static_cast<uint32_t>(sample.result.offset);
        auto& ui = state.ui;
        ui.closing_object = test.ui_previous;
        ui.block = static_cast<oa_ref32>(test.ui_desktop.buffer);
        ui.cursor_handler = static_cast<oa_ref32>(test.ui_cursor.buffer);
        ui.graphics_handler = static_cast<oa_ref32>(test.ui_graphics.buffer);
        ui.input_handler = 10;
        KingdomsUi expected = ui;
        apply_changes(
            expected, test.first_change, test.change_count, desktop_clock_changes, desktop_clock_ui
        );
        state.desktop.begin = 40;
        state.desktop.end = 44;
        state.panel.children_begin = 48;
        state.panel.children_end = 52;
        state.child.close = 1;
        auto& records = state.records;
        records.desktop = ui.block;
        records.store.context = &state;
        records.store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& s = *static_cast<FrameState*>(context);
            if (ref == s.ui.block)
                return reinterpret_cast<uint8_t*>(&s.desktop);
            if (ref == s.ui.input_handler)
                return reinterpret_cast<uint8_t*>(&s.input);
            if (ref == 40)
                return reinterpret_cast<uint8_t*>(&s.root_entry);
            if (ref == 48)
                return reinterpret_cast<uint8_t*>(&s.child_entry);
            if (ref == s.root_entry)
                return reinterpret_cast<uint8_t*>(&s.panel);
            OA_CHECK(ref == s.child_entry);
            return reinterpret_cast<uint8_t*>(&s.child);
        };
        records.store.reference_of = [](void* context, const void* ptr) -> oa_ref32 {
            auto& s = *static_cast<FrameState*>(context);
            if (ptr == &s.panel)
                return s.root_entry;
            OA_CHECK(ptr == &s.child);
            return s.child_entry;
        };
        records.hooks.context = &state;
        records.hooks.pulse_tree = [](void* context, oa_ref32 window) {
            auto& s = *static_cast<FrameState*>(context);
            OA_CHECK(window == s.root_entry);
            s.observe(desktop_clock_calls_pulse, desktop_clock_block);
            const ToolkitAccess access(s.records.store, s.records.hooks, s.ui.block);
            toolkit_ops::window_pulse_tree(&s.panel, access);
        };
        records.hooks.pulse = [](void* context, oa_ref32 window) {
            auto& s = *static_cast<FrameState*>(context);
            OA_CHECK(window == (s.visited == 0 ? s.root_entry : s.child_entry));
            ++s.visited;
        };
        records.hooks.destroy_window = [](void* context, oa_ref32 window) {
            auto& s = *static_cast<FrameState*>(context);
            OA_CHECK(window == s.child_entry);
            s.observe(desktop_clock_calls_release, desktop_clock_block);
            const ToolkitAccess access(s.records.store, s.records.hooks, s.ui.block);
            access.remove_child_at(&s.panel, 0);
        };
        TextHooks input{};
        input.context = &state;
        input.mouse_sample = [](void* context, PointerSample*) {
            auto& s = *static_cast<FrameState*>(context);
            s.observe(desktop_clock_calls_messages, desktop_clock_ui);
            return 0;
        };
        input.pending_key = [](void*) -> uint32_t { return 0; };
        input.display_sample = [](void*, PointerSample* point) { point->generation = 1; };
        input.generation = [](void*, const KingdomsInputHandler&) { return 1; };
        FrameCursor cursor{};
        cursor.context = &state;
        cursor.step = [](void* context, oa_ref32 handler) {
            auto& s = *static_cast<FrameState*>(context);
            OA_CHECK(handler == desktop_clock_pointer);
            OA_CHECK(s.visited == 2);
            s.visited = 0;
            s.observe(desktop_clock_calls_cursor, desktop_clock_pointer);
        };
        gui_pump_frame(ui, state.stamp, records, input, cursor);
        OA_CHECK(state.next == state.end);
        OA_CHECK(state.visited == 0);
        OA_CHECK(state.panel.children_end == state.panel.children_begin);
        OA_CHECK(std::memcmp(&ui, &expected, sizeof ui) == 0);
    }
}

struct ClickState {
    const char* label{};
    KingdomsWindow* found{};
    const SendLeftClickCase* test{};
    uint32_t next{};
    WindowMessage* message{};
};

void check_click() {
    for (const auto& test : send_left_click_cases) {
        char label[8] = {};
        KingdomsWindow found{};
        found.left = test.found_left;
        found.top = test.found_top;
        ClickState state{label, &found, &test};
        LeftClickHooks hooks{&state};
        hooks.find_named = [](void* context, const char* name, int32_t kind) {
            auto& current = *static_cast<ClickState*>(context);
            const auto& call = send_left_click_calls[current.test->first_call + current.next];
            ++current.next;
            OA_CHECK(call.called == send_left_click_calls_find);
            OA_CHECK(call.argument_count == 2);
            OA_CHECK(name == current.label);
            OA_CHECK(kind == 0);
            OA_CHECK(call.arguments[0].buffer == send_left_click_label);
            OA_CHECK(call.arguments[1].buffer == -1);
            OA_CHECK(call.arguments[1].offset == 0);
            if (call.result.buffer < 0) {
                OA_CHECK(call.result.offset == 0);
                return static_cast<KingdomsWindow*>(nullptr);
            }
            OA_CHECK(call.result.buffer == send_left_click_found);
            OA_CHECK(call.result.offset == 0);
            return current.found;
        };
        hooks.left_down = [](void* context, KingdomsWindow& window, WindowMessage& message) {
            auto& current = *static_cast<ClickState*>(context);
            const auto& call = send_left_click_calls[current.test->first_call + current.next];
            ++current.next;
            OA_CHECK(call.called == send_left_click_calls_left_down);
            OA_CHECK(&window == current.found);
            OA_CHECK(current.message == nullptr);
            current.message = &message;
            OA_CHECK(message.code == 0x201);
            OA_CHECK(message.key == 0);
            OA_CHECK(message.x == current.test->found_left);
            OA_CHECK(message.y == current.test->found_top);
        };
        hooks.left_up = [](void* context, KingdomsWindow& window, WindowMessage& message) {
            auto& current = *static_cast<ClickState*>(context);
            const auto& call = send_left_click_calls[current.test->first_call + current.next];
            ++current.next;
            OA_CHECK(call.called == send_left_click_calls_left_up);
            OA_CHECK(&window == current.found);
            OA_CHECK(&message == current.message);
            OA_CHECK(message.code == 0x202);
            OA_CHECK(message.key == 0);
            OA_CHECK(message.x == current.test->found_left);
            OA_CHECK(message.y == current.test->found_top);
        };
        gui_send_left_click(label, hooks);
        OA_CHECK(state.next == test.call_count);
    }
}

/// Child-vector addresses. The base is a multiple of 256 so a recorded low
/// byte is the offset of that slot.
constexpr uint32_t k_slot_base = 0x1000;

struct HitState {
    KingdomsWindow* window{};
    KingdomsWindow* child_a{};
    KingdomsWindow* child_b{};
    KingdomsWindow* child_c{};
    const HitTestChildrenCase* test{};
    uint32_t next{};
    uint32_t slots[4]{};
};

uint32_t hit_address(HitTestChildrenRef ref) {
    if (ref.buffer < 0) {
        return static_cast<uint32_t>(ref.offset);
    }
    OA_CHECK(ref.buffer == hit_test_children_slots);
    return k_slot_base + static_cast<uint32_t>(ref.offset);
}

uint32_t child_identity(HitTestChildrenRef ref) {
    if (ref.buffer < 0) {
        OA_CHECK(ref.offset == 0);
        return 0;
    }
    return static_cast<uint32_t>(ref.buffer);
}

KingdomsWindow* hit_object(HitState& state, int8_t buffer) {
    switch (buffer) {
    case hit_test_children_window:
        return state.window;
    case hit_test_children_child_a:
        return state.child_a;
    case hit_test_children_child_b:
        return state.child_b;
    case hit_test_children_child_c:
        return state.child_c;
    default:
        OA_CHECK(false);
        return nullptr;
    }
}

const HitTestChildrenCall& hit_call(HitState& state, HitTestChildrenCalled kind) {
    OA_CHECK(state.next < state.test->call_count);
    const auto& call = hit_test_children_calls[state.test->first_call + state.next];
    ++state.next;
    OA_CHECK(call.called == kind);
    return call;
}

void check_plain(HitTestChildrenRef ref, uint32_t value) {
    OA_CHECK(ref.buffer == -1);
    OA_CHECK(static_cast<uint32_t>(ref.offset) == value);
}

void check_hit() {
    OA_CHECK((k_slot_base & 0xffU) == 0);
    for (const auto& test : hit_test_children_cases) {
        KingdomsWindow window{};
        KingdomsWindow child_a{};
        KingdomsWindow child_b{};
        KingdomsWindow child_c{};
        HitState state{&window, &child_a, &child_b, &child_c, &test};
        const auto& shown = hit_call(state, hit_test_children_calls_is_shown);
        OA_CHECK(shown.argument_count == 1);
        OA_CHECK(shown.arguments[0].buffer == hit_test_children_window);
        OA_CHECK(shown.result.buffer == -1);
        KingdomsWindow parent{};
        parent.enabled = static_cast<uint8_t>(shown.result.offset);
        window.enabled = 1;
        window.parent = 1;
        window.children_begin = hit_address(test.window_children_begin);
        window.children_end = hit_address(test.window_children_end);
        KingdomsWindow expected = window;
        apply_changes(
            expected,
            test.first_change,
            test.change_count,
            hit_test_children_changes,
            hit_test_children_window
        );
        if (test.change_count != 0) {
            OA_CHECK(expected.children_end == k_slot_base + 4);
        }
        state.slots[0] = child_identity(test.slots_s0);
        state.slots[1] = child_identity(test.slots_s1);
        state.slots[2] = child_identity(test.slots_s2);
        HitTestHooks hooks{&state};
        hooks.records.context = &parent;
        hooks.records.bytes = [](void* context, oa_ref32 reference) {
            OA_CHECK(reference == 1);
            return static_cast<uint8_t*>(context);
        };
        hooks.contains = [](void* context, const KingdomsWindow& window, int32_t x, int32_t y) {
            auto& current = *static_cast<HitState*>(context);
            OA_CHECK(&window == current.window);
            const auto& call = hit_call(current, hit_test_children_calls_contains);
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(call.arguments[0].buffer == hit_test_children_window);
            check_plain(call.arguments[1], static_cast<uint32_t>(x));
            check_plain(call.arguments[2], static_cast<uint32_t>(y));
            OA_CHECK(call.result.buffer == -1);
            return static_cast<uint32_t>(call.result.offset);
        };
        hooks.load_child = [](void* context, uint32_t address) {
            auto& current = *static_cast<HitState*>(context);
            if (address < k_slot_base || address >= k_slot_base + sizeof current.slots) {
                OA_CHECK(false);
                std::abort();
            }
            const uint32_t index = (address - k_slot_base) / 4;
            OA_CHECK(address == k_slot_base + index * 4);
            return current.slots[index];
        };
        hooks.child_at = [](void* context, uint32_t child, int32_t x, int32_t y) {
            auto& current = *static_cast<HitState*>(context);
            const auto& call = hit_call(current, hit_test_children_calls_child_at);
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(child == static_cast<uint32_t>(call.arguments[0].buffer));
            check_plain(call.arguments[1], static_cast<uint32_t>(x));
            check_plain(call.arguments[2], static_cast<uint32_t>(y));
            apply_changes(
                *current.window,
                current.test->first_change,
                current.test->change_count,
                hit_test_children_changes,
                hit_test_children_window
            );
            if (call.result.buffer < 0) {
                OA_CHECK(call.result.offset == 0);
                return static_cast<KingdomsWindow*>(nullptr);
            }
            return hit_object(current, call.result.buffer);
        };
        KingdomsWindow* hit = gui_hit_test_children(window, test.x, test.y, hooks);
        KingdomsWindow* wanted = nullptr;
        if (test.result.buffer < 0) {
            OA_CHECK(test.result.offset == 0);
        } else {
            wanted = hit_object(state, test.result.buffer);
        }
        OA_CHECK(hit == wanted);
        OA_CHECK(state.next == test.call_count);
        OA_CHECK(std::memcmp(&window, &expected, sizeof window) == 0);
    }
}

/// References for focus cases name the window buffers and a separate child vector.
struct FocusState {
    KingdomsWindow windows[cycle_child_parent + 1]{};
    oa_ref32 slots[3]{};
    uint32_t next{};
    uint32_t end{};

    static oa_ref32 identity(CycleChildRef ref) {
        if (ref.buffer < 0) {
            OA_CHECK(ref.offset == 0);
            return 0;
        }
        if (ref.buffer == cycle_child_slots) {
            return k_slot_base + static_cast<oa_ref32>(ref.offset);
        }
        OA_CHECK(ref.offset == 0);
        return static_cast<oa_ref32>(ref.buffer) + 1;
    }

    KingdomsWindow* window(CycleChildRef ref) {
        return ref.buffer < 0 ? nullptr : &windows[ref.buffer];
    }
};

void check_focus() {
    for (const auto& test : cycle_child_cases) {
        FocusState state{};
        state.next = test.first_call;
        state.end = test.first_call + test.call_count;
        auto& dialog = state.windows[cycle_child_dialog];
        dialog.enabled = test.dialog_shown;
        dialog.parent = FocusState::identity(test.dialog_parent);
        dialog.children_begin = FocusState::identity(test.dialog_begin);
        dialog.children_end = FocusState::identity(test.dialog_end);
        state.slots[0] = FocusState::identity(test.slots_a);
        state.slots[1] = FocusState::identity(test.slots_b);
        state.slots[2] = FocusState::identity(test.slots_c);
        state.windows[cycle_child_first].enabled = test.first_shown;
        state.windows[cycle_child_second].enabled = test.second_shown;
        state.windows[cycle_child_third].enabled = test.third_shown;
        state.windows[cycle_child_parent].enabled = test.parent_shown;
        const FocusState before = state;
        DesktopRecords records{};
        records.store.context = &state;
        records.store.bytes = [](void* context, oa_ref32 reference) -> uint8_t* {
            auto& current = *static_cast<FocusState*>(context);
            if (reference >= k_slot_base && reference < k_slot_base + sizeof current.slots) {
                return reinterpret_cast<uint8_t*>(current.slots) + (reference - k_slot_base);
            }
            if (reference == 0 || reference > cycle_child_parent + 1) {
                OA_CHECK(false);
                return nullptr;
            }
            return reinterpret_cast<uint8_t*>(&current.windows[reference - 1]);
        };
        records.store.reference_of = [](void* context, const void* record) -> oa_ref32 {
            auto& current = *static_cast<FocusState*>(context);
            for (oa_ref32 i = 0; i <= cycle_child_parent; ++i) {
                if (&current.windows[i] == record) {
                    return i + 1;
                }
            }
            OA_CHECK(false);
            return 0;
        };
        records.hooks.context = &state;
        records.hooks.focus_target =
            [](void* context, oa_ref32 target, oa_ref32 from, bool backwards) -> oa_ref32 {
            auto& current = *static_cast<FocusState*>(context);
            if (current.next >= current.end) {
                OA_CHECK(false);
                return 0;
            }
            const auto& call = cycle_child_calls[current.next++];
            OA_CHECK(call.called == cycle_child_calls_target);
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(target == FocusState::identity(call.arguments[0]));
            OA_CHECK(from == FocusState::identity(call.arguments[1]));
            OA_CHECK(call.arguments[2].buffer == -1);
            OA_CHECK(call.arguments[2].offset == static_cast<int64_t>(backwards));
            return FocusState::identity(call.result);
        };
        auto* result = gui_cycle_child_control(
            dialog, state.window(test.from_window), test.backwards != 0, records
        );
        OA_CHECK(result == state.window(test.result));
        OA_CHECK(state.next == state.end);
        OA_CHECK(std::memcmp(state.windows, before.windows, sizeof state.windows) == 0);
        OA_CHECK(std::memcmp(state.slots, before.slots, sizeof state.slots) == 0);
    }
}

template <class Case, std::size_t N, class Call, class Called, class Press>
void check_presses(
    const Case (&cases)[N], const Call* calls, Called contains, Called beep, Press press
) {
    struct PressState {
        KingdomsWindow window{};
        const Call* next{};
        const Call* end{};
        Called contains{};
        Called beep{};
    };

    for (const auto& test : cases) {
        const Call* first = calls + test.first_call;
        PressState state{{}, first, first + test.call_count, contains, beep};
        const KingdomsWindow before = state.window;
        WindowMessage message{
            test.message_code,
            test.message_key,
            test.message_x,
            test.message_y,
            test.message_buttons
        };
        const WindowMessage original = message;
        DesktopRecords records{};
        records.store.context = &state;
        records.store.reference_of = [](void* context, const void* record) -> oa_ref32 {
            auto& current = *static_cast<PressState*>(context);
            OA_CHECK(record == &current.window);
            return 1;
        };
        records.hooks.context = &state;
        records.hooks.contains = [](void* context, oa_ref32 window, int32_t x, int32_t y) {
            auto& current = *static_cast<PressState*>(context);
            if (current.next == current.end) {
                OA_CHECK(false);
                return false;
            }
            const auto& call = *current.next++;
            OA_CHECK(call.called == current.contains);
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(window == 1);
            OA_CHECK(call.arguments[0].buffer == 0);
            OA_CHECK(call.arguments[0].offset == 0);
            OA_CHECK(call.arguments[1].buffer == -1);
            OA_CHECK(call.arguments[1].offset == static_cast<uint32_t>(x));
            OA_CHECK(call.arguments[2].buffer == -1);
            OA_CHECK(call.arguments[2].offset == static_cast<uint32_t>(y));
            OA_CHECK(call.result.buffer == -1);
            return static_cast<uint8_t>(call.result.offset) != 0;
        };
        records.hooks.beep = [](void* context) {
            auto& current = *static_cast<PressState*>(context);
            if (current.next == current.end) {
                OA_CHECK(false);
                return;
            }
            const auto& call = *current.next++;
            OA_CHECK(call.called == current.beep);
            OA_CHECK(call.argument_count == 0);
        };
        // Only the result byte describes whether the press was handled.
        OA_CHECK(
            static_cast<uint32_t>(press(state.window, message, records)) == (test.result & 0xffU)
        );
        OA_CHECK(state.next == state.end);
        OA_CHECK(std::memcmp(&before, &state.window, sizeof before) == 0);
        OA_CHECK(std::memcmp(&original, &message, sizeof original) == 0);
    }
}

#ifndef _WIN32
void expect_unset_contains_hook() {
    int pipe_fds[2] = {};
    OA_CHECK(pipe(pipe_fds) == 0);
    const pid_t child = fork();
    if (child == 0) {
        close(pipe_fds[0]);
        dup2(pipe_fds[1], STDERR_FILENO);
        KingdomsWindow window{};
        window.enabled = 1;
        (void)gui_hit_test_children(window, 0, 0, {});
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
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, "not implemented: window contains point\n") == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

void check_dialog() {
    OA_CHECK(oa::kingdoms::ui::gui::not_implemented_dialog().empty());
    check_close();
    check_frame();
    check_focus();
    check_presses(
        dialog_left_cases,
        dialog_left_calls,
        dialog_left_calls_contains,
        dialog_left_calls_beep,
        Dialog::left_down
    );
    check_presses(
        dialog_right_cases,
        dialog_right_calls,
        dialog_right_calls_contains,
        dialog_right_calls_beep,
        Dialog::right_down
    );
    check_presses(
        dialog_middle_cases,
        dialog_middle_calls,
        dialog_middle_calls_contains,
        dialog_middle_calls_beep,
        Dialog::middle_down
    );

    check_pump();
    check_desktop_clock();
    check_click();
    check_hit();
#ifndef _WIN32
    expect_unset_contains_hook();
#endif
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reference inputs, state changes and service calls for the standard controls.
#pragma once
#include <cstdint>

namespace control_cases {

// Reference cases, generated: set qtvsykmypz, 1 case. Do not edit by hand.
enum ButtonCreateBuffer : int8_t { button_create_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonCreateCase {
    ButtonCreateRef self{};
    ButtonCreateRef result{};
    /// Index into button_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonCreateCase button_create_cases[] = {
    {{button_create_widget, 0}, {button_create_widget, 0}, 0, 3, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonCreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ButtonCreateChange button_create_changes[] = {
    {button_create_widget, 0, 0x20},
    {button_create_widget, 1, 0x4f},
    {button_create_widget, 2, 0x5f},
};

enum ButtonCreateCalled : uint8_t {
    button_create_calls_base,
    button_create_calls_count,
    button_create_calls_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonCreateCall {
    ButtonCreateCalled called{};
    uint8_t argument_count{};
    ButtonCreateRef arguments[2]{};
    ButtonCreateRef result{};
};

inline constexpr ButtonCreateCall button_create_calls[] = {
    {button_create_calls_base, 1, {{button_create_widget, 0}}, {button_create_widget, 0}},
    {button_create_calls_count, 2, {{button_create_widget, 0}, {-1, 3}}, {-1, 0}},
    {button_create_calls_state, 2, {{button_create_widget, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases qtvsykmypz.

// Reference cases, generated: set wjnsywtpty, 4 cases. Do not edit by hand.
enum ButtonIsClassBuffer : int8_t { button_is_class_widget, button_is_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonIsClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonIsClassCase {
    const char* name{};
    ButtonIsClassRef self{};
    ButtonIsClassRef text{};
    uint8_t result{};
};

inline constexpr ButtonIsClassCase button_is_class_cases[] = {
    {"Button", {button_is_class_widget, 0}, {button_is_class_word, 0}, 1u},
    {"button", {button_is_class_widget, 0}, {button_is_class_word, 0}, 0u},
    {"ButtonX", {button_is_class_widget, 0}, {button_is_class_word, 0}, 0u},
    {"null", {button_is_class_widget, 0}, {-1, 0}, 0u},
};
// End of reference cases wjnsywtpty.

// Reference cases, generated: set vpvnnpjwqy, 12 cases. Do not edit by hand.
enum ButtonKeyDownBuffer : int8_t {
    button_key_down_widget,
    button_key_down_message,
    button_key_down_desk,
    button_key_down_owner,
    button_key_down_sibling,
    button_key_down_list,
    button_key_down_table,
    button_key_down_sounds,
    button_key_down_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonKeyDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonKeyDownCase {
    ButtonKeyDownRef self{};
    ButtonKeyDownRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    ButtonKeyDownRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    ButtonKeyDownRef desk_capture{};
    ButtonKeyDownRef desktop{};
    uint8_t result{};
    /// Index into button_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonKeyDownCase button_key_down_cases[] = {
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     0,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     13,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     0u,
     0,
     1},
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     1,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     13,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     1u,
     1,
     2},
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     2,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     13,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     1u,
     3,
     2},
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     3,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     13,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     1u,
     5,
     2},
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     4,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     13,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     1u,
     7,
     2},
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     2,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     32,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     1u,
     9,
     2},
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     2,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     406,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     1u,
     11,
     1},
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     2,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     407,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     1u,
     12,
     1},
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     2,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     33,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     1u,
     13,
     1},
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     3,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     12,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     0u,
     14,
     1},
    {{button_key_down_widget, 0},
     {button_key_down_message, 0},
     2,
     5,
     3,
     {button_key_down_owner, 0},
     7,
     13,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     1u,
     15,
     2},
    {{button_key_down_widget, 0},
     {-1, 0},
     3,
     5,
     3,
     {button_key_down_owner, 0},
     6,
     13,
     1u,
     {button_key_down_widget, 0},
     {button_key_down_desk, 0},
     0u,
     17,
     0},
};

enum ButtonKeyDownCalled : uint8_t {
    button_key_down_calls_hit,
    button_key_down_calls_notice,
    button_key_down_calls_sound,
    button_key_down_calls_cursor,
    button_key_down_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonKeyDownCall {
    ButtonKeyDownCalled called{};
    uint8_t argument_count{};
    ButtonKeyDownRef arguments[2]{};
    ButtonKeyDownRef result{};
};

inline constexpr ButtonKeyDownCall button_key_down_calls[] = {
    {button_key_down_calls_forward,
     2,
     {{button_key_down_owner, 0}, {button_key_down_message, 0}},
     {-1, 0}},
    {button_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {button_key_down_calls_notice, 2, {{button_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {button_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {button_key_down_calls_notice, 2, {{button_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {button_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {button_key_down_calls_notice, 2, {{button_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {button_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {button_key_down_calls_notice, 2, {{button_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {button_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {button_key_down_calls_notice, 2, {{button_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {button_key_down_calls_forward,
     2,
     {{button_key_down_owner, 0}, {button_key_down_message, 0}},
     {-1, 1}},
    {button_key_down_calls_forward,
     2,
     {{button_key_down_owner, 0}, {button_key_down_message, 0}},
     {-1, 1}},
    {button_key_down_calls_forward,
     2,
     {{button_key_down_owner, 0}, {button_key_down_message, 0}},
     {-1, 1}},
    {button_key_down_calls_forward,
     2,
     {{button_key_down_owner, 0}, {button_key_down_message, 0}},
     {-1, 0}},
    {button_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {button_key_down_calls_notice, 2, {{button_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases vpvnnpjwqy.

// Reference cases, generated: set yjrgmqpkjn, 6 cases. Do not edit by hand.
enum ButtonLeftDownBuffer : int8_t {
    button_left_down_widget,
    button_left_down_message,
    button_left_down_desk,
    button_left_down_owner,
    button_left_down_sibling,
    button_left_down_list,
    button_left_down_table,
    button_left_down_sounds,
    button_left_down_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonLeftDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonLeftDownCase {
    ButtonLeftDownRef self{};
    ButtonLeftDownRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    ButtonLeftDownRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    ButtonLeftDownRef desk_capture{};
    ButtonLeftDownRef desktop{};
    uint8_t result{};
    /// Index into button_left_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_left_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonLeftDownCase button_left_down_cases[] = {
    {{button_left_down_widget, 0},
     {button_left_down_message, 0},
     0,
     5,
     3,
     {button_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {button_left_down_desk, 0},
     1u,
     0,
     0,
     0,
     1},
    {{button_left_down_widget, 0},
     {button_left_down_message, 0},
     1,
     5,
     3,
     {button_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {button_left_down_desk, 0},
     1u,
     0,
     0,
     1,
     0},
    {{button_left_down_widget, 0},
     {button_left_down_message, 0},
     2,
     5,
     3,
     {button_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {button_left_down_desk, 0},
     1u,
     0,
     3,
     1,
     1},
    {{button_left_down_widget, 0},
     {button_left_down_message, 0},
     3,
     5,
     3,
     {button_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {button_left_down_desk, 0},
     1u,
     3,
     3,
     2,
     1},
    {{button_left_down_widget, 0},
     {button_left_down_message, 0},
     4,
     5,
     3,
     {button_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {button_left_down_desk, 0},
     1u,
     6,
     3,
     3,
     1},
    {{button_left_down_widget, 0},
     {button_left_down_message, 0},
     0,
     0,
     3,
     {button_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {button_left_down_desk, 0},
     1u,
     9,
     0,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonLeftDownChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ButtonLeftDownChange button_left_down_changes[] = {
    {button_left_down_widget, 60, 0x01},
    {button_left_down_desk, 21, 0x10},
    {button_left_down_desk, 23, 0x38},
    {button_left_down_widget, 60, 0x01},
    {button_left_down_desk, 21, 0x10},
    {button_left_down_desk, 23, 0x38},
    {button_left_down_widget, 60, 0x01},
    {button_left_down_desk, 21, 0x10},
    {button_left_down_desk, 23, 0x38},
};

enum ButtonLeftDownCalled : uint8_t {
    button_left_down_calls_hit,
    button_left_down_calls_notice,
    button_left_down_calls_sound,
    button_left_down_calls_cursor,
    button_left_down_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonLeftDownCall {
    ButtonLeftDownCalled called{};
    uint8_t argument_count{};
    ButtonLeftDownRef arguments[1]{};
    ButtonLeftDownRef result{};
};

inline constexpr ButtonLeftDownCall button_left_down_calls[] = {
    {button_left_down_calls_sound, 1, {{-1, 70}}, {-1, 0}},
    {button_left_down_calls_sound, 1, {{-1, 71}}, {-1, 0}},
    {button_left_down_calls_sound, 1, {{-1, 71}}, {-1, 0}},
    {button_left_down_calls_sound, 1, {{-1, 71}}, {-1, 0}},
    {button_left_down_calls_sound, 1, {{-1, 70}}, {-1, 0}},
};
// End of reference cases yjrgmqpkjn.

// Reference cases, generated: set tgvwqgkjrt, 16 cases. Do not edit by hand.
enum ButtonMouseMoveBuffer : int8_t {
    button_mouse_move_widget,
    button_mouse_move_message,
    button_mouse_move_desk,
    button_mouse_move_owner,
    button_mouse_move_sibling,
    button_mouse_move_list,
    button_mouse_move_table,
    button_mouse_move_sounds,
    button_mouse_move_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonMouseMoveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonMouseMoveCase {
    ButtonMouseMoveRef self{};
    ButtonMouseMoveRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    ButtonMouseMoveRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    ButtonMouseMoveRef desk_capture{};
    ButtonMouseMoveRef desktop{};
    uint8_t result{};
    /// Index into button_mouse_move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_mouse_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonMouseMoveCase button_mouse_move_cases[] = {
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     0,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     0,
     2,
     0,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     0,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     2,
     2,
     2,
     1},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     1,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     4,
     0,
     3,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     1,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     4,
     1,
     5,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     2,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     5,
     1,
     7,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     2,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     6,
     0,
     9,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     3,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     6,
     1,
     11,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     3,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     7,
     1,
     13,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     4,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     8,
     1,
     15,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     4,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     9,
     1,
     17,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     3,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {button_mouse_move_desk, 0},
     1u,
     10,
     0,
     19,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     3,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {button_mouse_move_desk, 0},
     1u,
     10,
     0,
     21,
     1},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     3,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     4u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     10,
     0,
     22,
     1},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     4,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     16u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     10,
     1,
     23,
     2},
    {{button_mouse_move_widget, 0},
     {button_mouse_move_message, 0},
     3,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     2u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     1u,
     11,
     1,
     25,
     2},
    {{button_mouse_move_widget, 0},
     {-1, 0},
     4,
     5,
     3,
     {button_mouse_move_owner, 0},
     6,
     13,
     1u,
     {button_mouse_move_widget, 0},
     {button_mouse_move_desk, 0},
     0u,
     12,
     0,
     27,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonMouseMoveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ButtonMouseMoveChange button_mouse_move_changes[] = {
    {button_mouse_move_desk, 21, 0x00},
    {button_mouse_move_desk, 23, 0x00},
    {button_mouse_move_desk, 21, 0x00},
    {button_mouse_move_desk, 23, 0x00},
    {button_mouse_move_widget, 60, 0x02},
    {button_mouse_move_widget, 60, 0x01},
    {button_mouse_move_widget, 60, 0x01},
    {button_mouse_move_widget, 60, 0x02},
    {button_mouse_move_widget, 60, 0x01},
    {button_mouse_move_widget, 60, 0x02},
    {button_mouse_move_widget, 60, 0x01},
    {button_mouse_move_widget, 60, 0x01},
};

enum ButtonMouseMoveCalled : uint8_t {
    button_mouse_move_calls_hit,
    button_mouse_move_calls_notice,
    button_mouse_move_calls_sound,
    button_mouse_move_calls_cursor,
    button_mouse_move_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonMouseMoveCall {
    ButtonMouseMoveCalled called{};
    uint8_t argument_count{};
    ButtonMouseMoveRef arguments[3]{};
    ButtonMouseMoveRef result{};
};

inline constexpr ButtonMouseMoveCall button_mouse_move_calls[] = {
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {button_mouse_move_calls_hit, 3, {{button_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {button_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
};
// End of reference cases tgvwqgkjrt.

// Reference cases, generated: set ngwyznkjjm, 2 cases. Do not edit by hand.
enum ButtonSetCaptionBuffer : int8_t { button_set_caption_widget, button_set_caption_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonSetCaptionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonSetCaptionCase {
    ButtonSetCaptionRef self{};
    ButtonSetCaptionRef text{};
    int32_t style{};
    /// Index into button_set_caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonSetCaptionCase button_set_caption_cases[] = {
    {{button_set_caption_widget, 0}, {button_set_caption_word, 0}, 37, 0, 2},
    {{button_set_caption_widget, 0}, {-1, 0}, 37, 2, 2},
};

enum ButtonSetCaptionCalled : uint8_t { button_set_caption_calls_caption };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonSetCaptionCall {
    ButtonSetCaptionCalled called{};
    uint8_t argument_count{};
    ButtonSetCaptionRef arguments[4]{};
    ButtonSetCaptionRef result{};
};

inline constexpr ButtonSetCaptionCall button_set_caption_calls[] = {
    {button_set_caption_calls_caption,
     4,
     {{button_set_caption_widget, 0}, {-1, 2}, {button_set_caption_word, 0}, {-1, 37}},
     {-1, 0}},
    {button_set_caption_calls_caption,
     4,
     {{button_set_caption_widget, 0}, {-1, 1}, {button_set_caption_word, 0}, {-1, 37}},
     {-1, 0}},
    {button_set_caption_calls_caption,
     4,
     {{button_set_caption_widget, 0}, {-1, 2}, {-1, 0}, {-1, 37}},
     {-1, 0}},
    {button_set_caption_calls_caption,
     4,
     {{button_set_caption_widget, 0}, {-1, 1}, {-1, 0}, {-1, 37}},
     {-1, 0}},
};
// End of reference cases ngwyznkjjm.

// Reference cases, generated: set ytkpxmgvrh, 6 cases. Do not edit by hand.
enum ButtonStateIndexBuffer : int8_t { button_state_index_widget, button_state_index_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonStateIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonStateIndexCase {
    const char* name{};
    ButtonStateIndexRef self{};
    ButtonStateIndexRef text{};
    int32_t widget_count{};
    int32_t result{};
};

inline constexpr ButtonStateIndexCase button_state_index_cases[] = {
    {"Disabled", {button_state_index_widget, 0}, {button_state_index_word, 0}, 3, 0},
    {"Pressed", {button_state_index_widget, 0}, {button_state_index_word, 0}, 3, 1},
    {"Unpressed", {button_state_index_widget, 0}, {button_state_index_word, 0}, 3, 2},
    {"disabled", {button_state_index_widget, 0}, {button_state_index_word, 0}, 3, -1},
    {"null", {button_state_index_widget, 0}, {-1, 0}, 3, -1},
    {"Unpressed", {button_state_index_widget, 0}, {button_state_index_word, 0}, 2, -1},
};
// End of reference cases ytkpxmgvrh.

// Reference cases, generated: set zynnprhyxz, 6 cases. Do not edit by hand.
enum ButtonStateNameBuffer : int8_t { button_state_name_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonStateNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonStateNameCase {
    ButtonStateNameRef self{};
    int32_t index{};
    int32_t widget_count{};
    ButtonStateNameRef result{};
};

inline constexpr ButtonStateNameCase button_state_name_cases[] = {
    {{button_state_name_widget, 0}, -1, 3, {-1, 0}},
    {{button_state_name_widget, 0}, 0, 3, {-3, 0}},
    {{button_state_name_widget, 0}, 1, 3, {-3, 0}},
    {{button_state_name_widget, 0}, 2, 3, {-3, 0}},
    {{button_state_name_widget, 0}, 3, 3, {-1, 0}},
    {{button_state_name_widget, 0}, 2, 2, {-1, 0}},
};
// End of reference cases zynnprhyxz.

// Reference cases, generated: set zxryyttrxx, 1 case. Do not edit by hand.
enum CheckBoxCreateBuffer : int8_t { check_box_create_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxCreateCase {
    CheckBoxCreateRef self{};
    CheckBoxCreateRef result{};
    /// Index into check_box_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxCreateCase check_box_create_cases[] = {
    {{check_box_create_widget, 0}, {check_box_create_widget, 0}, 0, 7, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CheckBoxCreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CheckBoxCreateChange check_box_create_changes[] = {
    {check_box_create_widget, 0, 0x3c},
    {check_box_create_widget, 1, 0x4c},
    {check_box_create_widget, 2, 0x5f},
    {check_box_create_widget, 121, 0x06},
    {check_box_create_widget, 122, 0x00},
    {check_box_create_widget, 123, 0x00},
    {check_box_create_widget, 124, 0x00},
};

enum CheckBoxCreateCalled : uint8_t {
    check_box_create_calls_base,
    check_box_create_calls_count,
    check_box_create_calls_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxCreateCall {
    CheckBoxCreateCalled called{};
    uint8_t argument_count{};
    CheckBoxCreateRef arguments[2]{};
    CheckBoxCreateRef result{};
};

inline constexpr CheckBoxCreateCall check_box_create_calls[] = {
    {check_box_create_calls_base, 1, {{check_box_create_widget, 0}}, {check_box_create_widget, 0}},
    {check_box_create_calls_count, 2, {{check_box_create_widget, 0}, {-1, 5}}, {-1, 0}},
    {check_box_create_calls_state, 2, {{check_box_create_widget, 0}, {-1, 3}}, {-1, 0}},
};
// End of reference cases zxryyttrxx.

// Reference cases, generated: set shrvytmkys, 4 cases. Do not edit by hand.
enum CheckBoxIsClassBuffer : int8_t { check_box_is_class_widget, check_box_is_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxIsClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxIsClassCase {
    const char* name{};
    CheckBoxIsClassRef self{};
    CheckBoxIsClassRef text{};
    uint8_t result{};
};

inline constexpr CheckBoxIsClassCase check_box_is_class_cases[] = {
    {"CheckBox", {check_box_is_class_widget, 0}, {check_box_is_class_word, 0}, 1u},
    {"checkbox", {check_box_is_class_widget, 0}, {check_box_is_class_word, 0}, 0u},
    {"CheckBoxX", {check_box_is_class_widget, 0}, {check_box_is_class_word, 0}, 0u},
    {"null", {check_box_is_class_widget, 0}, {-1, 0}, 0u},
};
// End of reference cases shrvytmkys.

// Reference cases, generated: set tzqrzgppyv, 12 cases. Do not edit by hand.
enum CheckBoxKeyDownBuffer : int8_t {
    check_box_key_down_widget,
    check_box_key_down_message,
    check_box_key_down_desk,
    check_box_key_down_owner,
    check_box_key_down_sibling,
    check_box_key_down_list,
    check_box_key_down_table,
    check_box_key_down_sounds,
    check_box_key_down_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxKeyDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxKeyDownCase {
    CheckBoxKeyDownRef self{};
    CheckBoxKeyDownRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    CheckBoxKeyDownRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    CheckBoxKeyDownRef desk_capture{};
    CheckBoxKeyDownRef desktop{};
    uint8_t result{};
    /// Index into check_box_key_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxKeyDownCase check_box_key_down_cases[] = {
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     0,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     13,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     1u,
     0,
     0,
     0,
     1},
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     1,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     13,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     1u,
     0,
     1,
     1,
     1},
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     2,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     13,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     1u,
     1,
     1,
     2,
     1},
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     3,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     13,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     1u,
     2,
     1,
     3,
     1},
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     4,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     13,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     1u,
     3,
     1,
     4,
     1},
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     2,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     32,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     1u,
     4,
     1,
     5,
     1},
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     2,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     406,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     1u,
     5,
     0,
     6,
     1},
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     2,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     407,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     1u,
     5,
     0,
     7,
     1},
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     2,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     33,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     1u,
     5,
     0,
     8,
     1},
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     3,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     12,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     0u,
     5,
     0,
     9,
     1},
    {{check_box_key_down_widget, 0},
     {check_box_key_down_message, 0},
     2,
     5,
     3,
     {check_box_key_down_owner, 0},
     7,
     13,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     1u,
     5,
     1,
     10,
     1},
    {{check_box_key_down_widget, 0},
     {-1, 0},
     3,
     5,
     3,
     {check_box_key_down_owner, 0},
     6,
     13,
     1u,
     {check_box_key_down_widget, 0},
     {check_box_key_down_desk, 0},
     0u,
     6,
     0,
     11,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CheckBoxKeyDownChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CheckBoxKeyDownChange check_box_key_down_changes[] = {
    {check_box_key_down_widget, 60, 0x04},
    {check_box_key_down_widget, 60, 0x03},
    {check_box_key_down_widget, 60, 0x04},
    {check_box_key_down_widget, 60, 0x03},
    {check_box_key_down_widget, 60, 0x03},
    {check_box_key_down_widget, 60, 0x03},
};

enum CheckBoxKeyDownCalled : uint8_t {
    check_box_key_down_calls_hit,
    check_box_key_down_calls_notice,
    check_box_key_down_calls_sound,
    check_box_key_down_calls_cursor,
    check_box_key_down_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxKeyDownCall {
    CheckBoxKeyDownCalled called{};
    uint8_t argument_count{};
    CheckBoxKeyDownRef arguments[2]{};
    CheckBoxKeyDownRef result{};
};

inline constexpr CheckBoxKeyDownCall check_box_key_down_calls[] = {
    {check_box_key_down_calls_notice, 2, {{check_box_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_key_down_calls_notice, 2, {{check_box_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_key_down_calls_notice, 2, {{check_box_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_key_down_calls_notice, 2, {{check_box_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_key_down_calls_notice, 2, {{check_box_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_key_down_calls_notice, 2, {{check_box_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_key_down_calls_forward,
     2,
     {{check_box_key_down_owner, 0}, {check_box_key_down_message, 0}},
     {-1, 1}},
    {check_box_key_down_calls_forward,
     2,
     {{check_box_key_down_owner, 0}, {check_box_key_down_message, 0}},
     {-1, 1}},
    {check_box_key_down_calls_forward,
     2,
     {{check_box_key_down_owner, 0}, {check_box_key_down_message, 0}},
     {-1, 1}},
    {check_box_key_down_calls_forward,
     2,
     {{check_box_key_down_owner, 0}, {check_box_key_down_message, 0}},
     {-1, 0}},
    {check_box_key_down_calls_notice, 2, {{check_box_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases tzqrzgppyv.

// Reference cases, generated: set wzswsrmgnx, 6 cases. Do not edit by hand.
enum CheckBoxLeftDownBuffer : int8_t {
    check_box_left_down_widget,
    check_box_left_down_message,
    check_box_left_down_desk,
    check_box_left_down_owner,
    check_box_left_down_sibling,
    check_box_left_down_list,
    check_box_left_down_table,
    check_box_left_down_sounds,
    check_box_left_down_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxLeftDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxLeftDownCase {
    CheckBoxLeftDownRef self{};
    CheckBoxLeftDownRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    CheckBoxLeftDownRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    CheckBoxLeftDownRef desk_capture{};
    CheckBoxLeftDownRef desktop{};
    uint8_t result{};
    /// Index into check_box_left_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_left_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxLeftDownCase check_box_left_down_cases[] = {
    {{check_box_left_down_widget, 0},
     {check_box_left_down_message, 0},
     0,
     5,
     3,
     {check_box_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {check_box_left_down_desk, 0},
     1u,
     0,
     0,
     0,
     1},
    {{check_box_left_down_widget, 0},
     {check_box_left_down_message, 0},
     1,
     5,
     3,
     {check_box_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {check_box_left_down_desk, 0},
     1u,
     0,
     2,
     1,
     0},
    {{check_box_left_down_widget, 0},
     {check_box_left_down_message, 0},
     2,
     5,
     3,
     {check_box_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {check_box_left_down_desk, 0},
     1u,
     2,
     3,
     1,
     0},
    {{check_box_left_down_widget, 0},
     {check_box_left_down_message, 0},
     3,
     5,
     3,
     {check_box_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {check_box_left_down_desk, 0},
     1u,
     5,
     3,
     1,
     0},
    {{check_box_left_down_widget, 0},
     {check_box_left_down_message, 0},
     4,
     5,
     3,
     {check_box_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {check_box_left_down_desk, 0},
     1u,
     8,
     3,
     1,
     0},
    {{check_box_left_down_widget, 0},
     {check_box_left_down_message, 0},
     0,
     0,
     3,
     {check_box_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {check_box_left_down_desk, 0},
     1u,
     11,
     0,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CheckBoxLeftDownChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CheckBoxLeftDownChange check_box_left_down_changes[] = {
    {check_box_left_down_desk, 21, 0x10},
    {check_box_left_down_desk, 23, 0x38},
    {check_box_left_down_widget, 60, 0x01},
    {check_box_left_down_desk, 21, 0x10},
    {check_box_left_down_desk, 23, 0x38},
    {check_box_left_down_widget, 60, 0x01},
    {check_box_left_down_desk, 21, 0x10},
    {check_box_left_down_desk, 23, 0x38},
    {check_box_left_down_widget, 60, 0x02},
    {check_box_left_down_desk, 21, 0x10},
    {check_box_left_down_desk, 23, 0x38},
};

enum CheckBoxLeftDownCalled : uint8_t {
    check_box_left_down_calls_hit,
    check_box_left_down_calls_notice,
    check_box_left_down_calls_sound,
    check_box_left_down_calls_cursor,
    check_box_left_down_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxLeftDownCall {
    CheckBoxLeftDownCalled called{};
    uint8_t argument_count{};
    CheckBoxLeftDownRef arguments[1]{};
    CheckBoxLeftDownRef result{};
};

inline constexpr CheckBoxLeftDownCall check_box_left_down_calls[] = {
    {check_box_left_down_calls_sound, 1, {{-1, 70}}, {-1, 0}},
    {check_box_left_down_calls_sound, 1, {{-1, 70}}, {-1, 0}},
};
// End of reference cases wzswsrmgnx.

// Reference cases, generated: set kyjwkvrrwk, 10 cases. Do not edit by hand.
enum CheckBoxLeftUpBuffer : int8_t {
    check_box_left_up_widget,
    check_box_left_up_message,
    check_box_left_up_desk,
    check_box_left_up_owner,
    check_box_left_up_sibling,
    check_box_left_up_list,
    check_box_left_up_table,
    check_box_left_up_sounds,
    check_box_left_up_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxLeftUpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxLeftUpCase {
    CheckBoxLeftUpRef self{};
    CheckBoxLeftUpRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    CheckBoxLeftUpRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    CheckBoxLeftUpRef desk_capture{};
    CheckBoxLeftUpRef desktop{};
    uint8_t result{};
    /// Index into check_box_left_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_left_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxLeftUpCase check_box_left_up_cases[] = {
    {{check_box_left_up_widget, 0},
     {check_box_left_up_message, 0},
     0,
     5,
     3,
     {check_box_left_up_owner, 0},
     6,
     13,
     1u,
     {check_box_left_up_widget, 0},
     {check_box_left_up_desk, 0},
     1u,
     0,
     2,
     0,
     0},
    {{check_box_left_up_widget, 0},
     {check_box_left_up_message, 0},
     1,
     5,
     3,
     {check_box_left_up_owner, 0},
     6,
     13,
     1u,
     {check_box_left_up_widget, 0},
     {check_box_left_up_desk, 0},
     1u,
     2,
     3,
     0,
     2},
    {{check_box_left_up_widget, 0},
     {check_box_left_up_message, 0},
     2,
     5,
     3,
     {check_box_left_up_owner, 0},
     6,
     13,
     1u,
     {check_box_left_up_widget, 0},
     {check_box_left_up_desk, 0},
     1u,
     5,
     3,
     2,
     2},
    {{check_box_left_up_widget, 0},
     {check_box_left_up_message, 0},
     3,
     5,
     3,
     {check_box_left_up_owner, 0},
     6,
     13,
     1u,
     {check_box_left_up_widget, 0},
     {check_box_left_up_desk, 0},
     1u,
     8,
     2,
     4,
     2},
    {{check_box_left_up_widget, 0},
     {check_box_left_up_message, 0},
     4,
     5,
     3,
     {check_box_left_up_owner, 0},
     6,
     13,
     1u,
     {check_box_left_up_widget, 0},
     {check_box_left_up_desk, 0},
     1u,
     10,
     2,
     6,
     2},
    {{check_box_left_up_widget, 0},
     {check_box_left_up_message, 0},
     1,
     5,
     3,
     {check_box_left_up_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {check_box_left_up_desk, 0},
     1u,
     12,
     1,
     8,
     2},
    {{check_box_left_up_widget, 0},
     {check_box_left_up_message, 0},
     1,
     5,
     3,
     {check_box_left_up_owner, 0},
     6,
     13,
     1u,
     {check_box_left_up_widget, 0},
     {check_box_left_up_desk, 0},
     1u,
     13,
     3,
     10,
     1},
    {{check_box_left_up_widget, 0},
     {check_box_left_up_message, 0},
     2,
     5,
     3,
     {check_box_left_up_owner, 0},
     6,
     13,
     1u,
     {check_box_left_up_widget, 0},
     {check_box_left_up_desk, 0},
     1u,
     16,
     3,
     11,
     1},
    {{check_box_left_up_widget, 0},
     {-1, 0},
     1,
     5,
     3,
     {check_box_left_up_owner, 0},
     6,
     13,
     1u,
     {check_box_left_up_widget, 0},
     {check_box_left_up_desk, 0},
     0u,
     19,
     0,
     12,
     0},
    {{check_box_left_up_widget, 0},
     {check_box_left_up_message, 0},
     1,
     5,
     4,
     {check_box_left_up_owner, 0},
     6,
     13,
     1u,
     {check_box_left_up_widget, 0},
     {check_box_left_up_desk, 0},
     1u,
     19,
     3,
     12,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CheckBoxLeftUpChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CheckBoxLeftUpChange check_box_left_up_changes[] = {
    {check_box_left_up_desk, 21, 0x00},   {check_box_left_up_desk, 23, 0x00},
    {check_box_left_up_widget, 60, 0x04}, {check_box_left_up_desk, 21, 0x00},
    {check_box_left_up_desk, 23, 0x00},   {check_box_left_up_widget, 60, 0x03},
    {check_box_left_up_desk, 21, 0x00},   {check_box_left_up_desk, 23, 0x00},
    {check_box_left_up_desk, 21, 0x00},   {check_box_left_up_desk, 23, 0x00},
    {check_box_left_up_desk, 21, 0x00},   {check_box_left_up_desk, 23, 0x00},
    {check_box_left_up_widget, 60, 0x04}, {check_box_left_up_widget, 60, 0x03},
    {check_box_left_up_desk, 21, 0x00},   {check_box_left_up_desk, 23, 0x00},
    {check_box_left_up_widget, 60, 0x04}, {check_box_left_up_desk, 21, 0x00},
    {check_box_left_up_desk, 23, 0x00},   {check_box_left_up_widget, 60, 0x04},
    {check_box_left_up_desk, 21, 0x00},   {check_box_left_up_desk, 23, 0x00},
};

enum CheckBoxLeftUpCalled : uint8_t {
    check_box_left_up_calls_hit,
    check_box_left_up_calls_notice,
    check_box_left_up_calls_sound,
    check_box_left_up_calls_cursor,
    check_box_left_up_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxLeftUpCall {
    CheckBoxLeftUpCalled called{};
    uint8_t argument_count{};
    CheckBoxLeftUpRef arguments[3]{};
    CheckBoxLeftUpRef result{};
};

inline constexpr CheckBoxLeftUpCall check_box_left_up_calls[] = {
    {check_box_left_up_calls_hit, 3, {{check_box_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {check_box_left_up_calls_notice, 2, {{check_box_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_left_up_calls_hit, 3, {{check_box_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {check_box_left_up_calls_notice, 2, {{check_box_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_left_up_calls_hit, 3, {{check_box_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {check_box_left_up_calls_notice, 2, {{check_box_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_left_up_calls_hit, 3, {{check_box_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {check_box_left_up_calls_notice, 2, {{check_box_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_left_up_calls_hit, 3, {{check_box_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {check_box_left_up_calls_notice, 2, {{check_box_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_left_up_calls_hit, 3, {{check_box_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {check_box_left_up_calls_hit, 3, {{check_box_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {check_box_left_up_calls_hit, 3, {{check_box_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {check_box_left_up_calls_notice, 2, {{check_box_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases kyjwkvrrwk.

// Reference cases, generated: set wjpsgyshmh, 17 cases. Do not edit by hand.
enum CheckBoxMouseMoveBuffer : int8_t {
    check_box_mouse_move_widget,
    check_box_mouse_move_message,
    check_box_mouse_move_desk,
    check_box_mouse_move_owner,
    check_box_mouse_move_sibling,
    check_box_mouse_move_list,
    check_box_mouse_move_table,
    check_box_mouse_move_sounds,
    check_box_mouse_move_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxMouseMoveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxMouseMoveCase {
    const char* name{};
    CheckBoxMouseMoveRef self{};
    CheckBoxMouseMoveRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    CheckBoxMouseMoveRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    CheckBoxMouseMoveRef desk_capture{};
    CheckBoxMouseMoveRef desktop{};
    uint8_t result{};
    /// Index into check_box_mouse_move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_mouse_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxMouseMoveCase check_box_mouse_move_cases[] = {
    {"case 0",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     0,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     0,
     0,
     0,
     2},
    {"case 1",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     0,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     0,
     0,
     2,
     2},
    {"case 2",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     1,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     0,
     0,
     4,
     2},
    {"case 3",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     1,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     0,
     1,
     6,
     2},
    {"case 4",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     2,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     1,
     0,
     8,
     2},
    {"case 5",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     2,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     1,
     1,
     10,
     2},
    {"case 6",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     3,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     2,
     1,
     12,
     2},
    {"case 7",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     3,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     3,
     0,
     14,
     2},
    {"case 8",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     4,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     3,
     1,
     16,
     2},
    {"case 9",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     4,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     4,
     0,
     18,
     2},
    {"case 10",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     3,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     4,
     0,
     20,
     2},
    {"case 11",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     3,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     4,
     0,
     22,
     1},
    {"case 12",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     3,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     4u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     4,
     0,
     23,
     1},
    {"case 13",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     4,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     16u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     4,
     1,
     24,
     2},
    {"case 14",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     3,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     2u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     5,
     1,
     26,
     2},
    {"case 15",
     {check_box_mouse_move_widget, 0},
     {-1, 0},
     4,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     0u,
     6,
     0,
     28,
     0},
    {"hit changes state",
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_message, 0},
     1,
     5,
     3,
     {check_box_mouse_move_owner, 0},
     6,
     13,
     1u,
     {check_box_mouse_move_widget, 0},
     {check_box_mouse_move_desk, 0},
     1u,
     6,
     1,
     28,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CheckBoxMouseMoveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CheckBoxMouseMoveChange check_box_mouse_move_changes[] = {
    {check_box_mouse_move_widget, 60, 0x03},
    {check_box_mouse_move_widget, 60, 0x04},
    {check_box_mouse_move_widget, 60, 0x01},
    {check_box_mouse_move_widget, 60, 0x02},
    {check_box_mouse_move_widget, 60, 0x02},
    {check_box_mouse_move_widget, 60, 0x01},
    {check_box_mouse_move_widget, 60, 0x04},
};

enum CheckBoxMouseMoveCalled : uint8_t {
    check_box_mouse_move_calls_hit,
    check_box_mouse_move_calls_notice,
    check_box_mouse_move_calls_sound,
    check_box_mouse_move_calls_cursor,
    check_box_mouse_move_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxMouseMoveCall {
    CheckBoxMouseMoveCalled called{};
    uint8_t argument_count{};
    CheckBoxMouseMoveRef arguments[3]{};
    CheckBoxMouseMoveRef result{};
};

inline constexpr CheckBoxMouseMoveCall check_box_mouse_move_calls[] = {
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 1}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 0}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 1}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 0}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 1}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 0}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 1}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 0}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 1}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 0}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 1}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 0}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 1}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 1}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {check_box_mouse_move_calls_hit,
     3,
     {{check_box_mouse_move_widget, 0}, {-1, 17}, {-1, 29}},
     {-1, 1}},
    {check_box_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
};
// End of reference cases wjpsgyshmh.

// Reference cases, generated: set hpxyjyryzg, 4 cases. Do not edit by hand.
enum CheckBoxNotifyBuffer : int8_t {
    check_box_notify_widget,
    check_box_notify_message,
    check_box_notify_desk,
    check_box_notify_owner,
    check_box_notify_sibling,
    check_box_notify_list,
    check_box_notify_table,
    check_box_notify_sounds,
    check_box_notify_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxNotifyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxNotifyCase {
    CheckBoxNotifyRef self{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    CheckBoxNotifyRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    CheckBoxNotifyRef desk_capture{};
    CheckBoxNotifyRef desktop{};
    /// Index into check_box_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxNotifyCase check_box_notify_cases[] = {
    {{check_box_notify_widget, 0},
     1,
     5,
     3,
     {check_box_notify_owner, 0},
     6,
     13,
     1u,
     {check_box_notify_widget, 0},
     {check_box_notify_desk, 0},
     0,
     1},
    {{check_box_notify_widget, 0},
     4,
     5,
     3,
     {check_box_notify_owner, 0},
     6,
     13,
     1u,
     {check_box_notify_widget, 0},
     {check_box_notify_desk, 0},
     1,
     1},
    {{check_box_notify_widget, 0},
     2,
     5,
     3,
     {-1, 0},
     6,
     13,
     1u,
     {check_box_notify_widget, 0},
     {check_box_notify_desk, 0},
     2,
     0},
    {{check_box_notify_widget, 0},
     1,
     2,
     3,
     {check_box_notify_owner, 0},
     6,
     13,
     1u,
     {check_box_notify_widget, 0},
     {check_box_notify_desk, 0},
     2,
     1},
};

enum CheckBoxNotifyCalled : uint8_t {
    check_box_notify_calls_hit,
    check_box_notify_calls_notice,
    check_box_notify_calls_sound,
    check_box_notify_calls_cursor,
    check_box_notify_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxNotifyCall {
    CheckBoxNotifyCalled called{};
    uint8_t argument_count{};
    CheckBoxNotifyRef arguments[2]{};
    CheckBoxNotifyRef result{};
};

inline constexpr CheckBoxNotifyCall check_box_notify_calls[] = {
    {check_box_notify_calls_notice, 2, {{check_box_notify_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_notify_calls_notice, 2, {{check_box_notify_owner, 0}, {-2, 0}}, {-1, 0}},
    {check_box_notify_calls_notice, 2, {{check_box_notify_owner, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases hpxyjyryzg.

// Reference cases, generated: set yymvyzzprq, 2 cases. Do not edit by hand.
enum CheckBoxSetCaptionBuffer : int8_t { check_box_set_caption_widget, check_box_set_caption_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxSetCaptionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxSetCaptionCase {
    CheckBoxSetCaptionRef self{};
    CheckBoxSetCaptionRef text{};
    int32_t style{};
    /// Index into check_box_set_caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxSetCaptionCase check_box_set_caption_cases[] = {
    {{check_box_set_caption_widget, 0}, {check_box_set_caption_word, 0}, 37, 0, 5},
    {{check_box_set_caption_widget, 0}, {-1, 0}, 37, 5, 5},
};

enum CheckBoxSetCaptionCalled : uint8_t { check_box_set_caption_calls_caption };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxSetCaptionCall {
    CheckBoxSetCaptionCalled called{};
    uint8_t argument_count{};
    CheckBoxSetCaptionRef arguments[4]{};
    CheckBoxSetCaptionRef result{};
};

inline constexpr CheckBoxSetCaptionCall check_box_set_caption_calls[] = {
    {check_box_set_caption_calls_caption,
     4,
     {{check_box_set_caption_widget, 0}, {-1, 0}, {check_box_set_caption_word, 0}, {-1, 37}},
     {-1, 0}},
    {check_box_set_caption_calls_caption,
     4,
     {{check_box_set_caption_widget, 0}, {-1, 1}, {check_box_set_caption_word, 0}, {-1, 37}},
     {-1, 0}},
    {check_box_set_caption_calls_caption,
     4,
     {{check_box_set_caption_widget, 0}, {-1, 2}, {check_box_set_caption_word, 0}, {-1, 37}},
     {-1, 0}},
    {check_box_set_caption_calls_caption,
     4,
     {{check_box_set_caption_widget, 0}, {-1, 3}, {check_box_set_caption_word, 0}, {-1, 37}},
     {-1, 0}},
    {check_box_set_caption_calls_caption,
     4,
     {{check_box_set_caption_widget, 0}, {-1, 4}, {check_box_set_caption_word, 0}, {-1, 37}},
     {-1, 0}},
    {check_box_set_caption_calls_caption,
     4,
     {{check_box_set_caption_widget, 0}, {-1, 0}, {-1, 0}, {-1, 37}},
     {-1, 0}},
    {check_box_set_caption_calls_caption,
     4,
     {{check_box_set_caption_widget, 0}, {-1, 1}, {-1, 0}, {-1, 37}},
     {-1, 0}},
    {check_box_set_caption_calls_caption,
     4,
     {{check_box_set_caption_widget, 0}, {-1, 2}, {-1, 0}, {-1, 37}},
     {-1, 0}},
    {check_box_set_caption_calls_caption,
     4,
     {{check_box_set_caption_widget, 0}, {-1, 3}, {-1, 0}, {-1, 37}},
     {-1, 0}},
    {check_box_set_caption_calls_caption,
     4,
     {{check_box_set_caption_widget, 0}, {-1, 4}, {-1, 0}, {-1, 37}},
     {-1, 0}},
};
// End of reference cases yymvyzzprq.

// Reference cases, generated: set mghjgwytgz, 8 cases. Do not edit by hand.
enum CheckBoxStateIndexBuffer : int8_t { check_box_state_index_widget, check_box_state_index_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxStateIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxStateIndexCase {
    const char* name{};
    CheckBoxStateIndexRef self{};
    CheckBoxStateIndexRef text{};
    int32_t widget_count{};
    int32_t result{};
};

inline constexpr CheckBoxStateIndexCase check_box_state_index_cases[] = {
    {"Disabled", {check_box_state_index_widget, 0}, {check_box_state_index_word, 0}, 5, 0},
    {"Unchecked Down", {check_box_state_index_widget, 0}, {check_box_state_index_word, 0}, 5, 1},
    {"Checked Down", {check_box_state_index_widget, 0}, {check_box_state_index_word, 0}, 5, 2},
    {"Unchecked Up", {check_box_state_index_widget, 0}, {check_box_state_index_word, 0}, 5, 3},
    {"Checked Up", {check_box_state_index_widget, 0}, {check_box_state_index_word, 0}, 5, 4},
    {"disabled", {check_box_state_index_widget, 0}, {check_box_state_index_word, 0}, 5, -1},
    {"null", {check_box_state_index_widget, 0}, {-1, 0}, 5, -1},
    {"Checked Up", {check_box_state_index_widget, 0}, {check_box_state_index_word, 0}, 4, -1},
};
// End of reference cases mghjgwytgz.

// Reference cases, generated: set vtkttxxkpj, 8 cases. Do not edit by hand.
enum CheckBoxStateNameBuffer : int8_t { check_box_state_name_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxStateNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxStateNameCase {
    CheckBoxStateNameRef self{};
    int32_t index{};
    int32_t widget_count{};
    CheckBoxStateNameRef result{};
};

inline constexpr CheckBoxStateNameCase check_box_state_name_cases[] = {
    {{check_box_state_name_widget, 0}, -1, 5, {-1, 0}},
    {{check_box_state_name_widget, 0}, 0, 5, {-3, 0}},
    {{check_box_state_name_widget, 0}, 1, 5, {-3, 0}},
    {{check_box_state_name_widget, 0}, 2, 5, {-3, 0}},
    {{check_box_state_name_widget, 0}, 3, 5, {-3, 0}},
    {{check_box_state_name_widget, 0}, 4, 5, {-3, 0}},
    {{check_box_state_name_widget, 0}, 5, 5, {-1, 0}},
    {{check_box_state_name_widget, 0}, 4, 4, {-1, 0}},
};
// End of reference cases vtkttxxkpj.

// Reference cases, generated: set rmwsyspjwg, 1 case. Do not edit by hand.
enum GadgetCreateBuffer : int8_t { gadget_create_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GadgetCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GadgetCreateCase {
    GadgetCreateRef self{};
    GadgetCreateRef result{};
    /// Index into gadget_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into gadget_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GadgetCreateCase gadget_create_cases[] = {
    {{gadget_create_widget, 0}, {gadget_create_widget, 0}, 0, 3, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GadgetCreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GadgetCreateChange gadget_create_changes[] = {
    {gadget_create_widget, 0, 0xf8},
    {gadget_create_widget, 1, 0x47},
    {gadget_create_widget, 2, 0x5f},
};

enum GadgetCreateCalled : uint8_t {
    gadget_create_calls_base,
    gadget_create_calls_count,
    gadget_create_calls_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GadgetCreateCall {
    GadgetCreateCalled called{};
    uint8_t argument_count{};
    GadgetCreateRef arguments[1]{};
    GadgetCreateRef result{};
};

inline constexpr GadgetCreateCall gadget_create_calls[] = {
    {gadget_create_calls_base, 1, {{gadget_create_widget, 0}}, {gadget_create_widget, 0}},
};
// End of reference cases rmwsyspjwg.

// Reference cases, generated: set jgwrwxxkqp, 4 cases. Do not edit by hand.
enum GadgetIsClassBuffer : int8_t { gadget_is_class_widget, gadget_is_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GadgetIsClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GadgetIsClassCase {
    const char* name{};
    GadgetIsClassRef self{};
    GadgetIsClassRef text{};
    uint8_t result{};
};

inline constexpr GadgetIsClassCase gadget_is_class_cases[] = {
    {"Gadget", {gadget_is_class_widget, 0}, {gadget_is_class_word, 0}, 1u},
    {"gadget", {gadget_is_class_widget, 0}, {gadget_is_class_word, 0}, 0u},
    {"GadgetX", {gadget_is_class_widget, 0}, {gadget_is_class_word, 0}, 0u},
    {"null", {gadget_is_class_widget, 0}, {-1, 0}, 0u},
};
// End of reference cases jgwrwxxkqp.

// Reference cases, generated: set znjnjqpnsz, 4 cases. Do not edit by hand.
enum NoFocusButtonIsClassBuffer : int8_t {
    no_focus_button_is_class_widget,
    no_focus_button_is_class_word
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NoFocusButtonIsClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NoFocusButtonIsClassCase {
    const char* name{};
    NoFocusButtonIsClassRef self{};
    NoFocusButtonIsClassRef text{};
    uint8_t result{};
};

inline constexpr NoFocusButtonIsClassCase no_focus_button_is_class_cases[] = {
    {"NoFocusBtn", {no_focus_button_is_class_widget, 0}, {no_focus_button_is_class_word, 0}, 1u},
    {"nofocusbtn", {no_focus_button_is_class_widget, 0}, {no_focus_button_is_class_word, 0}, 0u},
    {"NoFocusBtnX", {no_focus_button_is_class_widget, 0}, {no_focus_button_is_class_word, 0}, 0u},
    {"null", {no_focus_button_is_class_widget, 0}, {-1, 0}, 0u},
};
// End of reference cases znjnjqpnsz.

// Reference cases, generated: set kxkxnwpqpx, 4 cases. Do not edit by hand.
enum ProgressIsClassBuffer : int8_t { progress_is_class_widget, progress_is_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressIsClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressIsClassCase {
    const char* name{};
    ProgressIsClassRef self{};
    ProgressIsClassRef text{};
    uint8_t result{};
};

inline constexpr ProgressIsClassCase progress_is_class_cases[] = {
    {"Progress", {progress_is_class_widget, 0}, {progress_is_class_word, 0}, 1u},
    {"progress", {progress_is_class_widget, 0}, {progress_is_class_word, 0}, 0u},
    {"ProgressX", {progress_is_class_widget, 0}, {progress_is_class_word, 0}, 0u},
    {"null", {progress_is_class_widget, 0}, {-1, 0}, 0u},
};
// End of reference cases kxkxnwpqpx.

// Reference cases, generated: set qmsnxhqtpm, 7 cases. Do not edit by hand.
enum ProgressStateIndexBuffer : int8_t { progress_state_index_widget, progress_state_index_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressStateIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressStateIndexCase {
    const char* name{};
    ProgressStateIndexRef self{};
    ProgressStateIndexRef text{};
    int32_t widget_count{};
    int32_t result{};
};

inline constexpr ProgressStateIndexCase progress_state_index_cases[] = {
    {"Disabled", {progress_state_index_widget, 0}, {progress_state_index_word, 0}, 4, 0},
    {"Left Side", {progress_state_index_widget, 0}, {progress_state_index_word, 0}, 4, 1},
    {"Center", {progress_state_index_widget, 0}, {progress_state_index_word, 0}, 4, 2},
    {"Right Side", {progress_state_index_widget, 0}, {progress_state_index_word, 0}, 4, 3},
    {"disabled", {progress_state_index_widget, 0}, {progress_state_index_word, 0}, 4, -1},
    {"null", {progress_state_index_widget, 0}, {-1, 0}, 4, -1},
    {"Right Side", {progress_state_index_widget, 0}, {progress_state_index_word, 0}, 3, -1},
};
// End of reference cases qmsnxhqtpm.

// Reference cases, generated: set ytsnnqvxyk, 7 cases. Do not edit by hand.
enum ProgressStateNameBuffer : int8_t { progress_state_name_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressStateNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressStateNameCase {
    ProgressStateNameRef self{};
    int32_t index{};
    int32_t widget_count{};
    ProgressStateNameRef result{};
};

inline constexpr ProgressStateNameCase progress_state_name_cases[] = {
    {{progress_state_name_widget, 0}, -1, 4, {-1, 0}},
    {{progress_state_name_widget, 0}, 0, 4, {-3, 0}},
    {{progress_state_name_widget, 0}, 1, 4, {-3, 0}},
    {{progress_state_name_widget, 0}, 2, 4, {-3, 0}},
    {{progress_state_name_widget, 0}, 3, 4, {-3, 0}},
    {{progress_state_name_widget, 0}, 4, 4, {-1, 0}},
    {{progress_state_name_widget, 0}, 3, 3, {-1, 0}},
};
// End of reference cases ytsnnqvxyk.

// Reference cases, generated: set jtzrgxzwmy, 1 case. Do not edit by hand.
enum RadioButtonCreateBuffer : int8_t { radio_button_create_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioButtonCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioButtonCreateCase {
    RadioButtonCreateRef self{};
    RadioButtonCreateRef result{};
    /// Index into radio_button_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_button_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioButtonCreateCase radio_button_create_cases[] = {
    {{radio_button_create_widget, 0}, {radio_button_create_widget, 0}, 0, 3, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadioButtonCreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadioButtonCreateChange radio_button_create_changes[] = {
    {radio_button_create_widget, 0, 0xc4},
    {radio_button_create_widget, 1, 0x4f},
    {radio_button_create_widget, 2, 0x5f},
};

enum RadioButtonCreateCalled : uint8_t {
    radio_button_create_calls_base,
    radio_button_create_calls_count,
    radio_button_create_calls_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioButtonCreateCall {
    RadioButtonCreateCalled called{};
    uint8_t argument_count{};
    RadioButtonCreateRef arguments[2]{};
    RadioButtonCreateRef result{};
};

inline constexpr RadioButtonCreateCall radio_button_create_calls[] = {
    {radio_button_create_calls_base,
     1,
     {{radio_button_create_widget, 0}},
     {radio_button_create_widget, 0}},
    {radio_button_create_calls_count, 2, {{radio_button_create_widget, 0}, {-1, 3}}, {-1, 0}},
    {radio_button_create_calls_state, 2, {{radio_button_create_widget, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases jtzrgxzwmy.

// Reference cases, generated: set zrzzvnthzr, 4 cases. Do not edit by hand.
enum RadioIsClassBuffer : int8_t { radio_is_class_widget, radio_is_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioIsClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioIsClassCase {
    const char* name{};
    RadioIsClassRef self{};
    RadioIsClassRef text{};
    uint8_t result{};
};

inline constexpr RadioIsClassCase radio_is_class_cases[] = {
    {"RadioButton", {radio_is_class_widget, 0}, {radio_is_class_word, 0}, 1u},
    {"radiobutton", {radio_is_class_widget, 0}, {radio_is_class_word, 0}, 0u},
    {"RadioButtonX", {radio_is_class_widget, 0}, {radio_is_class_word, 0}, 0u},
    {"null", {radio_is_class_widget, 0}, {-1, 0}, 0u},
};
// End of reference cases zrzzvnthzr.

// Reference cases, generated: set qhsxtvpjmw, 12 cases. Do not edit by hand.
enum RadioKeyDownBuffer : int8_t {
    radio_key_down_widget,
    radio_key_down_message,
    radio_key_down_desk,
    radio_key_down_owner,
    radio_key_down_sibling,
    radio_key_down_list,
    radio_key_down_table,
    radio_key_down_sounds,
    radio_key_down_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioKeyDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioKeyDownCase {
    RadioKeyDownRef self{};
    RadioKeyDownRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    RadioKeyDownRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    RadioKeyDownRef desk_capture{};
    RadioKeyDownRef desktop{};
    uint8_t result{};
    /// Index into radio_key_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioKeyDownCase radio_key_down_cases[] = {
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     0,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     13,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     0u,
     0,
     0,
     0,
     1},
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     1,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     13,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     0u,
     0,
     0,
     1,
     1},
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     2,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     13,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     1u,
     0,
     1,
     2,
     3},
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     3,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     13,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     1u,
     1,
     1,
     5,
     3},
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     4,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     13,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     1u,
     2,
     1,
     8,
     3},
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     2,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     32,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     1u,
     3,
     1,
     11,
     3},
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     2,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     406,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     1u,
     4,
     0,
     14,
     1},
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     2,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     407,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     1u,
     4,
     0,
     15,
     1},
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     2,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     33,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     1u,
     4,
     0,
     16,
     1},
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     3,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     12,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     0u,
     4,
     0,
     17,
     1},
    {{radio_key_down_widget, 0},
     {radio_key_down_message, 0},
     2,
     5,
     3,
     {radio_key_down_owner, 0},
     7,
     13,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     1u,
     4,
     1,
     18,
     3},
    {{radio_key_down_widget, 0},
     {-1, 0},
     3,
     5,
     3,
     {radio_key_down_owner, 0},
     6,
     13,
     1u,
     {radio_key_down_widget, 0},
     {radio_key_down_desk, 0},
     0u,
     5,
     0,
     21,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadioKeyDownChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadioKeyDownChange radio_key_down_changes[] = {
    {radio_key_down_widget, 60, 0x01},
    {radio_key_down_widget, 60, 0x01},
    {radio_key_down_widget, 60, 0x01},
    {radio_key_down_widget, 60, 0x01},
    {radio_key_down_widget, 60, 0x01},
};

enum RadioKeyDownCalled : uint8_t {
    radio_key_down_calls_hit,
    radio_key_down_calls_notice,
    radio_key_down_calls_sound,
    radio_key_down_calls_cursor,
    radio_key_down_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioKeyDownCall {
    RadioKeyDownCalled called{};
    uint8_t argument_count{};
    RadioKeyDownRef arguments[2]{};
    RadioKeyDownRef result{};
};

inline constexpr RadioKeyDownCall radio_key_down_calls[] = {
    {radio_key_down_calls_forward,
     2,
     {{radio_key_down_owner, 0}, {radio_key_down_message, 0}},
     {-1, 0}},
    {radio_key_down_calls_forward,
     2,
     {{radio_key_down_owner, 0}, {radio_key_down_message, 0}},
     {-1, 0}},
    {radio_key_down_calls_notice, 2, {{radio_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_key_down_calls_notice, 2, {{radio_key_down_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_key_down_calls_notice, 2, {{radio_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_key_down_calls_notice, 2, {{radio_key_down_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_key_down_calls_notice, 2, {{radio_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_key_down_calls_notice, 2, {{radio_key_down_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_key_down_calls_notice, 2, {{radio_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_key_down_calls_notice, 2, {{radio_key_down_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_key_down_calls_forward,
     2,
     {{radio_key_down_owner, 0}, {radio_key_down_message, 0}},
     {-1, 1}},
    {radio_key_down_calls_forward,
     2,
     {{radio_key_down_owner, 0}, {radio_key_down_message, 0}},
     {-1, 1}},
    {radio_key_down_calls_forward,
     2,
     {{radio_key_down_owner, 0}, {radio_key_down_message, 0}},
     {-1, 1}},
    {radio_key_down_calls_forward,
     2,
     {{radio_key_down_owner, 0}, {radio_key_down_message, 0}},
     {-1, 0}},
    {radio_key_down_calls_notice, 2, {{radio_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_key_down_calls_notice, 2, {{radio_key_down_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
};
// End of reference cases qhsxtvpjmw.

// Reference cases, generated: set tyhrknvzjy, 6 cases. Do not edit by hand.
enum RadioLeftDownBuffer : int8_t {
    radio_left_down_widget,
    radio_left_down_message,
    radio_left_down_desk,
    radio_left_down_owner,
    radio_left_down_sibling,
    radio_left_down_list,
    radio_left_down_table,
    radio_left_down_sounds,
    radio_left_down_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioLeftDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioLeftDownCase {
    RadioLeftDownRef self{};
    RadioLeftDownRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    RadioLeftDownRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    RadioLeftDownRef desk_capture{};
    RadioLeftDownRef desktop{};
    uint8_t result{};
    /// Index into radio_left_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_left_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioLeftDownCase radio_left_down_cases[] = {
    {{radio_left_down_widget, 0},
     {radio_left_down_message, 0},
     0,
     5,
     3,
     {radio_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {radio_left_down_desk, 0},
     1u,
     0,
     0,
     0,
     1},
    {{radio_left_down_widget, 0},
     {radio_left_down_message, 0},
     1,
     5,
     3,
     {radio_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {radio_left_down_desk, 0},
     1u,
     0,
     0,
     1,
     0},
    {{radio_left_down_widget, 0},
     {radio_left_down_message, 0},
     2,
     5,
     3,
     {radio_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {radio_left_down_desk, 0},
     1u,
     0,
     3,
     1,
     1},
    {{radio_left_down_widget, 0},
     {radio_left_down_message, 0},
     3,
     5,
     3,
     {radio_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {radio_left_down_desk, 0},
     1u,
     3,
     3,
     2,
     1},
    {{radio_left_down_widget, 0},
     {radio_left_down_message, 0},
     4,
     5,
     3,
     {radio_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {radio_left_down_desk, 0},
     1u,
     6,
     3,
     3,
     1},
    {{radio_left_down_widget, 0},
     {radio_left_down_message, 0},
     0,
     0,
     3,
     {radio_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {radio_left_down_desk, 0},
     1u,
     9,
     0,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadioLeftDownChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadioLeftDownChange radio_left_down_changes[] = {
    {radio_left_down_widget, 60, 0x01},
    {radio_left_down_desk, 21, 0x10},
    {radio_left_down_desk, 23, 0x38},
    {radio_left_down_widget, 60, 0x01},
    {radio_left_down_desk, 21, 0x10},
    {radio_left_down_desk, 23, 0x38},
    {radio_left_down_widget, 60, 0x01},
    {radio_left_down_desk, 21, 0x10},
    {radio_left_down_desk, 23, 0x38},
};

enum RadioLeftDownCalled : uint8_t {
    radio_left_down_calls_hit,
    radio_left_down_calls_notice,
    radio_left_down_calls_sound,
    radio_left_down_calls_cursor,
    radio_left_down_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioLeftDownCall {
    RadioLeftDownCalled called{};
    uint8_t argument_count{};
    RadioLeftDownRef arguments[1]{};
    RadioLeftDownRef result{};
};

inline constexpr RadioLeftDownCall radio_left_down_calls[] = {
    {radio_left_down_calls_sound, 1, {{-1, 70}}, {-1, 0}},
    {radio_left_down_calls_sound, 1, {{-1, 71}}, {-1, 0}},
    {radio_left_down_calls_sound, 1, {{-1, 71}}, {-1, 0}},
    {radio_left_down_calls_sound, 1, {{-1, 71}}, {-1, 0}},
    {radio_left_down_calls_sound, 1, {{-1, 70}}, {-1, 0}},
};
// End of reference cases tyhrknvzjy.

// Reference cases, generated: set xpxrzyykth, 10 cases. Do not edit by hand.
enum RadioLeftUpBuffer : int8_t {
    radio_left_up_widget,
    radio_left_up_message,
    radio_left_up_desk,
    radio_left_up_owner,
    radio_left_up_sibling,
    radio_left_up_list,
    radio_left_up_table,
    radio_left_up_sounds,
    radio_left_up_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioLeftUpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioLeftUpCase {
    RadioLeftUpRef self{};
    RadioLeftUpRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    RadioLeftUpRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    RadioLeftUpRef desk_capture{};
    RadioLeftUpRef desktop{};
    uint8_t result{};
    /// Index into radio_left_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_left_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioLeftUpCase radio_left_up_cases[] = {
    {{radio_left_up_widget, 0},
     {radio_left_up_message, 0},
     0,
     5,
     3,
     {radio_left_up_owner, 0},
     6,
     13,
     1u,
     {radio_left_up_widget, 0},
     {radio_left_up_desk, 0},
     1u,
     0,
     0,
     0,
     0},
    {{radio_left_up_widget, 0},
     {radio_left_up_message, 0},
     1,
     5,
     3,
     {radio_left_up_owner, 0},
     6,
     13,
     1u,
     {radio_left_up_widget, 0},
     {radio_left_up_desk, 0},
     1u,
     0,
     2,
     0,
     4},
    {{radio_left_up_widget, 0},
     {radio_left_up_message, 0},
     2,
     5,
     3,
     {radio_left_up_owner, 0},
     6,
     13,
     1u,
     {radio_left_up_widget, 0},
     {radio_left_up_desk, 0},
     1u,
     2,
     2,
     4,
     4},
    {{radio_left_up_widget, 0},
     {radio_left_up_message, 0},
     3,
     5,
     3,
     {radio_left_up_owner, 0},
     6,
     13,
     1u,
     {radio_left_up_widget, 0},
     {radio_left_up_desk, 0},
     1u,
     4,
     2,
     8,
     4},
    {{radio_left_up_widget, 0},
     {radio_left_up_message, 0},
     4,
     5,
     3,
     {radio_left_up_owner, 0},
     6,
     13,
     1u,
     {radio_left_up_widget, 0},
     {radio_left_up_desk, 0},
     1u,
     6,
     2,
     12,
     4},
    {{radio_left_up_widget, 0},
     {radio_left_up_message, 0},
     1,
     5,
     3,
     {radio_left_up_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {radio_left_up_desk, 0},
     1u,
     8,
     0,
     16,
     1},
    {{radio_left_up_widget, 0},
     {radio_left_up_message, 0},
     1,
     5,
     3,
     {radio_left_up_owner, 0},
     6,
     13,
     1u,
     {radio_left_up_widget, 0},
     {radio_left_up_desk, 0},
     1u,
     8,
     2,
     17,
     1},
    {{radio_left_up_widget, 0},
     {radio_left_up_message, 0},
     2,
     5,
     3,
     {radio_left_up_owner, 0},
     6,
     13,
     1u,
     {radio_left_up_widget, 0},
     {radio_left_up_desk, 0},
     1u,
     10,
     2,
     18,
     1},
    {{radio_left_up_widget, 0},
     {-1, 0},
     1,
     5,
     3,
     {radio_left_up_owner, 0},
     6,
     13,
     1u,
     {radio_left_up_widget, 0},
     {radio_left_up_desk, 0},
     0u,
     12,
     0,
     19,
     0},
    {{radio_left_up_widget, 0},
     {radio_left_up_message, 0},
     1,
     5,
     4,
     {radio_left_up_owner, 0},
     6,
     13,
     1u,
     {radio_left_up_widget, 0},
     {radio_left_up_desk, 0},
     1u,
     12,
     2,
     19,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadioLeftUpChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadioLeftUpChange radio_left_up_changes[] = {
    {radio_left_up_desk, 21, 0x00},
    {radio_left_up_desk, 23, 0x00},
    {radio_left_up_desk, 21, 0x00},
    {radio_left_up_desk, 23, 0x00},
    {radio_left_up_desk, 21, 0x00},
    {radio_left_up_desk, 23, 0x00},
    {radio_left_up_desk, 21, 0x00},
    {radio_left_up_desk, 23, 0x00},
    {radio_left_up_desk, 21, 0x00},
    {radio_left_up_desk, 23, 0x00},
    {radio_left_up_desk, 21, 0x00},
    {radio_left_up_desk, 23, 0x00},
    {radio_left_up_desk, 21, 0x00},
    {radio_left_up_desk, 23, 0x00},
};

enum RadioLeftUpCalled : uint8_t {
    radio_left_up_calls_hit,
    radio_left_up_calls_notice,
    radio_left_up_calls_sound,
    radio_left_up_calls_cursor,
    radio_left_up_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioLeftUpCall {
    RadioLeftUpCalled called{};
    uint8_t argument_count{};
    RadioLeftUpRef arguments[3]{};
    RadioLeftUpRef result{};
};

inline constexpr RadioLeftUpCall radio_left_up_calls[] = {
    {radio_left_up_calls_hit, 3, {{radio_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_left_up_calls_notice, 2, {{radio_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_left_up_calls_notice, 2, {{radio_left_up_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_left_up_calls_hit, 3, {{radio_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_left_up_calls_notice, 2, {{radio_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_left_up_calls_notice, 2, {{radio_left_up_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_left_up_calls_hit, 3, {{radio_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_left_up_calls_notice, 2, {{radio_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_left_up_calls_notice, 2, {{radio_left_up_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_left_up_calls_hit, 3, {{radio_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_left_up_calls_notice, 2, {{radio_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_left_up_calls_notice, 2, {{radio_left_up_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_left_up_calls_hit, 3, {{radio_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_left_up_calls_hit, 3, {{radio_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {radio_left_up_calls_hit, 3, {{radio_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {radio_left_up_calls_hit, 3, {{radio_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_left_up_calls_notice, 2, {{radio_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_left_up_calls_notice, 2, {{radio_left_up_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
};
// End of reference cases xpxrzyykth.

// Reference cases, generated: set gqypxvzyrx, 16 cases. Do not edit by hand.
enum RadioMouseMoveBuffer : int8_t {
    radio_mouse_move_widget,
    radio_mouse_move_message,
    radio_mouse_move_desk,
    radio_mouse_move_owner,
    radio_mouse_move_sibling,
    radio_mouse_move_list,
    radio_mouse_move_table,
    radio_mouse_move_sounds,
    radio_mouse_move_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioMouseMoveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioMouseMoveCase {
    RadioMouseMoveRef self{};
    RadioMouseMoveRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    RadioMouseMoveRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    RadioMouseMoveRef desk_capture{};
    RadioMouseMoveRef desktop{};
    uint8_t result{};
    /// Index into radio_mouse_move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_mouse_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioMouseMoveCase radio_mouse_move_cases[] = {
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     0,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     0,
     2,
     0,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     0,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     2,
     2,
     2,
     1},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     1,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     4,
     0,
     3,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     1,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     4,
     1,
     5,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     2,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     5,
     1,
     7,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     2,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     6,
     0,
     9,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     3,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     6,
     1,
     11,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     3,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     7,
     1,
     13,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     4,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     8,
     1,
     15,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     4,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     9,
     1,
     17,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     3,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {radio_mouse_move_desk, 0},
     1u,
     10,
     0,
     19,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     3,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {radio_mouse_move_desk, 0},
     1u,
     10,
     0,
     21,
     1},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     3,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     4u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     10,
     0,
     22,
     1},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     4,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     16u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     10,
     1,
     23,
     2},
    {{radio_mouse_move_widget, 0},
     {radio_mouse_move_message, 0},
     3,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     2u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     1u,
     11,
     1,
     25,
     2},
    {{radio_mouse_move_widget, 0},
     {-1, 0},
     4,
     5,
     3,
     {radio_mouse_move_owner, 0},
     6,
     13,
     1u,
     {radio_mouse_move_widget, 0},
     {radio_mouse_move_desk, 0},
     0u,
     12,
     0,
     27,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadioMouseMoveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadioMouseMoveChange radio_mouse_move_changes[] = {
    {radio_mouse_move_desk, 21, 0x00},
    {radio_mouse_move_desk, 23, 0x00},
    {radio_mouse_move_desk, 21, 0x00},
    {radio_mouse_move_desk, 23, 0x00},
    {radio_mouse_move_widget, 60, 0x02},
    {radio_mouse_move_widget, 60, 0x01},
    {radio_mouse_move_widget, 60, 0x01},
    {radio_mouse_move_widget, 60, 0x02},
    {radio_mouse_move_widget, 60, 0x01},
    {radio_mouse_move_widget, 60, 0x02},
    {radio_mouse_move_widget, 60, 0x01},
    {radio_mouse_move_widget, 60, 0x01},
};

enum RadioMouseMoveCalled : uint8_t {
    radio_mouse_move_calls_hit,
    radio_mouse_move_calls_notice,
    radio_mouse_move_calls_sound,
    radio_mouse_move_calls_cursor,
    radio_mouse_move_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioMouseMoveCall {
    RadioMouseMoveCalled called{};
    uint8_t argument_count{};
    RadioMouseMoveRef arguments[3]{};
    RadioMouseMoveRef result{};
};

inline constexpr RadioMouseMoveCall radio_mouse_move_calls[] = {
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {radio_mouse_move_calls_hit, 3, {{radio_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {radio_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
};
// End of reference cases gqypxvzyrx.

// Reference cases, generated: set tvkmnqkxzm, 5 cases. Do not edit by hand.
enum RadioOnNotifyBuffer : int8_t {
    radio_on_notify_widget,
    radio_on_notify_message,
    radio_on_notify_desk,
    radio_on_notify_owner,
    radio_on_notify_sibling,
    radio_on_notify_list,
    radio_on_notify_table,
    radio_on_notify_sounds,
    radio_on_notify_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioOnNotifyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioOnNotifyCase {
    const char* name{};
    RadioOnNotifyRef self{};
    RadioOnNotifyRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    RadioOnNotifyRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    RadioOnNotifyRef desk_capture{};
    RadioOnNotifyRef desktop{};
    /// Index into radio_on_notify_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RadioOnNotifyCase radio_on_notify_cases[] = {
    {"case 0",
     {radio_on_notify_widget, 0},
     {-1, 0},
     1,
     5,
     3,
     {radio_on_notify_owner, 0},
     6,
     13,
     1u,
     {radio_on_notify_widget, 0},
     {radio_on_notify_desk, 0},
     0,
     0},
    {"self",
     {radio_on_notify_widget, 0},
     {radio_on_notify_message, 0},
     1,
     5,
     3,
     {radio_on_notify_owner, 0},
     7,
     939528192,
     1u,
     {radio_on_notify_widget, 0},
     {radio_on_notify_desk, 0},
     0,
     0},
    {"sibling",
     {radio_on_notify_widget, 0},
     {radio_on_notify_message, 0},
     1,
     5,
     3,
     {radio_on_notify_owner, 0},
     7,
     939529216,
     1u,
     {radio_on_notify_widget, 0},
     {radio_on_notify_desk, 0},
     0,
     1},
    {"sibling",
     {radio_on_notify_widget, 0},
     {radio_on_notify_message, 0},
     1,
     5,
     3,
     {radio_on_notify_owner, 0},
     6,
     939529216,
     1u,
     {radio_on_notify_widget, 0},
     {radio_on_notify_desk, 0},
     1,
     0},
    {"sibling",
     {radio_on_notify_widget, 0},
     {radio_on_notify_message, 0},
     2,
     5,
     3,
     {radio_on_notify_owner, 0},
     7,
     939529216,
     1u,
     {radio_on_notify_widget, 0},
     {radio_on_notify_desk, 0},
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadioOnNotifyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadioOnNotifyChange radio_on_notify_changes[] = {
    {radio_on_notify_widget, 60, 0x02},
};
// End of reference cases tvkmnqkxzm.

// Reference cases, generated: set tzvvnvsrjz, 4 cases. Do not edit by hand.
enum RadioSelectBuffer : int8_t {
    radio_select_widget,
    radio_select_message,
    radio_select_desk,
    radio_select_owner,
    radio_select_sibling,
    radio_select_list,
    radio_select_table,
    radio_select_sounds,
    radio_select_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioSelectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioSelectCase {
    RadioSelectRef self{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    RadioSelectRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    RadioSelectRef desk_capture{};
    RadioSelectRef desktop{};
    /// Index into radio_select_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioSelectCase radio_select_cases[] = {
    {{radio_select_widget, 0},
     1,
     5,
     3,
     {radio_select_owner, 0},
     6,
     13,
     1u,
     {radio_select_widget, 0},
     {radio_select_desk, 0},
     0,
     3},
    {{radio_select_widget, 0},
     4,
     5,
     3,
     {radio_select_owner, 0},
     6,
     13,
     1u,
     {radio_select_widget, 0},
     {radio_select_desk, 0},
     3,
     3},
    {{radio_select_widget, 0},
     2,
     5,
     3,
     {-1, 0},
     6,
     13,
     1u,
     {radio_select_widget, 0},
     {radio_select_desk, 0},
     6,
     1},
    {{radio_select_widget, 0},
     1,
     2,
     3,
     {radio_select_owner, 0},
     6,
     13,
     1u,
     {radio_select_widget, 0},
     {radio_select_desk, 0},
     7,
     3},
};

enum RadioSelectCalled : uint8_t {
    radio_select_calls_hit,
    radio_select_calls_notice,
    radio_select_calls_sound,
    radio_select_calls_cursor,
    radio_select_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioSelectCall {
    RadioSelectCalled called{};
    uint8_t argument_count{};
    RadioSelectRef arguments[2]{};
    RadioSelectRef result{};
};

inline constexpr RadioSelectCall radio_select_calls[] = {
    {radio_select_calls_notice, 2, {{radio_select_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_select_calls_notice, 2, {{radio_select_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_select_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_select_calls_notice, 2, {{radio_select_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_select_calls_notice, 2, {{radio_select_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_select_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_select_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {radio_select_calls_notice, 2, {{radio_select_owner, 0}, {-2, 0}}, {-1, 0}},
    {radio_select_calls_notice, 2, {{radio_select_sibling, 0}, {-2, 0}}, {-1, 0}},
    {radio_select_calls_sound, 1, {{-1, 72}}, {-1, 0}},
};
// End of reference cases tzvvnvsrjz.

// Reference cases, generated: set mpztkmgnqh, 6 cases. Do not edit by hand.
enum RadioStateIndexBuffer : int8_t { radio_state_index_widget, radio_state_index_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioStateIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioStateIndexCase {
    const char* name{};
    RadioStateIndexRef self{};
    RadioStateIndexRef text{};
    int32_t widget_count{};
    int32_t result{};
};

inline constexpr RadioStateIndexCase radio_state_index_cases[] = {
    {"Disabled", {radio_state_index_widget, 0}, {radio_state_index_word, 0}, 3, 0},
    {"Pressed", {radio_state_index_widget, 0}, {radio_state_index_word, 0}, 3, 1},
    {"Unpressed", {radio_state_index_widget, 0}, {radio_state_index_word, 0}, 3, 2},
    {"disabled", {radio_state_index_widget, 0}, {radio_state_index_word, 0}, 3, -1},
    {"null", {radio_state_index_widget, 0}, {-1, 0}, 3, -1},
    {"Unpressed", {radio_state_index_widget, 0}, {radio_state_index_word, 0}, 2, -1},
};
// End of reference cases mpztkmgnqh.

// Reference cases, generated: set sxvkqggwgs, 6 cases. Do not edit by hand.
enum RadioStateNameBuffer : int8_t { radio_state_name_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioStateNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioStateNameCase {
    RadioStateNameRef self{};
    int32_t index{};
    int32_t widget_count{};
    RadioStateNameRef result{};
};

inline constexpr RadioStateNameCase radio_state_name_cases[] = {
    {{radio_state_name_widget, 0}, -1, 3, {-1, 0}},
    {{radio_state_name_widget, 0}, 0, 3, {-3, 0}},
    {{radio_state_name_widget, 0}, 1, 3, {-3, 0}},
    {{radio_state_name_widget, 0}, 2, 3, {-3, 0}},
    {{radio_state_name_widget, 0}, 3, 3, {-1, 0}},
    {{radio_state_name_widget, 0}, 2, 2, {-1, 0}},
};
// End of reference cases sxvkqggwgs.

// Reference cases, generated: set jvnkvgvxpv, 4 cases. Do not edit by hand.
enum StageIsClassBuffer : int8_t { stage_is_class_widget, stage_is_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageIsClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageIsClassCase {
    const char* name{};
    StageIsClassRef self{};
    StageIsClassRef text{};
    uint8_t result{};
};

inline constexpr StageIsClassCase stage_is_class_cases[] = {
    {"StageBtn", {stage_is_class_widget, 0}, {stage_is_class_word, 0}, 1u},
    {"stagebtn", {stage_is_class_widget, 0}, {stage_is_class_word, 0}, 0u},
    {"StageBtnX", {stage_is_class_widget, 0}, {stage_is_class_word, 0}, 0u},
    {"null", {stage_is_class_widget, 0}, {-1, 0}, 0u},
};
// End of reference cases jvnkvgvxpv.

// Reference cases, generated: set sxrkwkssnv, 16 cases. Do not edit by hand.
enum StageKeyDownBuffer : int8_t {
    stage_key_down_widget,
    stage_key_down_message,
    stage_key_down_desk,
    stage_key_down_owner,
    stage_key_down_sibling,
    stage_key_down_list,
    stage_key_down_table,
    stage_key_down_sounds,
    stage_key_down_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageKeyDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageKeyDownCase {
    StageKeyDownRef self{};
    StageKeyDownRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    StageKeyDownRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    StageKeyDownRef desk_capture{};
    StageKeyDownRef desktop{};
    uint8_t result{};
    /// Index into stage_key_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageKeyDownCase stage_key_down_cases[] = {
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     0,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     0,
     1,
     0,
     2},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     1,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     1,
     1,
     2,
     2},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     2,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     2,
     1,
     4,
     2},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     3,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     3,
     1,
     6,
     2},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     4,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     4,
     1,
     8,
     2},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     2,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     32,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     5,
     1,
     10,
     2},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     2,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     406,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     6,
     0,
     12,
     1},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     2,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     407,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     6,
     0,
     13,
     1},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     2,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     33,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     6,
     0,
     14,
     1},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     3,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     12,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     0u,
     6,
     0,
     15,
     1},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     2,
     5,
     3,
     {stage_key_down_owner, 0},
     7,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     0u,
     6,
     0,
     16,
     1},
    {{stage_key_down_widget, 0},
     {-1, 0},
     3,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     0u,
     6,
     0,
     17,
     0},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     1,
     2,
     3,
     {stage_key_down_owner, 0},
     6,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     6,
     0,
     17,
     2},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     2147483647,
     5,
     3,
     {stage_key_down_owner, 0},
     6,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     6,
     0,
     19,
     2},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     2,
     4,
     3,
     {stage_key_down_owner, 0},
     6,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     6,
     1,
     21,
     2},
    {{stage_key_down_widget, 0},
     {stage_key_down_message, 0},
     3,
     4,
     3,
     {stage_key_down_owner, 0},
     6,
     13,
     1u,
     {stage_key_down_widget, 0},
     {stage_key_down_desk, 0},
     1u,
     7,
     1,
     23,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StageKeyDownChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StageKeyDownChange stage_key_down_changes[] = {
    {stage_key_down_widget, 60, 0x01},
    {stage_key_down_widget, 60, 0x02},
    {stage_key_down_widget, 60, 0x03},
    {stage_key_down_widget, 60, 0x04},
    {stage_key_down_widget, 60, 0x02},
    {stage_key_down_widget, 60, 0x03},
    {stage_key_down_widget, 60, 0x03},
    {stage_key_down_widget, 60, 0x02},
};

enum StageKeyDownCalled : uint8_t {
    stage_key_down_calls_hit,
    stage_key_down_calls_notice,
    stage_key_down_calls_sound,
    stage_key_down_calls_cursor,
    stage_key_down_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageKeyDownCall {
    StageKeyDownCalled called{};
    uint8_t argument_count{};
    StageKeyDownRef arguments[2]{};
    StageKeyDownRef result{};
};

inline constexpr StageKeyDownCall stage_key_down_calls[] = {
    {stage_key_down_calls_notice, 2, {{stage_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_key_down_calls_notice, 2, {{stage_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_key_down_calls_notice, 2, {{stage_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_key_down_calls_notice, 2, {{stage_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_key_down_calls_notice, 2, {{stage_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_key_down_calls_notice, 2, {{stage_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_key_down_calls_forward,
     2,
     {{stage_key_down_owner, 0}, {stage_key_down_message, 0}},
     {-1, 1}},
    {stage_key_down_calls_forward,
     2,
     {{stage_key_down_owner, 0}, {stage_key_down_message, 0}},
     {-1, 1}},
    {stage_key_down_calls_forward,
     2,
     {{stage_key_down_owner, 0}, {stage_key_down_message, 0}},
     {-1, 1}},
    {stage_key_down_calls_forward,
     2,
     {{stage_key_down_owner, 0}, {stage_key_down_message, 0}},
     {-1, 0}},
    {stage_key_down_calls_forward,
     2,
     {{stage_key_down_owner, 0}, {stage_key_down_message, 0}},
     {-1, 0}},
    {stage_key_down_calls_notice, 2, {{stage_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_key_down_calls_notice, 2, {{stage_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_key_down_calls_notice, 2, {{stage_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_key_down_calls_notice, 2, {{stage_key_down_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_key_down_calls_sound, 1, {{-1, 72}}, {-1, 0}},
};
// End of reference cases sxrkwkssnv.

// Reference cases, generated: set qtzvgwxpph, 7 cases. Do not edit by hand.
enum StageLeftDownBuffer : int8_t {
    stage_left_down_widget,
    stage_left_down_message,
    stage_left_down_desk,
    stage_left_down_owner,
    stage_left_down_sibling,
    stage_left_down_list,
    stage_left_down_table,
    stage_left_down_sounds,
    stage_left_down_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageLeftDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageLeftDownCase {
    StageLeftDownRef self{};
    StageLeftDownRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    StageLeftDownRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    StageLeftDownRef desk_capture{};
    StageLeftDownRef desktop{};
    uint8_t result{};
    /// Index into stage_left_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_left_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageLeftDownCase stage_left_down_cases[] = {
    {{stage_left_down_widget, 0},
     {stage_left_down_message, 0},
     0,
     5,
     3,
     {stage_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {stage_left_down_desk, 0},
     1u,
     0,
     0,
     0,
     1},
    {{stage_left_down_widget, 0},
     {stage_left_down_message, 0},
     1,
     5,
     3,
     {stage_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {stage_left_down_desk, 0},
     1u,
     0,
     0,
     1,
     0},
    {{stage_left_down_widget, 0},
     {stage_left_down_message, 0},
     2,
     5,
     3,
     {stage_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {stage_left_down_desk, 0},
     1u,
     0,
     5,
     1,
     1},
    {{stage_left_down_widget, 0},
     {stage_left_down_message, 0},
     3,
     5,
     3,
     {stage_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {stage_left_down_desk, 0},
     1u,
     5,
     4,
     2,
     1},
    {{stage_left_down_widget, 0},
     {stage_left_down_message, 0},
     4,
     5,
     3,
     {stage_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {stage_left_down_desk, 0},
     1u,
     9,
     5,
     3,
     1},
    {{stage_left_down_widget, 0},
     {stage_left_down_message, 0},
     0,
     0,
     3,
     {stage_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {stage_left_down_desk, 0},
     1u,
     14,
     0,
     4,
     1},
    {{stage_left_down_widget, 0},
     {stage_left_down_message, 0},
     3,
     3,
     3,
     {stage_left_down_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {stage_left_down_desk, 0},
     1u,
     14,
     4,
     5,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StageLeftDownChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StageLeftDownChange stage_left_down_changes[] = {
    {stage_left_down_widget, 60, 0x01},
    {stage_left_down_widget, 121, 0x02},
    {stage_left_down_widget, 125, 0x70},
    {stage_left_down_desk, 21, 0x10},
    {stage_left_down_desk, 23, 0x38},
    {stage_left_down_widget, 60, 0x01},
    {stage_left_down_widget, 125, 0x71},
    {stage_left_down_desk, 21, 0x10},
    {stage_left_down_desk, 23, 0x38},
    {stage_left_down_widget, 60, 0x01},
    {stage_left_down_widget, 121, 0x04},
    {stage_left_down_widget, 125, 0x72},
    {stage_left_down_desk, 21, 0x10},
    {stage_left_down_desk, 23, 0x38},
    {stage_left_down_widget, 60, 0x01},
    {stage_left_down_widget, 125, 0x71},
    {stage_left_down_desk, 21, 0x10},
    {stage_left_down_desk, 23, 0x38},
};

enum StageLeftDownCalled : uint8_t {
    stage_left_down_calls_hit,
    stage_left_down_calls_notice,
    stage_left_down_calls_sound,
    stage_left_down_calls_cursor,
    stage_left_down_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageLeftDownCall {
    StageLeftDownCalled called{};
    uint8_t argument_count{};
    StageLeftDownRef arguments[1]{};
    StageLeftDownRef result{};
};

inline constexpr StageLeftDownCall stage_left_down_calls[] = {
    {stage_left_down_calls_sound, 1, {{-1, 70}}, {-1, 0}},
    {stage_left_down_calls_sound, 1, {{-1, 71}}, {-1, 0}},
    {stage_left_down_calls_sound, 1, {{-1, 71}}, {-1, 0}},
    {stage_left_down_calls_sound, 1, {{-1, 71}}, {-1, 0}},
    {stage_left_down_calls_sound, 1, {{-1, 70}}, {-1, 0}},
    {stage_left_down_calls_sound, 1, {{-1, 71}}, {-1, 0}},
};
// End of reference cases qtzvgwxpph.

// Reference cases, generated: set trhspmmgyq, 10 cases. Do not edit by hand.
enum StageLeftUpBuffer : int8_t {
    stage_left_up_widget,
    stage_left_up_message,
    stage_left_up_desk,
    stage_left_up_owner,
    stage_left_up_sibling,
    stage_left_up_list,
    stage_left_up_table,
    stage_left_up_sounds,
    stage_left_up_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageLeftUpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageLeftUpCase {
    StageLeftUpRef self{};
    StageLeftUpRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    StageLeftUpRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    StageLeftUpRef desk_capture{};
    StageLeftUpRef desktop{};
    uint8_t result{};
    /// Index into stage_left_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_left_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageLeftUpCase stage_left_up_cases[] = {
    {{stage_left_up_widget, 0},
     {stage_left_up_message, 0},
     0,
     5,
     3,
     {stage_left_up_owner, 0},
     6,
     13,
     1u,
     {stage_left_up_widget, 0},
     {stage_left_up_desk, 0},
     1u,
     0,
     2,
     0,
     0},
    {{stage_left_up_widget, 0},
     {stage_left_up_message, 0},
     1,
     5,
     3,
     {stage_left_up_owner, 0},
     6,
     13,
     1u,
     {stage_left_up_widget, 0},
     {stage_left_up_desk, 0},
     1u,
     2,
     3,
     0,
     3},
    {{stage_left_up_widget, 0},
     {stage_left_up_message, 0},
     2,
     5,
     3,
     {stage_left_up_owner, 0},
     6,
     13,
     1u,
     {stage_left_up_widget, 0},
     {stage_left_up_desk, 0},
     1u,
     5,
     3,
     3,
     3},
    {{stage_left_up_widget, 0},
     {stage_left_up_message, 0},
     3,
     5,
     3,
     {stage_left_up_owner, 0},
     6,
     13,
     1u,
     {stage_left_up_widget, 0},
     {stage_left_up_desk, 0},
     1u,
     8,
     3,
     6,
     3},
    {{stage_left_up_widget, 0},
     {stage_left_up_message, 0},
     4,
     5,
     3,
     {stage_left_up_owner, 0},
     6,
     13,
     1u,
     {stage_left_up_widget, 0},
     {stage_left_up_desk, 0},
     1u,
     11,
     2,
     9,
     3},
    {{stage_left_up_widget, 0},
     {stage_left_up_message, 0},
     1,
     5,
     3,
     {stage_left_up_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {stage_left_up_desk, 0},
     1u,
     13,
     1,
     12,
     3},
    {{stage_left_up_widget, 0},
     {stage_left_up_message, 0},
     1,
     5,
     3,
     {stage_left_up_owner, 0},
     6,
     13,
     1u,
     {stage_left_up_widget, 0},
     {stage_left_up_desk, 0},
     1u,
     14,
     3,
     15,
     1},
    {{stage_left_up_widget, 0},
     {stage_left_up_message, 0},
     2,
     5,
     3,
     {stage_left_up_owner, 0},
     6,
     13,
     1u,
     {stage_left_up_widget, 0},
     {stage_left_up_desk, 0},
     1u,
     17,
     3,
     16,
     1},
    {{stage_left_up_widget, 0},
     {-1, 0},
     1,
     5,
     3,
     {stage_left_up_owner, 0},
     6,
     13,
     1u,
     {stage_left_up_widget, 0},
     {stage_left_up_desk, 0},
     0u,
     20,
     0,
     17,
     0},
    {{stage_left_up_widget, 0},
     {stage_left_up_message, 0},
     1,
     5,
     4,
     {stage_left_up_owner, 0},
     6,
     13,
     1u,
     {stage_left_up_widget, 0},
     {stage_left_up_desk, 0},
     1u,
     20,
     3,
     17,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StageLeftUpChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StageLeftUpChange stage_left_up_changes[] = {
    {stage_left_up_desk, 21, 0x00},   {stage_left_up_desk, 23, 0x00},
    {stage_left_up_widget, 60, 0x04}, {stage_left_up_desk, 21, 0x00},
    {stage_left_up_desk, 23, 0x00},   {stage_left_up_widget, 60, 0x04},
    {stage_left_up_desk, 21, 0x00},   {stage_left_up_desk, 23, 0x00},
    {stage_left_up_widget, 60, 0x04}, {stage_left_up_desk, 21, 0x00},
    {stage_left_up_desk, 23, 0x00},   {stage_left_up_desk, 21, 0x00},
    {stage_left_up_desk, 23, 0x00},   {stage_left_up_widget, 60, 0x04},
    {stage_left_up_widget, 60, 0x03}, {stage_left_up_desk, 21, 0x00},
    {stage_left_up_desk, 23, 0x00},   {stage_left_up_widget, 60, 0x03},
    {stage_left_up_desk, 21, 0x00},   {stage_left_up_desk, 23, 0x00},
    {stage_left_up_widget, 60, 0x02}, {stage_left_up_desk, 21, 0x00},
    {stage_left_up_desk, 23, 0x00},
};

enum StageLeftUpCalled : uint8_t {
    stage_left_up_calls_hit,
    stage_left_up_calls_notice,
    stage_left_up_calls_sound,
    stage_left_up_calls_cursor,
    stage_left_up_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageLeftUpCall {
    StageLeftUpCalled called{};
    uint8_t argument_count{};
    StageLeftUpRef arguments[3]{};
    StageLeftUpRef result{};
};

inline constexpr StageLeftUpCall stage_left_up_calls[] = {
    {stage_left_up_calls_hit, 3, {{stage_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_left_up_calls_notice, 2, {{stage_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_left_up_calls_hit, 3, {{stage_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_left_up_calls_notice, 2, {{stage_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_left_up_calls_hit, 3, {{stage_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_left_up_calls_notice, 2, {{stage_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_left_up_calls_hit, 3, {{stage_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_left_up_calls_notice, 2, {{stage_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_left_up_calls_hit, 3, {{stage_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_left_up_calls_notice, 2, {{stage_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
    {stage_left_up_calls_hit, 3, {{stage_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {stage_left_up_calls_hit, 3, {{stage_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {stage_left_up_calls_hit, 3, {{stage_left_up_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_left_up_calls_notice, 2, {{stage_left_up_owner, 0}, {-2, 0}}, {-1, 0}},
    {stage_left_up_calls_sound, 1, {{-1, 72}}, {-1, 0}},
};
// End of reference cases trhspmmgyq.

// Reference cases, generated: set ssnrznqvjx, 16 cases. Do not edit by hand.
enum StageMouseMoveBuffer : int8_t {
    stage_mouse_move_widget,
    stage_mouse_move_message,
    stage_mouse_move_desk,
    stage_mouse_move_owner,
    stage_mouse_move_sibling,
    stage_mouse_move_list,
    stage_mouse_move_table,
    stage_mouse_move_sounds,
    stage_mouse_move_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageMouseMoveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageMouseMoveCase {
    StageMouseMoveRef self{};
    StageMouseMoveRef event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    StageMouseMoveRef widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    StageMouseMoveRef desk_capture{};
    StageMouseMoveRef desktop{};
    uint8_t result{};
    /// Index into stage_mouse_move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_mouse_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageMouseMoveCase stage_mouse_move_cases[] = {
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     0,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     0,
     1,
     0,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     0,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     1,
     1,
     2,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     1,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     2,
     0,
     4,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     1,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     2,
     1,
     6,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     2,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     3,
     1,
     8,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     2,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     4,
     1,
     10,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     3,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     5,
     1,
     12,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     3,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     6,
     0,
     14,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     4,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     6,
     1,
     16,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     4,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     7,
     1,
     18,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     3,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {stage_mouse_move_desk, 0},
     1u,
     8,
     0,
     20,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     3,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {-1, 0},
     {stage_mouse_move_desk, 0},
     1u,
     8,
     0,
     22,
     1},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     3,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     4u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     8,
     0,
     23,
     1},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     4,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     16u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     8,
     1,
     24,
     2},
    {{stage_mouse_move_widget, 0},
     {stage_mouse_move_message, 0},
     3,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     2u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     1u,
     9,
     1,
     26,
     2},
    {{stage_mouse_move_widget, 0},
     {-1, 0},
     4,
     5,
     3,
     {stage_mouse_move_owner, 0},
     6,
     13,
     1u,
     {stage_mouse_move_widget, 0},
     {stage_mouse_move_desk, 0},
     0u,
     10,
     0,
     28,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StageMouseMoveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StageMouseMoveChange stage_mouse_move_changes[] = {
    {stage_mouse_move_widget, 60, 0x01},
    {stage_mouse_move_widget, 60, 0x03},
    {stage_mouse_move_widget, 60, 0x03},
    {stage_mouse_move_widget, 60, 0x01},
    {stage_mouse_move_widget, 60, 0x03},
    {stage_mouse_move_widget, 60, 0x01},
    {stage_mouse_move_widget, 60, 0x01},
    {stage_mouse_move_widget, 60, 0x03},
    {stage_mouse_move_widget, 60, 0x01},
    {stage_mouse_move_widget, 60, 0x01},
};

enum StageMouseMoveCalled : uint8_t {
    stage_mouse_move_calls_hit,
    stage_mouse_move_calls_notice,
    stage_mouse_move_calls_sound,
    stage_mouse_move_calls_cursor,
    stage_mouse_move_calls_forward
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageMouseMoveCall {
    StageMouseMoveCalled called{};
    uint8_t argument_count{};
    StageMouseMoveRef arguments[3]{};
    StageMouseMoveRef result{};
};

inline constexpr StageMouseMoveCall stage_mouse_move_calls[] = {
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
    {stage_mouse_move_calls_hit, 3, {{stage_mouse_move_widget, 0}, {-1, 17}, {-1, 29}}, {-1, 1}},
    {stage_mouse_move_calls_cursor, 1, {{-1, 47}}, {-1, 0}},
};
// End of reference cases ssnrznqvjx.

// Reference cases, generated: set tkwstzsjrr, 14 cases. Do not edit by hand.
enum StageStateIndexBuffer : int8_t { stage_state_index_widget, stage_state_index_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageStateIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageStateIndexCase {
    const char* name{};
    StageStateIndexRef self{};
    StageStateIndexRef text{};
    int32_t widget_count{};
    int32_t result{};
};

inline constexpr StageStateIndexCase stage_state_index_cases[] = {
    {"Disabled", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 0},
    {"Pressed", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 1},
    {"First", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 2},
    {"Stage2", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 3},
    {"Stage3", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 4},
    {"Stage4", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 5},
    {"Stage5", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 6},
    {"Stage6", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 7},
    {"Stage7", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 8},
    {"Stage8", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 9},
    {"Stage9", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, 10},
    {"disabled", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 11, -1},
    {"null", {stage_state_index_widget, 0}, {-1, 0}, 11, -1},
    {"Stage9", {stage_state_index_widget, 0}, {stage_state_index_word, 0}, 10, -1},
};
// End of reference cases tkwstzsjrr.

// Reference cases, generated: set rmptzgnzkg, 14 cases. Do not edit by hand.
enum StageStateNameBuffer : int8_t { stage_state_name_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageStateNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageStateNameCase {
    StageStateNameRef self{};
    int32_t index{};
    int32_t widget_count{};
    StageStateNameRef result{};
};

inline constexpr StageStateNameCase stage_state_name_cases[] = {
    {{stage_state_name_widget, 0}, -1, 11, {-1, 0}},
    {{stage_state_name_widget, 0}, 0, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 1, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 2, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 3, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 4, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 5, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 6, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 7, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 8, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 9, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 10, 11, {-3, 0}},
    {{stage_state_name_widget, 0}, 11, 11, {-1, 0}},
    {{stage_state_name_widget, 0}, 10, 10, {-1, 0}},
};
// End of reference cases rmptzgnzkg.

// Reference cases, generated: set xzgjynkrxs, 1 case. Do not edit by hand.
enum StaticCreateBuffer : int8_t { static_create_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StaticCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StaticCreateCase {
    StaticCreateRef self{};
    StaticCreateRef result{};
    /// Index into static_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into static_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StaticCreateCase static_create_cases[] = {
    {{static_create_widget, 0}, {static_create_widget, 0}, 0, 4, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StaticCreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StaticCreateChange static_create_changes[] = {
    {static_create_widget, 0, 0xe8},
    {static_create_widget, 1, 0x4a},
    {static_create_widget, 2, 0x5f},
    {static_create_widget, 21, 0x00},
};

enum StaticCreateCalled : uint8_t {
    static_create_calls_base,
    static_create_calls_count,
    static_create_calls_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StaticCreateCall {
    StaticCreateCalled called{};
    uint8_t argument_count{};
    StaticCreateRef arguments[1]{};
    StaticCreateRef result{};
};

inline constexpr StaticCreateCall static_create_calls[] = {
    {static_create_calls_base, 1, {{static_create_widget, 0}}, {static_create_widget, 0}},
};
// End of reference cases xzgjynkrxs.

// Reference cases, generated: set tyyjrhnmrz, 4 cases. Do not edit by hand.
enum StaticIsClassBuffer : int8_t { static_is_class_widget, static_is_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StaticIsClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StaticIsClassCase {
    const char* name{};
    StaticIsClassRef self{};
    StaticIsClassRef text{};
    uint8_t result{};
};

inline constexpr StaticIsClassCase static_is_class_cases[] = {
    {"Static", {static_is_class_widget, 0}, {static_is_class_word, 0}, 1u},
    {"static", {static_is_class_widget, 0}, {static_is_class_word, 0}, 0u},
    {"StaticX", {static_is_class_widget, 0}, {static_is_class_word, 0}, 0u},
    {"null", {static_is_class_widget, 0}, {-1, 0}, 0u},
};
// End of reference cases tyyjrhnmrz.

// Reference cases, generated: set wkpmhjmnvq, 2 cases. Do not edit by hand.
enum StaticSetCaptionBuffer : int8_t { static_set_caption_widget, static_set_caption_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StaticSetCaptionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StaticSetCaptionCase {
    StaticSetCaptionRef self{};
    StaticSetCaptionRef text{};
    int32_t style{};
    /// Index into static_set_caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StaticSetCaptionCase static_set_caption_cases[] = {
    {{static_set_caption_widget, 0}, {static_set_caption_word, 0}, 37, 0, 2},
    {{static_set_caption_widget, 0}, {-1, 0}, 37, 2, 2},
};

enum StaticSetCaptionCalled : uint8_t { static_set_caption_calls_caption };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StaticSetCaptionCall {
    StaticSetCaptionCalled called{};
    uint8_t argument_count{};
    StaticSetCaptionRef arguments[4]{};
    StaticSetCaptionRef result{};
};

inline constexpr StaticSetCaptionCall static_set_caption_calls[] = {
    {static_set_caption_calls_caption,
     4,
     {{static_set_caption_widget, 0}, {-1, 0}, {static_set_caption_word, 0}, {-1, 37}},
     {-1, 0}},
    {static_set_caption_calls_caption,
     4,
     {{static_set_caption_widget, 0}, {-1, 1}, {static_set_caption_word, 0}, {-1, 37}},
     {-1, 0}},
    {static_set_caption_calls_caption,
     4,
     {{static_set_caption_widget, 0}, {-1, 0}, {-1, 0}, {-1, 37}},
     {-1, 0}},
    {static_set_caption_calls_caption,
     4,
     {{static_set_caption_widget, 0}, {-1, 1}, {-1, 0}, {-1, 37}},
     {-1, 0}},
};
// End of reference cases wkpmhjmnvq.

/// The code and value carried by each notice in call order. The source is the control.
struct Notice {
    int32_t code{};
    int32_t value{};
};

constexpr Notice button_key_down_notices[] = {{1, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}};
constexpr Notice check_box_key_down_notices[] = {
    {1, 0}, {1, 1}, {1, 0}, {1, 1}, {1, 0}, {1, 0}, {1, 0}
};
constexpr Notice check_box_left_up_notices[] = {{1, 1}, {1, 0}, {1, 0}, {1, 1}, {1, 1}, {1, 1}};
constexpr Notice check_box_notify_notices[] = {{1, 0}, {1, 1}, {1, 0}};
constexpr Notice radio_key_down_notices[] = {
    {1, 0}, {7, 0}, {1, 0}, {7, 0}, {1, 0}, {7, 0}, {1, 0}, {7, 0}, {1, 0}, {7, 0}
};
constexpr Notice radio_left_up_notices[] = {
    {1, 0}, {7, 0}, {1, 0}, {7, 0}, {1, 0}, {7, 0}, {1, 0}, {7, 0}, {1, 0}, {7, 0}
};
constexpr Notice radio_select_notices[] = {{1, 0}, {7, 0}, {1, 0}, {7, 0}, {1, 0}, {7, 0}};
constexpr Notice stage_key_down_notices[] = {
    {1, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}
};
constexpr Notice stage_left_up_notices[] = {{1, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}};
} // namespace control_cases

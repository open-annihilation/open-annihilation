// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reference inputs, state changes and service calls for the standard controls.
#pragma once
#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace control_cases {

inline constexpr oa::test::ReferenceCases control_cases_file{
    "src/ui/toolkit/tests/cases/control_cases.txt"
};

enum ButtonCreateBuffer : int8_t { button_create_widget };

struct ButtonCreateCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into button_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ButtonCreateCalled : uint8_t {
    button_create_calls_base,
    button_create_calls_count,
    button_create_calls_state
};

inline const auto& button_create_cases =
    control_cases_file.cases<ButtonCreateCase, 1>("button_create");
inline const auto& button_create_changes = control_cases_file.changes<3>("button_create");
inline const auto& button_create_calls =
    control_cases_file.calls<ButtonCreateCalled, 2, 3>("button_create");

enum ButtonIsClassBuffer : int8_t { button_is_class_widget, button_is_class_word };

struct ButtonIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& button_is_class_cases =
    control_cases_file.cases<ButtonIsClassCase, 4>("button_is_class");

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

struct ButtonKeyDownCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into button_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ButtonKeyDownCalled : uint8_t {
    button_key_down_calls_hit,
    button_key_down_calls_notice,
    button_key_down_calls_sound,
    button_key_down_calls_cursor,
    button_key_down_calls_forward
};

inline const auto& button_key_down_cases =
    control_cases_file.cases<ButtonKeyDownCase, 12>("button_key_down");
inline const auto& button_key_down_calls =
    control_cases_file.calls<ButtonKeyDownCalled, 2, 17>("button_key_down");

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

struct ButtonLeftDownCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into button_left_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_left_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ButtonLeftDownCalled : uint8_t {
    button_left_down_calls_hit,
    button_left_down_calls_notice,
    button_left_down_calls_sound,
    button_left_down_calls_cursor,
    button_left_down_calls_forward
};

inline const auto& button_left_down_cases =
    control_cases_file.cases<ButtonLeftDownCase, 6>("button_left_down");
inline const auto& button_left_down_changes = control_cases_file.changes<9>("button_left_down");
inline const auto& button_left_down_calls =
    control_cases_file.calls<ButtonLeftDownCalled, 1, 5>("button_left_down");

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

struct ButtonMouseMoveCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into button_mouse_move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_mouse_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ButtonMouseMoveCalled : uint8_t {
    button_mouse_move_calls_hit,
    button_mouse_move_calls_notice,
    button_mouse_move_calls_sound,
    button_mouse_move_calls_cursor,
    button_mouse_move_calls_forward
};

inline const auto& button_mouse_move_cases =
    control_cases_file.cases<ButtonMouseMoveCase, 16>("button_mouse_move");
inline const auto& button_mouse_move_changes = control_cases_file.changes<12>("button_mouse_move");
inline const auto& button_mouse_move_calls =
    control_cases_file.calls<ButtonMouseMoveCalled, 3, 27>("button_mouse_move");

enum ButtonSetCaptionBuffer : int8_t { button_set_caption_widget, button_set_caption_word };

struct ButtonSetCaptionCase {
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t style{};
    /// Index into button_set_caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ButtonSetCaptionCalled : uint8_t { button_set_caption_calls_caption };

inline const auto& button_set_caption_cases =
    control_cases_file.cases<ButtonSetCaptionCase, 2>("button_set_caption");
inline const auto& button_set_caption_calls =
    control_cases_file.calls<ButtonSetCaptionCalled, 4, 4>("button_set_caption");

enum ButtonStateIndexBuffer : int8_t { button_state_index_widget, button_state_index_word };

struct ButtonStateIndexCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t widget_count{};
    int32_t result{};
};

inline const auto& button_state_index_cases =
    control_cases_file.cases<ButtonStateIndexCase, 6>("button_state_index");

enum ButtonStateNameBuffer : int8_t { button_state_name_widget };

struct ButtonStateNameCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t widget_count{};
    oa::test::Ref result{};
};

inline const auto& button_state_name_cases =
    control_cases_file.cases<ButtonStateNameCase, 6>("button_state_name");

enum CheckBoxCreateBuffer : int8_t { check_box_create_widget };

struct CheckBoxCreateCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into check_box_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CheckBoxCreateCalled : uint8_t {
    check_box_create_calls_base,
    check_box_create_calls_count,
    check_box_create_calls_state
};

inline const auto& check_box_create_cases =
    control_cases_file.cases<CheckBoxCreateCase, 1>("check_box_create");
inline const auto& check_box_create_changes = control_cases_file.changes<7>("check_box_create");
inline const auto& check_box_create_calls =
    control_cases_file.calls<CheckBoxCreateCalled, 2, 3>("check_box_create");

enum CheckBoxIsClassBuffer : int8_t { check_box_is_class_widget, check_box_is_class_word };

struct CheckBoxIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& check_box_is_class_cases =
    control_cases_file.cases<CheckBoxIsClassCase, 4>("check_box_is_class");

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

struct CheckBoxKeyDownCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into check_box_key_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CheckBoxKeyDownCalled : uint8_t {
    check_box_key_down_calls_hit,
    check_box_key_down_calls_notice,
    check_box_key_down_calls_sound,
    check_box_key_down_calls_cursor,
    check_box_key_down_calls_forward
};

inline const auto& check_box_key_down_cases =
    control_cases_file.cases<CheckBoxKeyDownCase, 12>("check_box_key_down");
inline const auto& check_box_key_down_changes = control_cases_file.changes<6>("check_box_key_down");
inline const auto& check_box_key_down_calls =
    control_cases_file.calls<CheckBoxKeyDownCalled, 2, 11>("check_box_key_down");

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

struct CheckBoxLeftDownCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into check_box_left_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_left_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CheckBoxLeftDownCalled : uint8_t {
    check_box_left_down_calls_hit,
    check_box_left_down_calls_notice,
    check_box_left_down_calls_sound,
    check_box_left_down_calls_cursor,
    check_box_left_down_calls_forward
};

inline const auto& check_box_left_down_cases =
    control_cases_file.cases<CheckBoxLeftDownCase, 6>("check_box_left_down");
inline const auto& check_box_left_down_changes =
    control_cases_file.changes<11>("check_box_left_down");
inline const auto& check_box_left_down_calls =
    control_cases_file.calls<CheckBoxLeftDownCalled, 1, 2>("check_box_left_down");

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

struct CheckBoxLeftUpCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into check_box_left_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_left_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CheckBoxLeftUpCalled : uint8_t {
    check_box_left_up_calls_hit,
    check_box_left_up_calls_notice,
    check_box_left_up_calls_sound,
    check_box_left_up_calls_cursor,
    check_box_left_up_calls_forward
};

inline const auto& check_box_left_up_cases =
    control_cases_file.cases<CheckBoxLeftUpCase, 10>("check_box_left_up");
inline const auto& check_box_left_up_changes = control_cases_file.changes<22>("check_box_left_up");
inline const auto& check_box_left_up_calls =
    control_cases_file.calls<CheckBoxLeftUpCalled, 3, 14>("check_box_left_up");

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

struct CheckBoxMouseMoveCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into check_box_mouse_move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_mouse_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CheckBoxMouseMoveCalled : uint8_t {
    check_box_mouse_move_calls_hit,
    check_box_mouse_move_calls_notice,
    check_box_mouse_move_calls_sound,
    check_box_mouse_move_calls_cursor,
    check_box_mouse_move_calls_forward
};

inline const auto& check_box_mouse_move_cases =
    control_cases_file.cases<CheckBoxMouseMoveCase, 17>("check_box_mouse_move");
inline const auto& check_box_mouse_move_changes =
    control_cases_file.changes<7>("check_box_mouse_move");
inline const auto& check_box_mouse_move_calls =
    control_cases_file.calls<CheckBoxMouseMoveCalled, 3, 30>("check_box_mouse_move");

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

struct CheckBoxNotifyCase {
    oa::test::Ref self{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    /// Index into check_box_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CheckBoxNotifyCalled : uint8_t {
    check_box_notify_calls_hit,
    check_box_notify_calls_notice,
    check_box_notify_calls_sound,
    check_box_notify_calls_cursor,
    check_box_notify_calls_forward
};

inline const auto& check_box_notify_cases =
    control_cases_file.cases<CheckBoxNotifyCase, 4>("check_box_notify");
inline const auto& check_box_notify_calls =
    control_cases_file.calls<CheckBoxNotifyCalled, 2, 3>("check_box_notify");

enum CheckBoxSetCaptionBuffer : int8_t { check_box_set_caption_widget, check_box_set_caption_word };

struct CheckBoxSetCaptionCase {
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t style{};
    /// Index into check_box_set_caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CheckBoxSetCaptionCalled : uint8_t { check_box_set_caption_calls_caption };

inline const auto& check_box_set_caption_cases =
    control_cases_file.cases<CheckBoxSetCaptionCase, 2>("check_box_set_caption");
inline const auto& check_box_set_caption_calls =
    control_cases_file.calls<CheckBoxSetCaptionCalled, 4, 10>("check_box_set_caption");

enum CheckBoxStateIndexBuffer : int8_t { check_box_state_index_widget, check_box_state_index_word };

struct CheckBoxStateIndexCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t widget_count{};
    int32_t result{};
};

inline const auto& check_box_state_index_cases =
    control_cases_file.cases<CheckBoxStateIndexCase, 8>("check_box_state_index");

enum CheckBoxStateNameBuffer : int8_t { check_box_state_name_widget };

struct CheckBoxStateNameCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t widget_count{};
    oa::test::Ref result{};
};

inline const auto& check_box_state_name_cases =
    control_cases_file.cases<CheckBoxStateNameCase, 8>("check_box_state_name");

enum GadgetCreateBuffer : int8_t { gadget_create_widget };

struct GadgetCreateCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into gadget_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into gadget_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GadgetCreateCalled : uint8_t {
    gadget_create_calls_base,
    gadget_create_calls_count,
    gadget_create_calls_state
};

inline const auto& gadget_create_cases =
    control_cases_file.cases<GadgetCreateCase, 1>("gadget_create");
inline const auto& gadget_create_changes = control_cases_file.changes<3>("gadget_create");
inline const auto& gadget_create_calls =
    control_cases_file.calls<GadgetCreateCalled, 1, 1>("gadget_create");

enum GadgetIsClassBuffer : int8_t { gadget_is_class_widget, gadget_is_class_word };

struct GadgetIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& gadget_is_class_cases =
    control_cases_file.cases<GadgetIsClassCase, 4>("gadget_is_class");

enum NoFocusButtonIsClassBuffer : int8_t {
    no_focus_button_is_class_widget,
    no_focus_button_is_class_word
};

struct NoFocusButtonIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& no_focus_button_is_class_cases =
    control_cases_file.cases<NoFocusButtonIsClassCase, 4>("no_focus_button_is_class");

enum ProgressIsClassBuffer : int8_t { progress_is_class_widget, progress_is_class_word };

struct ProgressIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& progress_is_class_cases =
    control_cases_file.cases<ProgressIsClassCase, 4>("progress_is_class");

enum ProgressStateIndexBuffer : int8_t { progress_state_index_widget, progress_state_index_word };

struct ProgressStateIndexCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t widget_count{};
    int32_t result{};
};

inline const auto& progress_state_index_cases =
    control_cases_file.cases<ProgressStateIndexCase, 7>("progress_state_index");

enum ProgressStateNameBuffer : int8_t { progress_state_name_widget };

struct ProgressStateNameCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t widget_count{};
    oa::test::Ref result{};
};

inline const auto& progress_state_name_cases =
    control_cases_file.cases<ProgressStateNameCase, 7>("progress_state_name");

enum RadioButtonCreateBuffer : int8_t { radio_button_create_widget };

struct RadioButtonCreateCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into radio_button_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_button_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadioButtonCreateCalled : uint8_t {
    radio_button_create_calls_base,
    radio_button_create_calls_count,
    radio_button_create_calls_state
};

inline const auto& radio_button_create_cases =
    control_cases_file.cases<RadioButtonCreateCase, 1>("radio_button_create");
inline const auto& radio_button_create_changes =
    control_cases_file.changes<3>("radio_button_create");
inline const auto& radio_button_create_calls =
    control_cases_file.calls<RadioButtonCreateCalled, 2, 3>("radio_button_create");

enum RadioIsClassBuffer : int8_t { radio_is_class_widget, radio_is_class_word };

struct RadioIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& radio_is_class_cases =
    control_cases_file.cases<RadioIsClassCase, 4>("radio_is_class");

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

struct RadioKeyDownCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into radio_key_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadioKeyDownCalled : uint8_t {
    radio_key_down_calls_hit,
    radio_key_down_calls_notice,
    radio_key_down_calls_sound,
    radio_key_down_calls_cursor,
    radio_key_down_calls_forward
};

inline const auto& radio_key_down_cases =
    control_cases_file.cases<RadioKeyDownCase, 12>("radio_key_down");
inline const auto& radio_key_down_changes = control_cases_file.changes<5>("radio_key_down");
inline const auto& radio_key_down_calls =
    control_cases_file.calls<RadioKeyDownCalled, 2, 21>("radio_key_down");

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

struct RadioLeftDownCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into radio_left_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_left_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadioLeftDownCalled : uint8_t {
    radio_left_down_calls_hit,
    radio_left_down_calls_notice,
    radio_left_down_calls_sound,
    radio_left_down_calls_cursor,
    radio_left_down_calls_forward
};

inline const auto& radio_left_down_cases =
    control_cases_file.cases<RadioLeftDownCase, 6>("radio_left_down");
inline const auto& radio_left_down_changes = control_cases_file.changes<9>("radio_left_down");
inline const auto& radio_left_down_calls =
    control_cases_file.calls<RadioLeftDownCalled, 1, 5>("radio_left_down");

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

struct RadioLeftUpCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into radio_left_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_left_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadioLeftUpCalled : uint8_t {
    radio_left_up_calls_hit,
    radio_left_up_calls_notice,
    radio_left_up_calls_sound,
    radio_left_up_calls_cursor,
    radio_left_up_calls_forward
};

inline const auto& radio_left_up_cases =
    control_cases_file.cases<RadioLeftUpCase, 10>("radio_left_up");
inline const auto& radio_left_up_changes = control_cases_file.changes<14>("radio_left_up");
inline const auto& radio_left_up_calls =
    control_cases_file.calls<RadioLeftUpCalled, 3, 23>("radio_left_up");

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

struct RadioMouseMoveCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into radio_mouse_move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_mouse_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadioMouseMoveCalled : uint8_t {
    radio_mouse_move_calls_hit,
    radio_mouse_move_calls_notice,
    radio_mouse_move_calls_sound,
    radio_mouse_move_calls_cursor,
    radio_mouse_move_calls_forward
};

inline const auto& radio_mouse_move_cases =
    control_cases_file.cases<RadioMouseMoveCase, 16>("radio_mouse_move");
inline const auto& radio_mouse_move_changes = control_cases_file.changes<12>("radio_mouse_move");
inline const auto& radio_mouse_move_calls =
    control_cases_file.calls<RadioMouseMoveCalled, 3, 27>("radio_mouse_move");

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

struct RadioOnNotifyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    /// Index into radio_on_notify_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& radio_on_notify_cases =
    control_cases_file.cases<RadioOnNotifyCase, 5>("radio_on_notify");
inline const auto& radio_on_notify_changes = control_cases_file.changes<1>("radio_on_notify");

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

struct RadioSelectCase {
    oa::test::Ref self{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    /// Index into radio_select_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadioSelectCalled : uint8_t {
    radio_select_calls_hit,
    radio_select_calls_notice,
    radio_select_calls_sound,
    radio_select_calls_cursor,
    radio_select_calls_forward
};

inline const auto& radio_select_cases =
    control_cases_file.cases<RadioSelectCase, 4>("radio_select");
inline const auto& radio_select_calls =
    control_cases_file.calls<RadioSelectCalled, 2, 10>("radio_select");

enum RadioStateIndexBuffer : int8_t { radio_state_index_widget, radio_state_index_word };

struct RadioStateIndexCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t widget_count{};
    int32_t result{};
};

inline const auto& radio_state_index_cases =
    control_cases_file.cases<RadioStateIndexCase, 6>("radio_state_index");

enum RadioStateNameBuffer : int8_t { radio_state_name_widget };

struct RadioStateNameCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t widget_count{};
    oa::test::Ref result{};
};

inline const auto& radio_state_name_cases =
    control_cases_file.cases<RadioStateNameCase, 6>("radio_state_name");

enum StageIsClassBuffer : int8_t { stage_is_class_widget, stage_is_class_word };

struct StageIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& stage_is_class_cases =
    control_cases_file.cases<StageIsClassCase, 4>("stage_is_class");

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

struct StageKeyDownCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into stage_key_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StageKeyDownCalled : uint8_t {
    stage_key_down_calls_hit,
    stage_key_down_calls_notice,
    stage_key_down_calls_sound,
    stage_key_down_calls_cursor,
    stage_key_down_calls_forward
};

inline const auto& stage_key_down_cases =
    control_cases_file.cases<StageKeyDownCase, 16>("stage_key_down");
inline const auto& stage_key_down_changes = control_cases_file.changes<8>("stage_key_down");
inline const auto& stage_key_down_calls =
    control_cases_file.calls<StageKeyDownCalled, 2, 25>("stage_key_down");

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

struct StageLeftDownCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into stage_left_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_left_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StageLeftDownCalled : uint8_t {
    stage_left_down_calls_hit,
    stage_left_down_calls_notice,
    stage_left_down_calls_sound,
    stage_left_down_calls_cursor,
    stage_left_down_calls_forward
};

inline const auto& stage_left_down_cases =
    control_cases_file.cases<StageLeftDownCase, 7>("stage_left_down");
inline const auto& stage_left_down_changes = control_cases_file.changes<18>("stage_left_down");
inline const auto& stage_left_down_calls =
    control_cases_file.calls<StageLeftDownCalled, 1, 6>("stage_left_down");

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

struct StageLeftUpCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into stage_left_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_left_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StageLeftUpCalled : uint8_t {
    stage_left_up_calls_hit,
    stage_left_up_calls_notice,
    stage_left_up_calls_sound,
    stage_left_up_calls_cursor,
    stage_left_up_calls_forward
};

inline const auto& stage_left_up_cases =
    control_cases_file.cases<StageLeftUpCase, 10>("stage_left_up");
inline const auto& stage_left_up_changes = control_cases_file.changes<23>("stage_left_up");
inline const auto& stage_left_up_calls =
    control_cases_file.calls<StageLeftUpCalled, 3, 20>("stage_left_up");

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

struct StageMouseMoveCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_parent{};
    int32_t message_code{};
    int32_t message_key{};
    uint32_t message_buttons{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into stage_mouse_move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_mouse_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StageMouseMoveCalled : uint8_t {
    stage_mouse_move_calls_hit,
    stage_mouse_move_calls_notice,
    stage_mouse_move_calls_sound,
    stage_mouse_move_calls_cursor,
    stage_mouse_move_calls_forward
};

inline const auto& stage_mouse_move_cases =
    control_cases_file.cases<StageMouseMoveCase, 16>("stage_mouse_move");
inline const auto& stage_mouse_move_changes = control_cases_file.changes<10>("stage_mouse_move");
inline const auto& stage_mouse_move_calls =
    control_cases_file.calls<StageMouseMoveCalled, 3, 28>("stage_mouse_move");

enum StageStateIndexBuffer : int8_t { stage_state_index_widget, stage_state_index_word };

struct StageStateIndexCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t widget_count{};
    int32_t result{};
};

inline const auto& stage_state_index_cases =
    control_cases_file.cases<StageStateIndexCase, 14>("stage_state_index");

enum StageStateNameBuffer : int8_t { stage_state_name_widget };

struct StageStateNameCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t widget_count{};
    oa::test::Ref result{};
};

inline const auto& stage_state_name_cases =
    control_cases_file.cases<StageStateNameCase, 14>("stage_state_name");

enum StaticCreateBuffer : int8_t { static_create_widget };

struct StaticCreateCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into static_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into static_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StaticCreateCalled : uint8_t {
    static_create_calls_base,
    static_create_calls_count,
    static_create_calls_state
};

inline const auto& static_create_cases =
    control_cases_file.cases<StaticCreateCase, 1>("static_create");
inline const auto& static_create_changes = control_cases_file.changes<4>("static_create");
inline const auto& static_create_calls =
    control_cases_file.calls<StaticCreateCalled, 1, 1>("static_create");

enum StaticIsClassBuffer : int8_t { static_is_class_widget, static_is_class_word };

struct StaticIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& static_is_class_cases =
    control_cases_file.cases<StaticIsClassCase, 4>("static_is_class");

enum StaticSetCaptionBuffer : int8_t { static_set_caption_widget, static_set_caption_word };

struct StaticSetCaptionCase {
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t style{};
    /// Index into static_set_caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StaticSetCaptionCalled : uint8_t { static_set_caption_calls_caption };

inline const auto& static_set_caption_cases =
    control_cases_file.cases<StaticSetCaptionCase, 2>("static_set_caption");
inline const auto& static_set_caption_calls =
    control_cases_file.calls<StaticSetCaptionCalled, 4, 4>("static_set_caption");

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

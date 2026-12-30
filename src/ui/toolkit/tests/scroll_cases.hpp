// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
// Reference inputs, changed bytes and calls for scroll controls.
#pragma once
#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace scroll_cases {
inline constexpr oa::test::ReferenceCases scroll_cases_file{
    "src/ui/toolkit/tests/cases/scroll_cases.txt"
};

enum ListAddUniqueBuffer : int8_t {
    list_add_unique_desk,
    list_add_unique_old,
    list_add_unique_larger,
    list_add_unique_first,
    list_add_unique_second,
    list_add_unique_third,
    list_add_unique_extra
};

struct ListAddUniqueCase {
    oa::test::Ref self{};
    oa::test::Ref item{};
    oa::test::Ref desk_start{};
    oa::test::Ref desk_finish{};
    oa::test::Ref desk_capacity{};
    oa::test::Ref old_items[3]{};
    /// Index into list_add_unique_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_add_unique_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListAddUniqueCalled : uint8_t {
    list_add_unique_calls_allocate,
    list_add_unique_calls_release
};

inline const auto& list_add_unique_cases =
    scroll_cases_file.cases<ListAddUniqueCase, 8>("list_add_unique");
inline const auto& list_add_unique_changes = scroll_cases_file.changes<46>("list_add_unique");
inline const auto& list_add_unique_calls =
    scroll_cases_file.calls<ListAddUniqueCalled, 1, 8>("list_add_unique");

enum ListBoxClearBuffer : int8_t {
    list_box_clear_list,
    list_box_clear_rows,
    list_box_clear_bar,
    list_box_clear_first,
    list_box_clear_second,
    list_box_clear_third,
    list_box_clear_newrow,
    list_box_clear_title,
    list_box_clear_slider_slots,
    list_box_clear_row_slots,
    list_box_clear_slots,
    list_box_clear_owner,
    list_box_clear_owner_slots
};

struct ListBoxClearCase {
    oa::test::Ref self{};
    oa::test::Ref list_table{};
    int32_t list_x{};
    int32_t list_y{};
    int32_t list_width{};
    int32_t list_height{};
    uint8_t list_visible{};
    oa::test::Ref list_begin{};
    oa::test::Ref list_end{};
    oa::test::Ref list_cap{};
    oa::test::Ref list_parent{};
    int32_t list_limit{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selected{};
    int32_t list_last{};
    uint8_t list_bottom{};
    uint8_t list_hide{};
    oa::test::Ref rows_items[5]{};
    oa::test::Ref bar_table{};
    oa::test::Ref bar_label{};
    uint8_t bar_visible{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_states{};
    int32_t bar_state{};
    int32_t bar_step{};
    oa::test::Ref first_table{};
    oa::test::Ref first_parent{};
    int32_t first_height{};
    uint8_t first_visible{};
    oa::test::Ref second_table{};
    oa::test::Ref second_parent{};
    int32_t second_height{};
    uint8_t second_visible{};
    oa::test::Ref third_table{};
    oa::test::Ref third_parent{};
    int32_t third_height{};
    uint8_t third_visible{};
    oa::test::Ref newrow_table{};
    oa::test::Ref newrow_parent{};
    int32_t newrow_height{};
    uint8_t newrow_visible{};
    oa::test::Ref owner_table{};
    /// Index into list_box_clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_box_clear_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListBoxClearCalled : uint8_t { list_box_clear_calls_detach, list_box_clear_calls_destroy };

inline const auto& list_box_clear_cases =
    scroll_cases_file.cases<ListBoxClearCase, 4>("list_box_clear");
inline const auto& list_box_clear_changes = scroll_cases_file.changes<22>("list_box_clear");
inline const auto& list_box_clear_calls =
    scroll_cases_file.calls<ListBoxClearCalled, 2, 12>("list_box_clear");

enum ListBoxInitBuffer : int8_t { list_box_init_list };

struct ListBoxInitCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into list_box_init_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_box_init_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListBoxInitCalled : uint8_t { list_box_init_calls_gadget, list_box_init_calls_colour };

inline const auto& list_box_init_cases =
    scroll_cases_file.cases<ListBoxInitCase, 1>("list_box_init");
inline const auto& list_box_init_changes = scroll_cases_file.changes<34>("list_box_init");
inline const auto& list_box_init_calls =
    scroll_cases_file.calls<ListBoxInitCalled, 4, 3>("list_box_init");

enum ListBoxInsertBuffer : int8_t {
    list_box_insert_list,
    list_box_insert_rows,
    list_box_insert_bar,
    list_box_insert_first,
    list_box_insert_second,
    list_box_insert_third,
    list_box_insert_newrow,
    list_box_insert_title,
    list_box_insert_slider_slots,
    list_box_insert_row_slots,
    list_box_insert_slots,
    list_box_insert_owner,
    list_box_insert_owner_slots
};

struct ListBoxInsertCase {
    oa::test::Ref self{};
    oa::test::Ref item{};
    oa::test::Ref list_table{};
    int32_t list_x{};
    int32_t list_y{};
    int32_t list_width{};
    int32_t list_height{};
    uint8_t list_visible{};
    oa::test::Ref list_begin{};
    oa::test::Ref list_end{};
    oa::test::Ref list_cap{};
    oa::test::Ref list_parent{};
    int32_t list_limit{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selected{};
    int32_t list_last{};
    uint8_t list_bottom{};
    uint8_t list_hide{};
    oa::test::Ref rows_items[5]{};
    oa::test::Ref bar_table{};
    oa::test::Ref bar_label{};
    uint8_t bar_visible{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_states{};
    int32_t bar_state{};
    int32_t bar_step{};
    oa::test::Ref first_table{};
    oa::test::Ref first_parent{};
    int32_t first_height{};
    uint8_t first_visible{};
    oa::test::Ref second_table{};
    oa::test::Ref second_parent{};
    int32_t second_height{};
    uint8_t second_visible{};
    oa::test::Ref third_table{};
    oa::test::Ref third_parent{};
    int32_t third_height{};
    uint8_t third_visible{};
    oa::test::Ref newrow_table{};
    oa::test::Ref newrow_parent{};
    int32_t newrow_height{};
    uint8_t newrow_visible{};
    oa::test::Ref owner_table{};
    /// Index into list_box_insert_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_box_insert_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListBoxInsertCalled : uint8_t {
    list_box_insert_calls_detach,
    list_box_insert_calls_destroy,
    list_box_insert_calls_remove,
    list_box_insert_calls_width,
    list_box_insert_calls_height
};

inline const auto& list_box_insert_cases =
    scroll_cases_file.cases<ListBoxInsertCase, 5>("list_box_insert");
inline const auto& list_box_insert_changes = scroll_cases_file.changes<49>("list_box_insert");
inline const auto& list_box_insert_calls =
    scroll_cases_file.calls<ListBoxInsertCalled, 2, 18>("list_box_insert");

enum ListBoxItemBuffer : int8_t {
    list_box_item_list,
    list_box_item_rows,
    list_box_item_bar,
    list_box_item_first,
    list_box_item_second,
    list_box_item_third,
    list_box_item_newrow,
    list_box_item_title,
    list_box_item_slider_slots,
    list_box_item_row_slots,
    list_box_item_slots,
    list_box_item_owner,
    list_box_item_owner_slots
};

struct ListBoxItemCase {
    oa::test::Ref self{};
    int32_t index{};
    oa::test::Ref list_table{};
    int32_t list_x{};
    int32_t list_y{};
    int32_t list_width{};
    int32_t list_height{};
    uint8_t list_visible{};
    oa::test::Ref list_begin{};
    oa::test::Ref list_end{};
    oa::test::Ref list_cap{};
    oa::test::Ref list_parent{};
    int32_t list_limit{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selected{};
    int32_t list_last{};
    uint8_t list_bottom{};
    uint8_t list_hide{};
    oa::test::Ref rows_items[5]{};
    oa::test::Ref bar_table{};
    oa::test::Ref bar_label{};
    uint8_t bar_visible{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_states{};
    int32_t bar_state{};
    int32_t bar_step{};
    oa::test::Ref first_table{};
    oa::test::Ref first_parent{};
    int32_t first_height{};
    uint8_t first_visible{};
    oa::test::Ref second_table{};
    oa::test::Ref second_parent{};
    int32_t second_height{};
    uint8_t second_visible{};
    oa::test::Ref third_table{};
    oa::test::Ref third_parent{};
    int32_t third_height{};
    uint8_t third_visible{};
    oa::test::Ref newrow_table{};
    oa::test::Ref newrow_parent{};
    int32_t newrow_height{};
    uint8_t newrow_visible{};
    oa::test::Ref owner_table{};
    oa::test::Ref result{};
};

inline const auto& list_box_item_cases =
    scroll_cases_file.cases<ListBoxItemCase, 7>("list_box_item");

enum ListBoxRemoveBuffer : int8_t {
    list_box_remove_list,
    list_box_remove_rows,
    list_box_remove_bar,
    list_box_remove_first,
    list_box_remove_second,
    list_box_remove_third,
    list_box_remove_newrow,
    list_box_remove_title,
    list_box_remove_slider_slots,
    list_box_remove_row_slots,
    list_box_remove_slots,
    list_box_remove_owner,
    list_box_remove_owner_slots
};

struct ListBoxRemoveCase {
    oa::test::Ref self{};
    oa::test::Ref item{};
    oa::test::Ref list_table{};
    int32_t list_x{};
    int32_t list_y{};
    int32_t list_width{};
    int32_t list_height{};
    uint8_t list_visible{};
    oa::test::Ref list_begin{};
    oa::test::Ref list_end{};
    oa::test::Ref list_cap{};
    oa::test::Ref list_parent{};
    int32_t list_limit{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selected{};
    int32_t list_last{};
    uint8_t list_bottom{};
    uint8_t list_hide{};
    oa::test::Ref rows_items[5]{};
    oa::test::Ref bar_table{};
    oa::test::Ref bar_label{};
    uint8_t bar_visible{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_states{};
    int32_t bar_state{};
    int32_t bar_step{};
    oa::test::Ref first_table{};
    oa::test::Ref first_parent{};
    int32_t first_height{};
    uint8_t first_visible{};
    oa::test::Ref second_table{};
    oa::test::Ref second_parent{};
    int32_t second_height{};
    uint8_t second_visible{};
    oa::test::Ref third_table{};
    oa::test::Ref third_parent{};
    int32_t third_height{};
    uint8_t third_visible{};
    oa::test::Ref newrow_table{};
    oa::test::Ref newrow_parent{};
    int32_t newrow_height{};
    uint8_t newrow_visible{};
    oa::test::Ref owner_table{};
    /// Index into list_box_remove_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& list_box_remove_cases =
    scroll_cases_file.cases<ListBoxRemoveCase, 8>("list_box_remove");
inline const auto& list_box_remove_changes = scroll_cases_file.changes<65>("list_box_remove");

enum ListBoxSelectBuffer : int8_t {
    list_box_select_list,
    list_box_select_rows,
    list_box_select_bar,
    list_box_select_first,
    list_box_select_second,
    list_box_select_third,
    list_box_select_newrow,
    list_box_select_title,
    list_box_select_slider_slots,
    list_box_select_row_slots,
    list_box_select_slots,
    list_box_select_owner,
    list_box_select_owner_slots
};

struct ListBoxSelectCase {
    oa::test::Ref self{};
    int32_t index{};
    oa::test::Ref list_table{};
    int32_t list_x{};
    int32_t list_y{};
    int32_t list_width{};
    int32_t list_height{};
    uint8_t list_visible{};
    oa::test::Ref list_begin{};
    oa::test::Ref list_end{};
    oa::test::Ref list_cap{};
    oa::test::Ref list_parent{};
    int32_t list_limit{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selected{};
    int32_t list_last{};
    uint8_t list_bottom{};
    uint8_t list_hide{};
    oa::test::Ref rows_items[5]{};
    oa::test::Ref bar_table{};
    oa::test::Ref bar_label{};
    uint8_t bar_visible{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_states{};
    int32_t bar_state{};
    int32_t bar_step{};
    oa::test::Ref first_table{};
    oa::test::Ref first_parent{};
    int32_t first_height{};
    uint8_t first_visible{};
    oa::test::Ref second_table{};
    oa::test::Ref second_parent{};
    int32_t second_height{};
    uint8_t second_visible{};
    oa::test::Ref third_table{};
    oa::test::Ref third_parent{};
    int32_t third_height{};
    uint8_t third_visible{};
    oa::test::Ref newrow_table{};
    oa::test::Ref newrow_parent{};
    int32_t newrow_height{};
    uint8_t newrow_visible{};
    oa::test::Ref owner_table{};
    /// Index into list_box_select_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_box_select_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListBoxSelectCalled : uint8_t { list_box_select_calls_notify };

inline const auto& list_box_select_cases =
    scroll_cases_file.cases<ListBoxSelectCase, 7>("list_box_select");
inline const auto& list_box_select_changes = scroll_cases_file.changes<73>("list_box_select");
inline const auto& list_box_select_calls =
    scroll_cases_file.calls<ListBoxSelectCalled, 2, 6>("list_box_select");

enum ListDestroyBuffer : int8_t { list_destroy_list };

struct ListDestroyCase {
    oa::test::Ref self{};
    int32_t list_brush{};
    int32_t list_focus{};
    /// Index into list_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListDestroyCalled : uint8_t { list_destroy_calls_release, list_destroy_calls_base };

inline const auto& list_destroy_cases = scroll_cases_file.cases<ListDestroyCase, 4>("list_destroy");
inline const auto& list_destroy_changes = scroll_cases_file.changes<12>("list_destroy");
inline const auto& list_destroy_calls =
    scroll_cases_file.calls<ListDestroyCalled, 1, 8>("list_destroy");

enum ListIsClassBuffer : int8_t { list_is_class_widget, list_is_class_word };

struct ListIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& list_is_class_cases =
    scroll_cases_file.cases<ListIsClassCase, 4>("list_is_class");

enum ListLayoutBuffer : int8_t {
    list_layout_list,
    list_layout_rows,
    list_layout_bar,
    list_layout_first,
    list_layout_second,
    list_layout_third,
    list_layout_newrow,
    list_layout_title,
    list_layout_slider_slots,
    list_layout_row_slots,
    list_layout_slots,
    list_layout_owner,
    list_layout_owner_slots,
    list_layout_parts,
    list_layout_thumb
};

struct ListLayoutCase {
    oa::test::Ref self{};
    oa::test::Ref list_table{};
    int32_t list_x{};
    int32_t list_y{};
    int32_t list_width{};
    int32_t list_height{};
    uint8_t list_visible{};
    oa::test::Ref list_begin{};
    oa::test::Ref list_end{};
    oa::test::Ref list_cap{};
    oa::test::Ref list_parent{};
    int32_t list_limit{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selected{};
    int32_t list_last{};
    uint8_t list_bottom{};
    uint8_t list_hide{};
    oa::test::Ref rows_items[5]{};
    oa::test::Ref bar_table{};
    oa::test::Ref bar_label{};
    uint8_t bar_visible{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_states{};
    int32_t bar_state{};
    int32_t bar_step{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref first_table{};
    oa::test::Ref first_parent{};
    int32_t first_height{};
    uint8_t first_visible{};
    oa::test::Ref second_table{};
    oa::test::Ref second_parent{};
    int32_t second_height{};
    uint8_t second_visible{};
    oa::test::Ref third_table{};
    oa::test::Ref third_parent{};
    int32_t third_height{};
    uint8_t third_visible{};
    oa::test::Ref newrow_table{};
    oa::test::Ref newrow_parent{};
    int32_t newrow_height{};
    uint8_t newrow_visible{};
    oa::test::Ref owner_table{};
    oa::test::Ref parts_child{};
    oa::test::Ref thumb_label{};
    int32_t thumb_height{};
    int32_t thumb_states{};
    int32_t thumb_state{};
    /// Index into list_layout_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& list_layout_cases = scroll_cases_file.cases<ListLayoutCase, 12>("list_layout");
inline const auto& list_layout_changes = scroll_cases_file.changes<104>("list_layout");

enum ListOnNotifyBuffer : int8_t {
    list_on_notify_list,
    list_on_notify_rows,
    list_on_notify_bar,
    list_on_notify_first,
    list_on_notify_second,
    list_on_notify_third,
    list_on_notify_newrow,
    list_on_notify_title,
    list_on_notify_slider_slots,
    list_on_notify_row_slots,
    list_on_notify_slots,
    list_on_notify_owner,
    list_on_notify_owner_slots,
    list_on_notify_note
};

struct ListOnNotifyCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref list_table{};
    int32_t list_x{};
    int32_t list_y{};
    int32_t list_width{};
    int32_t list_height{};
    uint8_t list_visible{};
    oa::test::Ref list_begin{};
    oa::test::Ref list_end{};
    oa::test::Ref list_cap{};
    oa::test::Ref list_parent{};
    int32_t list_limit{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selected{};
    int32_t list_last{};
    uint8_t list_bottom{};
    uint8_t list_hide{};
    oa::test::Ref rows_items[5]{};
    oa::test::Ref bar_table{};
    oa::test::Ref bar_label{};
    uint8_t bar_visible{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_states{};
    int32_t bar_state{};
    int32_t bar_step{};
    oa::test::Ref first_table{};
    oa::test::Ref first_parent{};
    int32_t first_height{};
    uint8_t first_visible{};
    oa::test::Ref second_table{};
    oa::test::Ref second_parent{};
    int32_t second_height{};
    uint8_t second_visible{};
    oa::test::Ref third_table{};
    oa::test::Ref third_parent{};
    int32_t third_height{};
    uint8_t third_visible{};
    oa::test::Ref newrow_table{};
    oa::test::Ref newrow_parent{};
    int32_t newrow_height{};
    uint8_t newrow_visible{};
    oa::test::Ref owner_table{};
    int32_t note_code{};
    oa::test::Ref note_source{};
    oa::test::Ref note_arg{};
    /// Index into list_on_notify_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_on_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListOnNotifyCalled : uint8_t { list_on_notify_calls_select, list_on_notify_calls_notify };

inline const auto& list_on_notify_cases =
    scroll_cases_file.cases<ListOnNotifyCase, 11>("list_on_notify");
inline const auto& list_on_notify_changes = scroll_cases_file.changes<13>("list_on_notify");
inline const auto& list_on_notify_calls =
    scroll_cases_file.calls<ListOnNotifyCalled, 2, 7>("list_on_notify");

enum ScrollButtonIsClassBuffer : int8_t {
    scroll_button_is_class_widget,
    scroll_button_is_class_word
};

struct ScrollButtonIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& scroll_button_is_class_cases =
    scroll_cases_file.cases<ScrollButtonIsClassCase, 4>("scroll_button_is_class");

enum ScrollButtonLeftDownBuffer : int8_t {
    scroll_button_left_down_button,
    scroll_button_left_down_sounds,
    scroll_button_left_down_owner,
    scroll_button_left_down_owner_slots
};

struct ScrollButtonLeftDownCase {
    oa::test::Ref self{};
    int32_t unused{};
    int32_t button_state{};
    int32_t button_states{};
    oa::test::Ref button_parent{};
    oa::test::Ref button_sounds{};
    int32_t sounds_id[3]{};
    oa::test::Ref owner_table{};
    uint8_t result{};
    /// Index into scroll_button_left_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scroll_button_left_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScrollButtonLeftDownCalled : uint8_t {
    scroll_button_left_down_calls_capture,
    scroll_button_left_down_calls_sound,
    scroll_button_left_down_calls_notify
};

inline const auto& scroll_button_left_down_cases =
    scroll_cases_file.cases<ScrollButtonLeftDownCase, 3>("scroll_button_left_down");
inline const auto& scroll_button_left_down_changes =
    scroll_cases_file.changes<1>("scroll_button_left_down");
inline const auto& scroll_button_left_down_calls =
    scroll_cases_file.calls<ScrollButtonLeftDownCalled, 2, 5>("scroll_button_left_down");

enum SliderDisableBuffer : int8_t {
    slider_disable_bar,
    slider_disable_children,
    slider_disable_a,
    slider_disable_b
};

struct SliderDisableCase {
    oa::test::Ref self{};
    int32_t bar_state{};
    int32_t bar_states{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    oa::test::Ref children_items[3]{};
    int32_t a_state{};
    int32_t a_states{};
    int32_t b_state{};
    int32_t b_states{};
    /// Index into slider_disable_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& slider_disable_cases =
    scroll_cases_file.cases<SliderDisableCase, 3>("slider_disable");
inline const auto& slider_disable_changes = scroll_cases_file.changes<7>("slider_disable");

enum SliderEnableBuffer : int8_t {
    slider_enable_bar,
    slider_enable_children,
    slider_enable_a,
    slider_enable_b
};

struct SliderEnableCase {
    oa::test::Ref self{};
    int32_t bar_state{};
    int32_t bar_states{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    oa::test::Ref children_items[3]{};
    int32_t a_state{};
    int32_t a_states{};
    int32_t b_state{};
    int32_t b_states{};
    /// Index into slider_enable_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& slider_enable_cases =
    scroll_cases_file.cases<SliderEnableCase, 3>("slider_enable");
inline const auto& slider_enable_changes = scroll_cases_file.changes<6>("slider_enable");

enum SliderIndexBuffer : int8_t { slider_index_bar };

struct SliderIndexCase {
    oa::test::Ref self{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t result{};
};

inline const auto& slider_index_cases = scroll_cases_file.cases<SliderIndexCase, 3>("slider_index");

enum SliderIsClassBuffer : int8_t { slider_is_class_widget, slider_is_class_word };

struct SliderIsClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint8_t result{};
};

inline const auto& slider_is_class_cases =
    scroll_cases_file.cases<SliderIsClassCase, 4>("slider_is_class");

enum SliderLeftDownBuffer : int8_t {
    slider_left_down_bar,
    slider_left_down_children,
    slider_left_down_inc,
    slider_left_down_decrement,
    slider_left_down_thumb,
    slider_left_down_plus,
    slider_left_down_minus,
    slider_left_down_grip,
    slider_left_down_slots,
    slider_left_down_message
};

struct SliderLeftDownCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t bar_x{};
    int32_t bar_y{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_step{};
    int32_t bar_press_x{};
    int32_t bar_press_y{};
    int32_t bar_state{};
    int32_t bar_states{};
    int32_t bar_repeat{};
    int32_t bar_delay{};
    oa::test::Ref bar_table{};
    oa::test::Ref children_items[3]{};
    int32_t inc_x{};
    int32_t inc_y{};
    int32_t inc_width{};
    int32_t inc_height{};
    oa::test::Ref inc_label{};
    int32_t decrement_x{};
    int32_t decrement_y{};
    int32_t decrement_width{};
    int32_t decrement_height{};
    oa::test::Ref decrement_label{};
    int32_t thumb_x{};
    int32_t thumb_y{};
    int32_t thumb_width{};
    int32_t thumb_height{};
    oa::test::Ref thumb_label{};
    int32_t message_x{};
    int32_t message_y{};
    uint32_t message_buttons{};
    uint8_t result{};
    /// Index into slider_left_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into slider_left_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SliderLeftDownCalled : uint8_t {
    slider_left_down_calls_pressed,
    slider_left_down_calls_capture
};

inline const auto& slider_left_down_cases =
    scroll_cases_file.cases<SliderLeftDownCase, 8>("slider_left_down");
inline const auto& slider_left_down_changes = scroll_cases_file.changes<24>("slider_left_down");
inline const auto& slider_left_down_calls =
    scroll_cases_file.calls<SliderLeftDownCalled, 1, 9>("slider_left_down");

enum SliderLeftUpBuffer : int8_t { slider_left_up_bar };

struct SliderLeftUpCase {
    oa::test::Ref self{};
    int32_t unused{};
    int32_t bar_state{};
    int32_t bar_states{};
    int32_t bar_repeat{};
    uint8_t result{};
    /// Index into slider_left_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into slider_left_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SliderLeftUpCalled : uint8_t { slider_left_up_calls_release };

inline const auto& slider_left_up_cases =
    scroll_cases_file.cases<SliderLeftUpCase, 3>("slider_left_up");
inline const auto& slider_left_up_changes = scroll_cases_file.changes<1>("slider_left_up");
inline const auto& slider_left_up_calls =
    scroll_cases_file.calls<SliderLeftUpCalled, 1, 2>("slider_left_up");

enum SliderMouseMoveBuffer : int8_t {
    slider_mouse_move_bar,
    slider_mouse_move_message,
    slider_mouse_move_slots
};

struct SliderMouseMoveCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t bar_state{};
    int32_t bar_states{};
    oa::test::Ref bar_table{};
    int32_t bar_press_x{};
    int32_t bar_press_y{};
    int32_t message_x{};
    int32_t message_y{};
    uint32_t message_buttons{};
    uint8_t result{};
    /// Index into slider_mouse_move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into slider_mouse_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SliderMouseMoveCalled : uint8_t {
    slider_mouse_move_calls_captured,
    slider_mouse_move_calls_hit
};

inline const auto& slider_mouse_move_cases =
    scroll_cases_file.cases<SliderMouseMoveCase, 9>("slider_mouse_move");
inline const auto& slider_mouse_move_changes = scroll_cases_file.changes<12>("slider_mouse_move");
inline const auto& slider_mouse_move_calls =
    scroll_cases_file.calls<SliderMouseMoveCalled, 3, 7>("slider_mouse_move");

enum SliderOnNotifyBuffer : int8_t {
    slider_on_notify_bar,
    slider_on_notify_children,
    slider_on_notify_inc,
    slider_on_notify_decrement,
    slider_on_notify_thumb,
    slider_on_notify_plus,
    slider_on_notify_minus,
    slider_on_notify_grip,
    slider_on_notify_note,
    slider_on_notify_message
};

struct SliderOnNotifyCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t bar_x{};
    int32_t bar_y{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_step{};
    int32_t bar_press_x{};
    int32_t bar_press_y{};
    int32_t bar_state{};
    int32_t bar_repeat{};
    int32_t bar_delay{};
    oa::test::Ref children_items[3]{};
    int32_t inc_x{};
    int32_t inc_y{};
    int32_t inc_width{};
    int32_t inc_height{};
    oa::test::Ref inc_label{};
    int32_t decrement_x{};
    int32_t decrement_y{};
    int32_t decrement_width{};
    int32_t decrement_height{};
    oa::test::Ref decrement_label{};
    int32_t thumb_x{};
    int32_t thumb_y{};
    int32_t thumb_width{};
    int32_t thumb_height{};
    oa::test::Ref thumb_label{};
    int32_t note_code{};
    oa::test::Ref note_source{};
    oa::test::Ref note_arg{};
    int32_t message_x{};
    int32_t message_y{};
    uint32_t message_buttons{};
    /// Index into slider_on_notify_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& slider_on_notify_cases =
    scroll_cases_file.cases<SliderOnNotifyCase, 19>("slider_on_notify");
inline const auto& slider_on_notify_changes = scroll_cases_file.changes<24>("slider_on_notify");

enum SliderPageTowardsPressBuffer : int8_t {
    slider_page_towards_press_bar,
    slider_page_towards_press_children,
    slider_page_towards_press_inc,
    slider_page_towards_press_decrement,
    slider_page_towards_press_thumb,
    slider_page_towards_press_plus,
    slider_page_towards_press_minus,
    slider_page_towards_press_grip
};

struct SliderPageTowardsPressCase {
    oa::test::Ref self{};
    int32_t bar_x{};
    int32_t bar_y{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_step{};
    int32_t bar_press_x{};
    int32_t bar_press_y{};
    oa::test::Ref children_items[3]{};
    int32_t inc_x{};
    int32_t inc_y{};
    int32_t inc_width{};
    int32_t inc_height{};
    oa::test::Ref inc_label{};
    int32_t decrement_x{};
    int32_t decrement_y{};
    int32_t decrement_width{};
    int32_t decrement_height{};
    oa::test::Ref decrement_label{};
    int32_t thumb_x{};
    int32_t thumb_y{};
    int32_t thumb_width{};
    int32_t thumb_height{};
    oa::test::Ref thumb_label{};
    /// Index into slider_page_towards_press_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& slider_page_towards_press_cases =
    scroll_cases_file.cases<SliderPageTowardsPressCase, 45>("slider_page_towards_press");
inline const auto& slider_page_towards_press_changes =
    scroll_cases_file.changes<36>("slider_page_towards_press");

enum SliderPositionBuffer : int8_t {
    slider_position_bar,
    slider_position_children,
    slider_position_inc,
    slider_position_decrement,
    slider_position_thumb,
    slider_position_plus,
    slider_position_minus,
    slider_position_grip
};

struct SliderPositionCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t bar_x{};
    int32_t bar_y{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_step{};
    int32_t bar_press_x{};
    int32_t bar_press_y{};
    oa::test::Ref children_items[3]{};
    int32_t inc_x{};
    int32_t inc_y{};
    int32_t inc_width{};
    int32_t inc_height{};
    oa::test::Ref inc_label{};
    int32_t decrement_x{};
    int32_t decrement_y{};
    int32_t decrement_width{};
    int32_t decrement_height{};
    oa::test::Ref decrement_label{};
    int32_t thumb_x{};
    int32_t thumb_y{};
    int32_t thumb_width{};
    int32_t thumb_height{};
    oa::test::Ref thumb_label{};
    int32_t result{};
};

inline const auto& slider_position_cases =
    scroll_cases_file.cases<SliderPositionCase, 28>("slider_position");

enum SliderPulseBuffer : int8_t {
    slider_pulse_bar,
    slider_pulse_children,
    slider_pulse_inc,
    slider_pulse_decrement,
    slider_pulse_thumb,
    slider_pulse_plus,
    slider_pulse_minus,
    slider_pulse_grip,
    slider_pulse_slots
};

struct SliderPulseCase {
    oa::test::Ref self{};
    int32_t bar_x{};
    int32_t bar_y{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_step{};
    int32_t bar_press_x{};
    int32_t bar_press_y{};
    int32_t bar_state{};
    int32_t bar_states{};
    int32_t bar_repeat{};
    int32_t bar_delay{};
    oa::test::Ref bar_table{};
    oa::test::Ref children_items[3]{};
    int32_t inc_x{};
    int32_t inc_y{};
    int32_t inc_width{};
    int32_t inc_height{};
    oa::test::Ref inc_label{};
    int32_t decrement_x{};
    int32_t decrement_y{};
    int32_t decrement_width{};
    int32_t decrement_height{};
    oa::test::Ref decrement_label{};
    int32_t thumb_x{};
    int32_t thumb_y{};
    int32_t thumb_width{};
    int32_t thumb_height{};
    oa::test::Ref thumb_label{};
    /// Index into slider_pulse_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into slider_pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SliderPulseCalled : uint8_t { slider_pulse_calls_pressed };

inline const auto& slider_pulse_cases = scroll_cases_file.cases<SliderPulseCase, 7>("slider_pulse");
inline const auto& slider_pulse_changes = scroll_cases_file.changes<4>("slider_pulse");
inline const auto& slider_pulse_calls =
    scroll_cases_file.calls<SliderPulseCalled, 1, 7>("slider_pulse");

enum SliderRangeBuffer : int8_t { slider_range_bar };

struct SliderRangeCase {
    oa::test::Ref self{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t result{};
};

inline const auto& slider_range_cases = scroll_cases_file.cases<SliderRangeCase, 3>("slider_range");

enum SliderReversedBuffer : int8_t {
    slider_reversed_bar,
    slider_reversed_children,
    slider_reversed_inc,
    slider_reversed_decrement,
    slider_reversed_thumb,
    slider_reversed_plus,
    slider_reversed_minus,
    slider_reversed_grip
};

struct SliderReversedCase {
    oa::test::Ref self{};
    int32_t bar_x{};
    int32_t bar_y{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_step{};
    int32_t bar_press_x{};
    int32_t bar_press_y{};
    oa::test::Ref children_items[3]{};
    int32_t inc_x{};
    int32_t inc_y{};
    int32_t inc_width{};
    int32_t inc_height{};
    oa::test::Ref inc_label{};
    int32_t decrement_x{};
    int32_t decrement_y{};
    int32_t decrement_width{};
    int32_t decrement_height{};
    oa::test::Ref decrement_label{};
    int32_t thumb_x{};
    int32_t thumb_y{};
    int32_t thumb_width{};
    int32_t thumb_height{};
    oa::test::Ref thumb_label{};
    uint8_t result{};
};

inline const auto& slider_reversed_cases =
    scroll_cases_file.cases<SliderReversedCase, 24>("slider_reversed");

enum SliderSetIndexBuffer : int8_t {
    slider_set_index_bar,
    slider_set_index_children,
    slider_set_index_inc,
    slider_set_index_decrement,
    slider_set_index_thumb,
    slider_set_index_plus,
    slider_set_index_minus,
    slider_set_index_grip
};

struct SliderSetIndexCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t bar_x{};
    int32_t bar_y{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_step{};
    int32_t bar_press_x{};
    int32_t bar_press_y{};
    oa::test::Ref children_items[3]{};
    int32_t inc_x{};
    int32_t inc_y{};
    int32_t inc_width{};
    int32_t inc_height{};
    oa::test::Ref inc_label{};
    int32_t decrement_x{};
    int32_t decrement_y{};
    int32_t decrement_width{};
    int32_t decrement_height{};
    oa::test::Ref decrement_label{};
    int32_t thumb_x{};
    int32_t thumb_y{};
    int32_t thumb_width{};
    int32_t thumb_height{};
    oa::test::Ref thumb_label{};
    /// Index into slider_set_index_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& slider_set_index_cases =
    scroll_cases_file.cases<SliderSetIndexCase, 8>("slider_set_index");
inline const auto& slider_set_index_changes = scroll_cases_file.changes<18>("slider_set_index");

enum SliderSetValueBuffer : int8_t {
    slider_set_value_bar,
    slider_set_value_children,
    slider_set_value_inc,
    slider_set_value_decrement,
    slider_set_value_thumb,
    slider_set_value_plus,
    slider_set_value_minus,
    slider_set_value_grip,
    slider_set_value_owner,
    slider_set_value_owner_slots
};

struct SliderSetValueCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t bar_x{};
    int32_t bar_y{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_step{};
    int32_t bar_press_x{};
    int32_t bar_press_y{};
    oa::test::Ref bar_parent{};
    oa::test::Ref children_items[3]{};
    int32_t inc_x{};
    int32_t inc_y{};
    int32_t inc_width{};
    int32_t inc_height{};
    oa::test::Ref inc_label{};
    int32_t decrement_x{};
    int32_t decrement_y{};
    int32_t decrement_width{};
    int32_t decrement_height{};
    oa::test::Ref decrement_label{};
    int32_t thumb_x{};
    int32_t thumb_y{};
    int32_t thumb_width{};
    int32_t thumb_height{};
    oa::test::Ref thumb_label{};
    oa::test::Ref owner_table{};
    /// Index into slider_set_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into slider_set_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SliderSetValueCalled : uint8_t { slider_set_value_calls_notify };

inline const auto& slider_set_value_cases =
    scroll_cases_file.cases<SliderSetValueCase, 3>("slider_set_value");
inline const auto& slider_set_value_changes = scroll_cases_file.changes<5>("slider_set_value");
inline const auto& slider_set_value_calls =
    scroll_cases_file.calls<SliderSetValueCalled, 2, 2>("slider_set_value");

enum SliderTrackBuffer : int8_t {
    slider_track_bar,
    slider_track_children,
    slider_track_inc,
    slider_track_decrement,
    slider_track_thumb,
    slider_track_plus,
    slider_track_minus,
    slider_track_grip,
    slider_track_bounds
};

struct SliderTrackCase {
    oa::test::Ref self{};
    oa::test::Ref low{};
    oa::test::Ref high{};
    int32_t bar_x{};
    int32_t bar_y{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref bar_begin{};
    oa::test::Ref bar_end{};
    int32_t bar_maximum{};
    int32_t bar_value{};
    int32_t bar_step{};
    int32_t bar_press_x{};
    int32_t bar_press_y{};
    oa::test::Ref children_items[3]{};
    int32_t inc_x{};
    int32_t inc_y{};
    int32_t inc_width{};
    int32_t inc_height{};
    oa::test::Ref inc_label{};
    int32_t decrement_x{};
    int32_t decrement_y{};
    int32_t decrement_width{};
    int32_t decrement_height{};
    oa::test::Ref decrement_label{};
    int32_t thumb_x{};
    int32_t thumb_y{};
    int32_t thumb_width{};
    int32_t thumb_height{};
    oa::test::Ref thumb_label{};
    /// Index into slider_track_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& slider_track_cases =
    scroll_cases_file.cases<SliderTrackCase, 24>("slider_track");
inline const auto& slider_track_changes = scroll_cases_file.changes<48>("slider_track");

enum ListRevealSelectionBuffer : int8_t { list_reveal_selection_list };

struct ListRevealSelectionCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t list_top{};
    int32_t list_selected{};
    int32_t list_last{};
    uint8_t list_bottom{};
    /// Index into list_reveal_selection_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_reveal_selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListRevealSelectionCalled : uint8_t { list_reveal_selection_calls_list_layout };

inline const auto& list_reveal_selection_cases =
    scroll_cases_file.cases<ListRevealSelectionCase, 11>("list_reveal_selection");
inline const auto& list_reveal_selection_changes =
    scroll_cases_file.changes<10>("list_reveal_selection");
inline const auto& list_reveal_selection_calls =
    scroll_cases_file.calls<ListRevealSelectionCalled, 1, 11>("list_reveal_selection");

} // namespace scroll_cases

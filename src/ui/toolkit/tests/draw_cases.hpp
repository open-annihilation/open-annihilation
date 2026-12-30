// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace draw_cases {

inline constexpr oa::test::ReferenceCases draw_cases_file{
    "src/ui/toolkit/tests/cases/draw_cases.txt"
};

enum ButtonDrawBuffer : int8_t {
    button_draw_widget,
    button_draw_pictures,
    button_draw_captions,
    button_draw_children,
    button_draw_row,
    button_draw_other,
    button_draw_chars,
    button_draw_table
};

struct ButtonDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into button_draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ButtonDrawCalled : uint8_t {
    button_draw_calls_image,
    button_draw_calls_fill,
    button_draw_calls_focus,
    button_draw_calls_label,
    button_draw_calls_child,
    button_draw_calls_size,
    button_draw_calls_frame,
    button_draw_calls_string,
    button_draw_calls_prefix,
    button_draw_calls_caret,
    button_draw_calls_line,
    button_draw_calls_slice,
    button_draw_calls_measure,
    button_draw_calls_blink,
    button_draw_calls_release
};

inline const auto& button_draw_cases = draw_cases_file.cases<ButtonDrawCase, 10>("button_draw");
inline const auto& button_draw_changes = draw_cases_file.changes<1>("button_draw");
inline const auto& button_draw_calls =
    draw_cases_file.calls<ButtonDrawCalled, 6, 23>("button_draw");

enum CheckBoxDrawBuffer : int8_t {
    check_box_draw_widget,
    check_box_draw_pictures,
    check_box_draw_captions,
    check_box_draw_children,
    check_box_draw_row,
    check_box_draw_other,
    check_box_draw_chars,
    check_box_draw_table
};

struct CheckBoxDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_gap{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into check_box_draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_box_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CheckBoxDrawCalled : uint8_t {
    check_box_draw_calls_image,
    check_box_draw_calls_fill,
    check_box_draw_calls_focus,
    check_box_draw_calls_label,
    check_box_draw_calls_child,
    check_box_draw_calls_size,
    check_box_draw_calls_frame,
    check_box_draw_calls_string,
    check_box_draw_calls_prefix,
    check_box_draw_calls_caret,
    check_box_draw_calls_line,
    check_box_draw_calls_slice,
    check_box_draw_calls_measure,
    check_box_draw_calls_blink,
    check_box_draw_calls_release
};

inline const auto& check_box_draw_cases =
    draw_cases_file.cases<CheckBoxDrawCase, 12>("check_box_draw");
inline const auto& check_box_draw_changes = draw_cases_file.changes<1>("check_box_draw");
inline const auto& check_box_draw_calls =
    draw_cases_file.calls<CheckBoxDrawCalled, 6, 31>("check_box_draw");

enum DockBarDrawBuffer : int8_t {
    dock_bar_draw_widget,
    dock_bar_draw_pictures,
    dock_bar_draw_captions,
    dock_bar_draw_children,
    dock_bar_draw_row,
    dock_bar_draw_other,
    dock_bar_draw_chars,
    dock_bar_draw_table
};

struct DockBarDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    uint8_t widget_drag{};
    int32_t widget_ox{};
    int32_t widget_oy{};
    int32_t widget_ow{};
    int32_t widget_oh{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into dock_bar_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DockBarDrawCalled : uint8_t {
    dock_bar_draw_calls_image,
    dock_bar_draw_calls_fill,
    dock_bar_draw_calls_focus,
    dock_bar_draw_calls_label,
    dock_bar_draw_calls_child,
    dock_bar_draw_calls_size,
    dock_bar_draw_calls_frame,
    dock_bar_draw_calls_string,
    dock_bar_draw_calls_prefix,
    dock_bar_draw_calls_caret,
    dock_bar_draw_calls_line,
    dock_bar_draw_calls_slice,
    dock_bar_draw_calls_measure,
    dock_bar_draw_calls_blink,
    dock_bar_draw_calls_release
};

inline const auto& dock_bar_draw_cases = draw_cases_file.cases<DockBarDrawCase, 7>("dock_bar_draw");
inline const auto& dock_bar_draw_calls =
    draw_cases_file.calls<DockBarDrawCalled, 5, 22>("dock_bar_draw");

enum DrawFocusFrameBuffer : int8_t { draw_focus_frame_service, draw_focus_frame_table };

struct DrawFocusFrameCase {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref service_calls{};
    oa::test::Ref draw{};
    /// Index into draw_focus_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawFocusFrameCalled : uint8_t { draw_focus_frame_calls_frame };

inline const auto& draw_focus_frame_cases =
    draw_cases_file.cases<DrawFocusFrameCase, 2>("draw_focus_frame");
inline const auto& draw_focus_frame_calls =
    draw_cases_file.calls<DrawFocusFrameCalled, 5, 1>("draw_focus_frame");

enum EditBoxDrawBuffer : int8_t {
    edit_box_draw_widget,
    edit_box_draw_pictures,
    edit_box_draw_captions,
    edit_box_draw_children,
    edit_box_draw_row,
    edit_box_draw_other,
    edit_box_draw_chars,
    edit_box_draw_table
};

struct EditBoxDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_caret{};
    int32_t widget_pixels{};
    int32_t widget_inset{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    oa::test::Ref widget_chars{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into edit_box_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EditBoxDrawCalled : uint8_t {
    edit_box_draw_calls_image,
    edit_box_draw_calls_fill,
    edit_box_draw_calls_focus,
    edit_box_draw_calls_label,
    edit_box_draw_calls_child,
    edit_box_draw_calls_size,
    edit_box_draw_calls_frame,
    edit_box_draw_calls_string,
    edit_box_draw_calls_prefix,
    edit_box_draw_calls_caret,
    edit_box_draw_calls_line,
    edit_box_draw_calls_slice,
    edit_box_draw_calls_measure,
    edit_box_draw_calls_blink,
    edit_box_draw_calls_release
};

inline const auto& edit_box_draw_cases =
    draw_cases_file.cases<EditBoxDrawCase, 10>("edit_box_draw");
inline const auto& edit_box_draw_calls =
    draw_cases_file.calls<EditBoxDrawCalled, 7, 41>("edit_box_draw");

enum GridBoxDrawBuffer : int8_t {
    grid_box_draw_widget,
    grid_box_draw_pictures,
    grid_box_draw_captions,
    grid_box_draw_children,
    grid_box_draw_row,
    grid_box_draw_other,
    grid_box_draw_chars,
    grid_box_draw_table
};

struct GridBoxDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into grid_box_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GridBoxDrawCalled : uint8_t {
    grid_box_draw_calls_image,
    grid_box_draw_calls_fill,
    grid_box_draw_calls_focus,
    grid_box_draw_calls_label,
    grid_box_draw_calls_child,
    grid_box_draw_calls_size,
    grid_box_draw_calls_frame,
    grid_box_draw_calls_string,
    grid_box_draw_calls_prefix,
    grid_box_draw_calls_caret,
    grid_box_draw_calls_line,
    grid_box_draw_calls_slice,
    grid_box_draw_calls_measure,
    grid_box_draw_calls_blink,
    grid_box_draw_calls_release
};

inline const auto& grid_box_draw_cases = draw_cases_file.cases<GridBoxDrawCase, 6>("grid_box_draw");
inline const auto& grid_box_draw_calls =
    draw_cases_file.calls<GridBoxDrawCalled, 5, 15>("grid_box_draw");

enum GroupBoxDrawBuffer : int8_t {
    group_box_draw_widget,
    group_box_draw_pictures,
    group_box_draw_captions,
    group_box_draw_children,
    group_box_draw_row,
    group_box_draw_other,
    group_box_draw_chars,
    group_box_draw_table
};

struct GroupBoxDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into group_box_draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into group_box_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GroupBoxDrawCalled : uint8_t {
    group_box_draw_calls_image,
    group_box_draw_calls_fill,
    group_box_draw_calls_focus,
    group_box_draw_calls_label,
    group_box_draw_calls_child,
    group_box_draw_calls_size,
    group_box_draw_calls_frame,
    group_box_draw_calls_string,
    group_box_draw_calls_prefix,
    group_box_draw_calls_caret,
    group_box_draw_calls_line,
    group_box_draw_calls_slice,
    group_box_draw_calls_measure,
    group_box_draw_calls_blink,
    group_box_draw_calls_release
};

inline const auto& group_box_draw_cases =
    draw_cases_file.cases<GroupBoxDrawCase, 8>("group_box_draw");
inline const auto& group_box_draw_changes = draw_cases_file.changes<1>("group_box_draw");
inline const auto& group_box_draw_calls =
    draw_cases_file.calls<GroupBoxDrawCalled, 6, 22>("group_box_draw");

enum IwindowDrawBuffer : int8_t {
    iwindow_draw_widget,
    iwindow_draw_pictures,
    iwindow_draw_captions,
    iwindow_draw_children,
    iwindow_draw_row,
    iwindow_draw_other,
    iwindow_draw_chars,
    iwindow_draw_table
};

struct IwindowDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    uint8_t widget_icon{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into iwindow_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum IwindowDrawCalled : uint8_t {
    iwindow_draw_calls_image,
    iwindow_draw_calls_fill,
    iwindow_draw_calls_focus,
    iwindow_draw_calls_label,
    iwindow_draw_calls_child,
    iwindow_draw_calls_size,
    iwindow_draw_calls_frame,
    iwindow_draw_calls_string,
    iwindow_draw_calls_prefix,
    iwindow_draw_calls_caret,
    iwindow_draw_calls_line,
    iwindow_draw_calls_slice,
    iwindow_draw_calls_measure,
    iwindow_draw_calls_blink,
    iwindow_draw_calls_release
};

inline const auto& iwindow_draw_cases = draw_cases_file.cases<IwindowDrawCase, 7>("iwindow_draw");
inline const auto& iwindow_draw_calls =
    draw_cases_file.calls<IwindowDrawCalled, 5, 11>("iwindow_draw");

enum ListDrawBuffer : int8_t {
    list_draw_widget,
    list_draw_pictures,
    list_draw_captions,
    list_draw_children,
    list_draw_row,
    list_draw_other,
    list_draw_chars,
    list_draw_table
};

struct ListDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_first{};
    int32_t widget_selection{};
    int32_t widget_last{};
    int32_t widget_normal{};
    int32_t widget_bright{};
    uint8_t widget_hide{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into list_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListDrawCalled : uint8_t {
    list_draw_calls_image,
    list_draw_calls_fill,
    list_draw_calls_focus,
    list_draw_calls_label,
    list_draw_calls_child,
    list_draw_calls_size,
    list_draw_calls_frame,
    list_draw_calls_string,
    list_draw_calls_prefix,
    list_draw_calls_caret,
    list_draw_calls_line,
    list_draw_calls_slice,
    list_draw_calls_measure,
    list_draw_calls_blink,
    list_draw_calls_release
};

inline const auto& list_draw_cases = draw_cases_file.cases<ListDrawCase, 15>("list_draw");
inline const auto& list_draw_calls = draw_cases_file.calls<ListDrawCalled, 5, 46>("list_draw");

enum ProgressDrawBuffer : int8_t {
    progress_draw_widget,
    progress_draw_pictures,
    progress_draw_captions,
    progress_draw_children,
    progress_draw_row,
    progress_draw_other,
    progress_draw_chars,
    progress_draw_table
};

struct ProgressDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_value{};
    int32_t widget_range{};
    uint8_t widget_reverse{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into progress_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ProgressDrawCalled : uint8_t {
    progress_draw_calls_image,
    progress_draw_calls_fill,
    progress_draw_calls_focus,
    progress_draw_calls_label,
    progress_draw_calls_child,
    progress_draw_calls_size,
    progress_draw_calls_frame,
    progress_draw_calls_string,
    progress_draw_calls_prefix,
    progress_draw_calls_caret,
    progress_draw_calls_line,
    progress_draw_calls_slice,
    progress_draw_calls_measure,
    progress_draw_calls_blink,
    progress_draw_calls_release
};

inline const auto& progress_draw_cases =
    draw_cases_file.cases<ProgressDrawCase, 15>("progress_draw");
inline const auto& progress_draw_calls =
    draw_cases_file.calls<ProgressDrawCalled, 5, 13>("progress_draw");

enum RadioDrawBuffer : int8_t {
    radio_draw_widget,
    radio_draw_pictures,
    radio_draw_captions,
    radio_draw_children,
    radio_draw_row,
    radio_draw_other,
    radio_draw_chars,
    radio_draw_table
};

struct RadioDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into radio_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadioDrawCalled : uint8_t {
    radio_draw_calls_image,
    radio_draw_calls_fill,
    radio_draw_calls_focus,
    radio_draw_calls_label,
    radio_draw_calls_child,
    radio_draw_calls_size,
    radio_draw_calls_frame,
    radio_draw_calls_string,
    radio_draw_calls_prefix,
    radio_draw_calls_caret,
    radio_draw_calls_line,
    radio_draw_calls_slice,
    radio_draw_calls_measure,
    radio_draw_calls_blink,
    radio_draw_calls_release
};

inline const auto& radio_draw_cases = draw_cases_file.cases<RadioDrawCase, 6>("radio_draw");
inline const auto& radio_draw_calls = draw_cases_file.calls<RadioDrawCalled, 6, 13>("radio_draw");

enum SetOutlineBuffer : int8_t { set_outline_widget };

struct SetOutlineCase {
    oa::test::Ref self{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    /// Index into set_outline_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_outline_cases = draw_cases_file.cases<SetOutlineCase, 2>("set_outline");
inline const auto& set_outline_changes = draw_cases_file.changes<15>("set_outline");

enum SingleEditDrawBuffer : int8_t {
    single_edit_draw_widget,
    single_edit_draw_pictures,
    single_edit_draw_captions,
    single_edit_draw_children,
    single_edit_draw_row,
    single_edit_draw_other,
    single_edit_draw_chars,
    single_edit_draw_table
};

struct SingleEditDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_start{};
    int32_t widget_end{};
    int32_t widget_size{};
    int32_t widget_ink{};
    int32_t widget_band{};
    int32_t widget_counter{};
    int32_t widget_inset{};
    int32_t widget_period{};
    uint8_t widget_blink{};
    uint8_t widget_lit{};
    uint8_t widget_ring{};
    int32_t widget_first{};
    int32_t widget_last{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    oa::test::Ref widget_chars{};
    int32_t widget_length{};
    oa::test::Ref widget_calls{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into single_edit_draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into single_edit_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SingleEditDrawCalled : uint8_t {
    single_edit_draw_calls_image,
    single_edit_draw_calls_fill,
    single_edit_draw_calls_focus,
    single_edit_draw_calls_label,
    single_edit_draw_calls_child,
    single_edit_draw_calls_size,
    single_edit_draw_calls_frame,
    single_edit_draw_calls_string,
    single_edit_draw_calls_prefix,
    single_edit_draw_calls_caret,
    single_edit_draw_calls_line,
    single_edit_draw_calls_slice,
    single_edit_draw_calls_measure,
    single_edit_draw_calls_blink,
    single_edit_draw_calls_release
};

inline const auto& single_edit_draw_cases =
    draw_cases_file.cases<SingleEditDrawCase, 21>("single_edit_draw");
inline const auto& single_edit_draw_changes = draw_cases_file.changes<25>("single_edit_draw");
inline const auto& single_edit_draw_calls =
    draw_cases_file.calls<SingleEditDrawCalled, 7, 176>("single_edit_draw");

enum SliderDrawBuffer : int8_t {
    slider_draw_widget,
    slider_draw_pictures,
    slider_draw_captions,
    slider_draw_children,
    slider_draw_row,
    slider_draw_other,
    slider_draw_chars,
    slider_draw_table
};

struct SliderDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into slider_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SliderDrawCalled : uint8_t {
    slider_draw_calls_image,
    slider_draw_calls_fill,
    slider_draw_calls_focus,
    slider_draw_calls_label,
    slider_draw_calls_child,
    slider_draw_calls_size,
    slider_draw_calls_frame,
    slider_draw_calls_string,
    slider_draw_calls_prefix,
    slider_draw_calls_caret,
    slider_draw_calls_line,
    slider_draw_calls_slice,
    slider_draw_calls_measure,
    slider_draw_calls_blink,
    slider_draw_calls_release
};

inline const auto& slider_draw_cases = draw_cases_file.cases<SliderDrawCase, 6>("slider_draw");
inline const auto& slider_draw_calls =
    draw_cases_file.calls<SliderDrawCalled, 5, 18>("slider_draw");

enum StageDrawBuffer : int8_t {
    stage_draw_widget,
    stage_draw_pictures,
    stage_draw_captions,
    stage_draw_children,
    stage_draw_row,
    stage_draw_other,
    stage_draw_chars,
    stage_draw_table
};

struct StageDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_saved{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into stage_draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StageDrawCalled : uint8_t {
    stage_draw_calls_image,
    stage_draw_calls_fill,
    stage_draw_calls_focus,
    stage_draw_calls_label,
    stage_draw_calls_child,
    stage_draw_calls_size,
    stage_draw_calls_frame,
    stage_draw_calls_string,
    stage_draw_calls_prefix,
    stage_draw_calls_caret,
    stage_draw_calls_line,
    stage_draw_calls_slice,
    stage_draw_calls_measure,
    stage_draw_calls_blink,
    stage_draw_calls_release
};

inline const auto& stage_draw_cases = draw_cases_file.cases<StageDrawCase, 12>("stage_draw");
inline const auto& stage_draw_changes = draw_cases_file.changes<1>("stage_draw");
inline const auto& stage_draw_calls = draw_cases_file.calls<StageDrawCalled, 6, 29>("stage_draw");

enum StaticDrawBuffer : int8_t {
    static_draw_widget,
    static_draw_pictures,
    static_draw_captions,
    static_draw_children,
    static_draw_row,
    static_draw_other,
    static_draw_chars,
    static_draw_table
};

struct StaticDrawCase {
    oa::test::Ref self{};
    int32_t widget_left{};
    int32_t widget_top{};
    int32_t widget_width{};
    int32_t widget_height{};
    uint8_t widget_enabled{};
    uint8_t widget_active{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_state{};
    int32_t widget_count{};
    oa::test::Ref widget_images{};
    oa::test::Ref widget_texts{};
    oa::test::Ref widget_begin{};
    oa::test::Ref widget_finish{};
    int32_t pictures_id[3]{};
    int32_t captions_id[3]{};
    oa::test::Ref children_items[3]{};
    uint8_t chars_data[5]{};
    uint8_t result{};
    /// Index into static_draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into static_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StaticDrawCalled : uint8_t {
    static_draw_calls_image,
    static_draw_calls_fill,
    static_draw_calls_focus,
    static_draw_calls_label,
    static_draw_calls_child,
    static_draw_calls_size,
    static_draw_calls_frame,
    static_draw_calls_string,
    static_draw_calls_prefix,
    static_draw_calls_caret,
    static_draw_calls_line,
    static_draw_calls_slice,
    static_draw_calls_measure,
    static_draw_calls_blink,
    static_draw_calls_release
};

inline const auto& static_draw_cases = draw_cases_file.cases<StaticDrawCase, 8>("static_draw");
inline const auto& static_draw_changes = draw_cases_file.changes<1>("static_draw");
inline const auto& static_draw_calls = draw_cases_file.calls<StaticDrawCalled, 6, 8>("static_draw");

} // namespace draw_cases

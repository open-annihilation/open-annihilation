// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded edit inputs, changed bytes and service calls.
#pragma once
#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace edit_cases {
inline constexpr oa::test::ReferenceCases edit_cases_file{
    "src/ui/toolkit/tests/cases/edit_cases.txt"
};

enum BoxBoundsBuffer : int8_t { box_bounds_widget };

struct BoxBoundsCase {
    oa::test::Ref self{};
    int32_t widget_font{};
    /// Index into box_bounds_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into box_bounds_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BoxBoundsCalled : uint8_t { box_bounds_calls_measure };

inline const auto& box_bounds_cases = edit_cases_file.cases<BoxBoundsCase, 2>("box_bounds");
inline const auto& box_bounds_changes = edit_cases_file.changes<3>("box_bounds");
inline const auto& box_bounds_calls = edit_cases_file.calls<BoxBoundsCalled, 4, 2>("box_bounds");

enum BoxClassBuffer : int8_t { box_class_widget, box_class_word };

struct BoxClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t widget_count{};
    uint8_t result{};
};

inline const auto& box_class_cases = edit_cases_file.cases<BoxClassCase, 4>("box_class");

enum BoxDeleteBuffer : int8_t { box_delete_widget, box_delete_word };

struct BoxDeleteCase {
    oa::test::Ref self{};
    int32_t forward{};
    int32_t widget_width{};
    int32_t widget_font{};
    oa::test::Ref widget_data{};
    int32_t widget_length{};
    int32_t widget_caret{};
    int32_t widget_inset{};
    /// Index into box_delete_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into box_delete_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BoxDeleteCalled : uint8_t { box_delete_calls_beep };

inline const auto& box_delete_cases = edit_cases_file.cases<BoxDeleteCase, 12>("box_delete");
inline const auto& box_delete_changes = edit_cases_file.changes<33>("box_delete");
inline const auto& box_delete_calls = edit_cases_file.calls<BoxDeleteCalled, 1, 4>("box_delete");

enum BoxInsertBuffer : int8_t { box_insert_widget, box_insert_word };

struct BoxInsertCase {
    oa::test::Ref self{};
    int32_t key{};
    int32_t widget_width{};
    int32_t widget_font{};
    oa::test::Ref widget_data{};
    int32_t widget_length{};
    int32_t widget_caret{};
    int32_t widget_inset{};
    /// Index into box_insert_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into box_insert_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BoxInsertCalled : uint8_t {
    box_insert_calls_measure,
    box_insert_calls_glyph,
    box_insert_calls_beep
};

inline const auto& box_insert_cases = edit_cases_file.cases<BoxInsertCase, 11>("box_insert");
inline const auto& box_insert_changes = edit_cases_file.changes<52>("box_insert");
inline const auto& box_insert_calls = edit_cases_file.calls<BoxInsertCalled, 4, 24>("box_insert");

enum CaretColorBuffer : int8_t { caret_color_widget };

struct CaretColorCase {
    oa::test::Ref self{};
    int32_t red{};
    int32_t green{};
    int32_t blue{};
    int32_t alpha{};
    int32_t widget_caret_color{};
    int32_t widget_selection_color{};
    /// Index into caret_color_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into caret_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CaretColorCalled : uint8_t { caret_color_calls_release, caret_color_calls_create };

inline const auto& caret_color_cases = edit_cases_file.cases<CaretColorCase, 4>("caret_color");
inline const auto& caret_color_changes = edit_cases_file.changes<12>("caret_color");
inline const auto& caret_color_calls = edit_cases_file.calls<CaretColorCalled, 4, 6>("caret_color");

enum EditCreateBuffer : int8_t { edit_create_widget };

struct EditCreateCase {
    oa::test::Ref self{};
    int32_t widget_brush{};
    oa::test::Ref result{};
    /// Index into edit_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EditCreateCalled : uint8_t {
    edit_create_calls_base,
    edit_create_calls_count,
    edit_create_calls_state,
    edit_create_calls_color
};

inline const auto& edit_create_cases = edit_cases_file.cases<EditCreateCase, 1>("edit_create");
inline const auto& edit_create_changes = edit_cases_file.changes<82>("edit_create");
inline const auto& edit_create_calls = edit_cases_file.calls<EditCreateCalled, 4, 6>("edit_create");

enum EditDestroyBuffer : int8_t { edit_destroy_widget, edit_destroy_word };

struct EditDestroyCase {
    oa::test::Ref self{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_help{};
    uint8_t widget_lead{};
    int32_t widget_caret_color{};
    int32_t widget_selection_color{};
    oa::test::Ref widget_data{};
    int32_t widget_used{};
    int32_t widget_capacity{};
    uint8_t word_share{};
    /// Index into edit_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EditDestroyCalled : uint8_t { edit_destroy_calls_release, edit_destroy_calls_free };

inline const auto& edit_destroy_cases = edit_cases_file.cases<EditDestroyCase, 7>("edit_destroy");
inline const auto& edit_destroy_changes = edit_cases_file.changes<84>("edit_destroy");
inline const auto& edit_destroy_calls =
    edit_cases_file.calls<EditDestroyCalled, 1, 52>("edit_destroy");

enum EditIndexBuffer : int8_t { edit_index_widget, edit_index_word };

struct EditIndexCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t widget_count{};
    int32_t result{};
};

inline const auto& edit_index_cases = edit_cases_file.cases<EditIndexCase, 6>("edit_index");

enum EditInitialBuffer : int8_t { edit_initial_widget };

struct EditInitialCase {
    oa::test::Ref self{};
    int32_t widget_brush{};
    oa::test::Ref result{};
    /// Index into edit_initial_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_initial_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EditInitialCalled : uint8_t {
    edit_initial_calls_base,
    edit_initial_calls_count,
    edit_initial_calls_state,
    edit_initial_calls_color,
    edit_initial_calls_selection,
    edit_initial_calls_caret
};

inline const auto& edit_initial_cases = edit_cases_file.cases<EditInitialCase, 1>("edit_initial");
inline const auto& edit_initial_changes = edit_cases_file.changes<82>("edit_initial");
inline const auto& edit_initial_calls =
    edit_cases_file.calls<EditInitialCalled, 5, 6>("edit_initial");

enum EditNameBuffer : int8_t { edit_name_widget };

struct EditNameCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t widget_count{};
    oa::test::Ref result{};
};

inline const auto& edit_name_cases = edit_cases_file.cases<EditNameCase, 6>("edit_name");

enum EraseSpanBuffer : int8_t { erase_span_widget };

struct EraseSpanCase {
    oa::test::Ref self{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into erase_span_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into erase_span_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EraseSpanCalled : uint8_t { erase_span_calls_erase };

inline const auto& erase_span_cases = edit_cases_file.cases<EraseSpanCase, 6>("erase_span");
inline const auto& erase_span_changes = edit_cases_file.changes<20>("erase_span");
inline const auto& erase_span_calls = edit_cases_file.calls<EraseSpanCalled, 2, 4>("erase_span");

enum MoveEndBuffer : int8_t { move_end_widget };

struct MoveEndCase {
    oa::test::Ref self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into move_end_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_end_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MoveEndCalled : uint8_t { move_end_calls_adjust };

inline const auto& move_end_cases = edit_cases_file.cases<MoveEndCase, 12>("move_end");
inline const auto& move_end_changes = edit_cases_file.changes<30>("move_end");
inline const auto& move_end_calls = edit_cases_file.calls<MoveEndCalled, 1, 7>("move_end");

enum MoveHomeBuffer : int8_t { move_home_widget };

struct MoveHomeCase {
    oa::test::Ref self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into move_home_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_home_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MoveHomeCalled : uint8_t { move_home_calls_adjust };

inline const auto& move_home_cases = edit_cases_file.cases<MoveHomeCase, 12>("move_home");
inline const auto& move_home_changes = edit_cases_file.changes<28>("move_home");
inline const auto& move_home_calls = edit_cases_file.calls<MoveHomeCalled, 1, 7>("move_home");

enum MoveLeftBuffer : int8_t { move_left_widget };

struct MoveLeftCase {
    oa::test::Ref self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into move_left_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_left_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MoveLeftCalled : uint8_t { move_left_calls_adjust };

inline const auto& move_left_cases = edit_cases_file.cases<MoveLeftCase, 12>("move_left");
inline const auto& move_left_changes = edit_cases_file.changes<31>("move_left");
inline const auto& move_left_calls = edit_cases_file.calls<MoveLeftCalled, 1, 7>("move_left");

enum MoveRightBuffer : int8_t { move_right_widget };

struct MoveRightCase {
    oa::test::Ref self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into move_right_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_right_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MoveRightCalled : uint8_t { move_right_calls_adjust };

inline const auto& move_right_cases = edit_cases_file.cases<MoveRightCase, 12>("move_right");
inline const auto& move_right_changes = edit_cases_file.changes<27>("move_right");
inline const auto& move_right_calls = edit_cases_file.calls<MoveRightCalled, 1, 6>("move_right");

enum SelectSpanBuffer : int8_t { select_span_widget };

struct SelectSpanCase {
    oa::test::Ref self{};
    int32_t start{};
    int32_t finish{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into select_span_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& select_span_cases = edit_cases_file.cases<SelectSpanCase, 9>("select_span");
inline const auto& select_span_changes = edit_cases_file.changes<21>("select_span");

enum SelectionColorBuffer : int8_t { selection_color_widget };

struct SelectionColorCase {
    oa::test::Ref self{};
    int32_t red{};
    int32_t green{};
    int32_t blue{};
    int32_t alpha{};
    int32_t widget_caret_color{};
    int32_t widget_selection_color{};
    /// Index into selection_color_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into selection_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectionColorCalled : uint8_t { selection_color_calls_release, selection_color_calls_create };

inline const auto& selection_color_cases =
    edit_cases_file.cases<SelectionColorCase, 4>("selection_color");
inline const auto& selection_color_changes = edit_cases_file.changes<12>("selection_color");
inline const auto& selection_color_calls =
    edit_cases_file.calls<SelectionColorCalled, 4, 6>("selection_color");

enum SingleClassBuffer : int8_t { single_class_widget, single_class_word };

struct SingleClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t widget_count{};
    uint8_t result{};
};

inline const auto& single_class_cases = edit_cases_file.cases<SingleClassCase, 4>("single_class");

enum WordLeftBuffer : int8_t { word_left_widget, word_left_word, word_left_fresh };

struct WordLeftCase {
    oa::test::Ref self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    oa::test::Ref widget_data{};
    int32_t widget_used{};
    int32_t widget_capacity{};
    uint8_t widget_lead{};
    uint8_t word_share{};
    /// Index into word_left_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into word_left_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WordLeftCalled : uint8_t { word_left_calls_adjust, word_left_calls_alloc };

inline const auto& word_left_cases = edit_cases_file.cases<WordLeftCase, 19>("word_left");
inline const auto& word_left_changes = edit_cases_file.changes<138>("word_left");
inline const auto& word_left_calls = edit_cases_file.calls<WordLeftCalled, 1, 26>("word_left");

enum WordLeftLongBuffer : int8_t {
    word_left_long_widget,
    word_left_long_word,
    word_left_long_fresh
};

struct WordLeftLongCase {
    oa::test::Ref self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    oa::test::Ref widget_data{};
    int32_t widget_used{};
    int32_t widget_capacity{};
    uint8_t widget_lead{};
    uint8_t word_share{};
    /// Index into word_left_long_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into word_left_long_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WordLeftLongCalled : uint8_t { word_left_long_calls_adjust, word_left_long_calls_alloc };

inline const auto& word_left_long_cases =
    edit_cases_file.cases<WordLeftLongCase, 3>("word_left_long");
inline const auto& word_left_long_changes = edit_cases_file.changes<94>("word_left_long");
inline const auto& word_left_long_calls =
    edit_cases_file.calls<WordLeftLongCalled, 1, 6>("word_left_long");

enum WordRightBuffer : int8_t { word_right_widget, word_right_word, word_right_fresh };

struct WordRightCase {
    oa::test::Ref self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    oa::test::Ref widget_data{};
    int32_t widget_used{};
    int32_t widget_capacity{};
    uint8_t widget_lead{};
    uint8_t word_share{};
    /// Index into word_right_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into word_right_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WordRightCalled : uint8_t { word_right_calls_adjust, word_right_calls_alloc };

inline const auto& word_right_cases = edit_cases_file.cases<WordRightCase, 22>("word_right");
inline const auto& word_right_changes = edit_cases_file.changes<160>("word_right");
inline const auto& word_right_calls = edit_cases_file.calls<WordRightCalled, 1, 47>("word_right");

enum WordRightLongBuffer : int8_t {
    word_right_long_widget,
    word_right_long_word,
    word_right_long_fresh
};

struct WordRightLongCase {
    oa::test::Ref self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    oa::test::Ref widget_data{};
    int32_t widget_used{};
    int32_t widget_capacity{};
    uint8_t widget_lead{};
    uint8_t word_share{};
    /// Index into word_right_long_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into word_right_long_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WordRightLongCalled : uint8_t { word_right_long_calls_adjust, word_right_long_calls_alloc };

inline const auto& word_right_long_cases =
    edit_cases_file.cases<WordRightLongCase, 3>("word_right_long");
inline const auto& word_right_long_changes = edit_cases_file.changes<95>("word_right_long");
inline const auto& word_right_long_calls =
    edit_cases_file.calls<WordRightLongCalled, 1, 15>("word_right_long");

} // namespace edit_cases

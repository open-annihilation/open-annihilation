// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Known answers for a contents list: one record, its rows, a search by keyword
// and the fields of a page, one recorded case after another.
#pragma once

#include <cstdint>

namespace by_test {

// clang-format off
// Reference cases, generated: set xjhgtwjgxt, 10 cases. Do not edit by hand.
enum ContentsRecordBuffer : int8_t { contents_record_kind_text, contents_record_id_text, contents_record_title_text, contents_record_sort_text, contents_record_parent_text, contents_record_head_text, contents_record_file_text, contents_record_console, contents_record_categories, contents_record_headlines, contents_record_words, contents_record_heap };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ContentsRecordRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ContentsRecordCase {
    const char* name{};
    ContentsRecordRef kind{};
    ContentsRecordRef id{};
    ContentsRecordRef title{};
    ContentsRecordRef sort{};
    ContentsRecordRef parent{};
    ContentsRecordRef head{};
    ContentsRecordRef file{};
    uint32_t record{};
    uint32_t context{};
    ContentsRecordRef console_begin{};
    ContentsRecordRef console_end{};
    int32_t categories_id0{};
    int32_t categories_sort0{};
    ContentsRecordRef categories_first0{};
    ContentsRecordRef categories_last0{};
    int32_t categories_id1{};
    int32_t categories_sort1{};
    ContentsRecordRef categories_first1{};
    ContentsRecordRef categories_last1{};
    int32_t categories_id2{};
    int32_t categories_sort2{};
    ContentsRecordRef categories_first2{};
    ContentsRecordRef categories_last2{};
    int32_t headlines_sort0{};
    int32_t headlines_sort1{};
    int32_t headlines_sort2{};
    int32_t headlines_sort3{};
    int32_t headlines_sort4{};
    int32_t headlines_sort5{};
    ContentsRecordRef open_console{};
    int32_t result{};
    /// Index into contents_record_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into contents_record_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ContentsRecordCase contents_record_cases[] = {
    {"category sorted 5", {contents_record_kind_text, 0}, {contents_record_id_text, 0}, {contents_record_title_text, 0}, {contents_record_sort_text, 0}, {contents_record_parent_text, 0}, {contents_record_head_text, 0}, {contents_record_file_text, 0}, 77u, 0u, {contents_record_categories, 0}, {contents_record_categories, 942}, 4, 10, {contents_record_headlines, 0}, {contents_record_headlines, 0}, 7, 20, {contents_record_headlines, 1120}, {contents_record_headlines, 2240}, 9, 30, {contents_record_headlines, 2240}, {contents_record_headlines, 3360}, 0, 0, 10, 20, 10, 20, {contents_record_console, 0}, 1, 0, 13, 0, 10},
    {"category sorted 10", {contents_record_kind_text, 0}, {contents_record_id_text, 0}, {contents_record_title_text, 0}, {contents_record_sort_text, 0}, {contents_record_parent_text, 0}, {contents_record_head_text, 0}, {contents_record_file_text, 0}, 77u, 0u, {contents_record_categories, 0}, {contents_record_categories, 942}, 4, 10, {contents_record_headlines, 0}, {contents_record_headlines, 0}, 7, 20, {contents_record_headlines, 1120}, {contents_record_headlines, 2240}, 9, 30, {contents_record_headlines, 2240}, {contents_record_headlines, 3360}, 0, 0, 10, 20, 10, 20, {contents_record_console, 0}, 1, 13, 13, 10, 10},
    {"category sorted 99", {contents_record_kind_text, 0}, {contents_record_id_text, 0}, {contents_record_title_text, 0}, {contents_record_sort_text, 0}, {contents_record_parent_text, 0}, {contents_record_head_text, 0}, {contents_record_file_text, 0}, 77u, 0u, {contents_record_categories, 0}, {contents_record_categories, 942}, 4, 10, {contents_record_headlines, 0}, {contents_record_headlines, 0}, 7, 20, {contents_record_headlines, 1120}, {contents_record_headlines, 2240}, 9, 30, {contents_record_headlines, 2240}, {contents_record_headlines, 3360}, 0, 0, 10, 20, 10, 20, {contents_record_console, 0}, 1, 26, 13, 20, 10},
    {"category without keywords", {contents_record_kind_text, 0}, {contents_record_id_text, 0}, {contents_record_title_text, 0}, {contents_record_sort_text, 0}, {contents_record_parent_text, 0}, {contents_record_head_text, 0}, {contents_record_file_text, 0}, 77u, 0u, {contents_record_categories, 0}, {contents_record_categories, 942}, 4, 10, {contents_record_headlines, 0}, {contents_record_headlines, 0}, 7, 20, {contents_record_headlines, 1120}, {contents_record_headlines, 2240}, 9, 30, {contents_record_headlines, 2240}, {contents_record_headlines, 3360}, 0, 0, 10, 20, 10, 20, {contents_record_console, 0}, 1, 39, 10, 30, 7},
    {"headline of 7 sorted 5", {contents_record_kind_text, 0}, {contents_record_id_text, 0}, {contents_record_title_text, 0}, {contents_record_sort_text, 0}, {contents_record_parent_text, 0}, {contents_record_head_text, 0}, {contents_record_file_text, 0}, 77u, 0u, {contents_record_categories, 0}, {contents_record_categories, 942}, 4, 10, {contents_record_headlines, 0}, {contents_record_headlines, 0}, 7, 20, {contents_record_headlines, 1120}, {contents_record_headlines, 2240}, 9, 30, {contents_record_headlines, 2240}, {contents_record_headlines, 3360}, 0, 0, 10, 20, 10, 20, {contents_record_console, 0}, 1, 49, 7, 37, 11},
    {"headline of 7 sorted 10", {contents_record_kind_text, 0}, {contents_record_id_text, 0}, {contents_record_title_text, 0}, {contents_record_sort_text, 0}, {contents_record_parent_text, 0}, {contents_record_head_text, 0}, {contents_record_file_text, 0}, 77u, 0u, {contents_record_categories, 0}, {contents_record_categories, 942}, 4, 10, {contents_record_headlines, 0}, {contents_record_headlines, 0}, 7, 20, {contents_record_headlines, 1120}, {contents_record_headlines, 2240}, 9, 30, {contents_record_headlines, 2240}, {contents_record_headlines, 3360}, 0, 0, 10, 20, 10, 20, {contents_record_console, 0}, 1, 56, 7, 48, 11},
    {"headline of 7 sorted 15", {contents_record_kind_text, 0}, {contents_record_id_text, 0}, {contents_record_title_text, 0}, {contents_record_sort_text, 0}, {contents_record_parent_text, 0}, {contents_record_head_text, 0}, {contents_record_file_text, 0}, 77u, 0u, {contents_record_categories, 0}, {contents_record_categories, 942}, 4, 10, {contents_record_headlines, 0}, {contents_record_headlines, 0}, 7, 20, {contents_record_headlines, 1120}, {contents_record_headlines, 2240}, 9, 30, {contents_record_headlines, 2240}, {contents_record_headlines, 3360}, 0, 0, 10, 20, 10, 20, {contents_record_console, 0}, 1, 63, 7, 59, 11},
    {"headline of 5 sorted 1", {contents_record_kind_text, 0}, {contents_record_id_text, 0}, {contents_record_title_text, 0}, {contents_record_sort_text, 0}, {contents_record_parent_text, 0}, {contents_record_head_text, 0}, {contents_record_file_text, 0}, 77u, 0u, {contents_record_categories, 0}, {contents_record_categories, 942}, 4, 10, {contents_record_headlines, 0}, {contents_record_headlines, 0}, 7, 20, {contents_record_headlines, 1120}, {contents_record_headlines, 2240}, 9, 30, {contents_record_headlines, 2240}, {contents_record_headlines, 3360}, 0, 0, 10, 20, 10, 20, {contents_record_console, 0}, 1, 70, 0, 70, 2},
    {"headline without keywords", {contents_record_kind_text, 0}, {contents_record_id_text, 0}, {contents_record_title_text, 0}, {contents_record_sort_text, 0}, {contents_record_parent_text, 0}, {contents_record_head_text, 0}, {contents_record_file_text, 0}, 77u, 0u, {contents_record_categories, 0}, {contents_record_categories, 942}, 4, 10, {contents_record_headlines, 0}, {contents_record_headlines, 0}, 7, 20, {contents_record_headlines, 1120}, {contents_record_headlines, 2240}, 9, 30, {contents_record_headlines, 2240}, {contents_record_headlines, 3360}, 0, 0, 10, 20, 10, 20, {contents_record_console, 0}, 1, 70, 0, 72, 8},
    {"another command", {contents_record_kind_text, 0}, {contents_record_id_text, 0}, {contents_record_title_text, 0}, {contents_record_sort_text, 0}, {contents_record_parent_text, 0}, {contents_record_head_text, 0}, {contents_record_file_text, 0}, 77u, 0u, {contents_record_categories, 0}, {contents_record_categories, 942}, 4, 10, {contents_record_headlines, 0}, {contents_record_headlines, 0}, 7, 20, {contents_record_headlines, 1120}, {contents_record_headlines, 2240}, 9, 30, {contents_record_headlines, 2240}, {contents_record_headlines, 3360}, 0, 0, 10, 20, 10, 20, {contents_record_console, 0}, -255, 70, 0, 80, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ContentsRecordChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ContentsRecordChange contents_record_changes[] = {
    {contents_record_heap, 1, 0x63},
    {contents_record_heap, 2, 0x2e},
    {contents_record_heap, 3, 0x68},
    {contents_record_heap, 4, 0x74},
    {contents_record_heap, 5, 0x6d},
    {contents_record_heap, 513, 0x61},
    {contents_record_heap, 514, 0x20},
    {contents_record_heap, 515, 0x62},
    {contents_record_heap, 1025, 0x63},
    {contents_record_heap, 1026, 0x2e},
    {contents_record_heap, 1027, 0x68},
    {contents_record_heap, 1028, 0x74},
    {contents_record_heap, 1029, 0x6d},
    {contents_record_heap, 1, 0x63},
    {contents_record_heap, 2, 0x2e},
    {contents_record_heap, 3, 0x68},
    {contents_record_heap, 4, 0x74},
    {contents_record_heap, 5, 0x6d},
    {contents_record_heap, 513, 0x61},
    {contents_record_heap, 514, 0x20},
    {contents_record_heap, 515, 0x62},
    {contents_record_heap, 1025, 0x63},
    {contents_record_heap, 1026, 0x2e},
    {contents_record_heap, 1027, 0x68},
    {contents_record_heap, 1028, 0x74},
    {contents_record_heap, 1029, 0x6d},
    {contents_record_heap, 1, 0x63},
    {contents_record_heap, 2, 0x2e},
    {contents_record_heap, 3, 0x68},
    {contents_record_heap, 4, 0x74},
    {contents_record_heap, 5, 0x6d},
    {contents_record_heap, 513, 0x61},
    {contents_record_heap, 514, 0x20},
    {contents_record_heap, 515, 0x62},
    {contents_record_heap, 1025, 0x63},
    {contents_record_heap, 1026, 0x2e},
    {contents_record_heap, 1027, 0x68},
    {contents_record_heap, 1028, 0x74},
    {contents_record_heap, 1029, 0x6d},
    {contents_record_heap, 1, 0x63},
    {contents_record_heap, 2, 0x2e},
    {contents_record_heap, 3, 0x68},
    {contents_record_heap, 4, 0x74},
    {contents_record_heap, 5, 0x6d},
    {contents_record_heap, 513, 0x63},
    {contents_record_heap, 514, 0x2e},
    {contents_record_heap, 515, 0x68},
    {contents_record_heap, 516, 0x74},
    {contents_record_heap, 517, 0x6d},
    {contents_record_heap, 1, 0x72},
    {contents_record_heap, 2, 0x65},
    {contents_record_heap, 3, 0x64},
    {contents_record_heap, 4, 0x20},
    {contents_record_heap, 5, 0x6d},
    {contents_record_heap, 6, 0x61},
    {contents_record_heap, 7, 0x70},
    {contents_record_heap, 1, 0x72},
    {contents_record_heap, 2, 0x65},
    {contents_record_heap, 3, 0x64},
    {contents_record_heap, 4, 0x20},
    {contents_record_heap, 5, 0x6d},
    {contents_record_heap, 6, 0x61},
    {contents_record_heap, 7, 0x70},
    {contents_record_heap, 1, 0x72},
    {contents_record_heap, 2, 0x65},
    {contents_record_heap, 3, 0x64},
    {contents_record_heap, 4, 0x20},
    {contents_record_heap, 5, 0x6d},
    {contents_record_heap, 6, 0x61},
    {contents_record_heap, 7, 0x70},
};
enum ContentsRecordCalled : uint8_t { contents_record_calls_text_value, contents_record_calls_number_value, contents_record_calls_allocate, contents_record_calls_release, contents_record_calls_add_category, contents_record_calls_add_headline };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ContentsRecordCall {
    ContentsRecordCalled called{};
    uint8_t argument_count{};
    ContentsRecordRef arguments[3]{};
    ContentsRecordRef result{};
};
inline constexpr ContentsRecordCall contents_record_calls[] = {
    {contents_record_calls_text_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 0}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 512}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 1024}},
    {contents_record_calls_add_category, 3, {{contents_record_console, 330814}, {contents_record_categories, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 1024}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 512}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_words, 0}}, {-1, 0}},
    {contents_record_calls_text_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 0}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 512}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 1024}},
    {contents_record_calls_add_category, 3, {{contents_record_console, 330814}, {contents_record_categories, 314}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 1024}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 512}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_words, 0}}, {-1, 0}},
    {contents_record_calls_text_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 0}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 512}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 1024}},
    {contents_record_calls_add_category, 3, {{contents_record_console, 330814}, {contents_record_categories, 942}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 1024}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 512}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_words, 0}}, {-1, 0}},
    {contents_record_calls_text_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 0}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 512}},
    {contents_record_calls_add_category, 3, {{contents_record_console, 330814}, {contents_record_categories, 314}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 512}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 0}}, {-1, 0}},
    {contents_record_calls_text_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_add_headline, 3, {{contents_record_categories, 610}, {contents_record_headlines, 1120}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_words, 0}}, {-1, 0}},
    {contents_record_calls_text_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_add_headline, 3, {{contents_record_categories, 610}, {contents_record_headlines, 1680}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_words, 0}}, {-1, 0}},
    {contents_record_calls_text_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {contents_record_calls_allocate, 1, {{-1, 33}}, {contents_record_heap, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_add_headline, 3, {{contents_record_categories, 610}, {contents_record_headlines, 1680}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_heap, 0}}, {-1, 0}},
    {contents_record_calls_release, 1, {{contents_record_words, 0}}, {-1, 0}},
    {contents_record_calls_text_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {contents_record_calls_release, 1, {{contents_record_words, 0}}, {-1, 0}},
    {contents_record_calls_text_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_number_value, 3, {{-1, 77}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {contents_record_calls_add_headline, 3, {{contents_record_categories, 610}, {contents_record_headlines, 1680}, {-2, 0}}, {-1, 0}},
};
// End of reference cases xjhgtwjgxt.

// Reference cases, generated: set rrjxzwjwyk, 10 cases. Do not edit by hand.
enum ContentsRowsBuffer : int8_t { contents_rows_console, contents_rows_list, contents_rows_methods, contents_rows_categories, contents_rows_headlines, contents_rows_keywords, contents_rows_row };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ContentsRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ContentsRowsCase {
    const char* name{};
    ContentsRowsRef self{};
    int32_t open_first{};
    ContentsRowsRef console_list{};
    ContentsRowsRef console_begin{};
    ContentsRowsRef console_end{};
    ContentsRowsRef list_methods{};
    ContentsRowsRef categories_first0{};
    ContentsRowsRef categories_last0{};
    uint8_t categories_open0{};
    ContentsRowsRef categories_first1{};
    ContentsRowsRef categories_last1{};
    uint8_t categories_open1{};
    ContentsRowsRef categories_first2{};
    ContentsRowsRef categories_last2{};
    uint8_t categories_open2{};
    ContentsRowsRef headlines_keywords0{};
    ContentsRowsRef headlines_keywords1{};
    ContentsRowsRef headlines_keywords2{};
    ContentsRowsRef headlines_keywords3{};
    ContentsRowsRef headlines_keywords4{};
    ContentsRowsRef headlines_keywords5{};
    /// Index into contents_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into contents_rows_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ContentsRowsCase contents_rows_cases[] = {
    {"open (0, 0, 0) first 0", {contents_rows_console, 0}, 0, {contents_rows_list, 0}, {contents_rows_categories, 0}, {contents_rows_categories, 942}, {contents_rows_methods, 0}, {contents_rows_headlines, 0}, {contents_rows_headlines, 1120}, 0u, {contents_rows_headlines, 1120}, {contents_rows_headlines, 2800}, 0u, {contents_rows_headlines, 2800}, {contents_rows_headlines, 3360}, 0u, {contents_rows_keywords, 0}, {contents_rows_keywords, 64}, {contents_rows_keywords, 128}, {-1, 0}, {contents_rows_keywords, 256}, {contents_rows_keywords, 320}, 0, 0, 0, 7},
    {"open (0, 0, 0) first 1", {contents_rows_console, 0}, 1, {contents_rows_list, 0}, {contents_rows_categories, 0}, {contents_rows_categories, 942}, {contents_rows_methods, 0}, {contents_rows_headlines, 0}, {contents_rows_headlines, 1120}, 0u, {contents_rows_headlines, 1120}, {contents_rows_headlines, 2800}, 0u, {contents_rows_headlines, 2800}, {contents_rows_headlines, 3360}, 0u, {contents_rows_keywords, 0}, {contents_rows_keywords, 64}, {contents_rows_keywords, 128}, {-1, 0}, {contents_rows_keywords, 256}, {contents_rows_keywords, 320}, 0, 7, 7, 11},
    {"open (1, 0, 0) first 0", {contents_rows_console, 0}, 0, {contents_rows_list, 0}, {contents_rows_categories, 0}, {contents_rows_categories, 942}, {contents_rows_methods, 0}, {contents_rows_headlines, 0}, {contents_rows_headlines, 1120}, 1u, {contents_rows_headlines, 1120}, {contents_rows_headlines, 2800}, 0u, {contents_rows_headlines, 2800}, {contents_rows_headlines, 3360}, 0u, {contents_rows_keywords, 0}, {contents_rows_keywords, 64}, {contents_rows_keywords, 128}, {-1, 0}, {contents_rows_keywords, 256}, {contents_rows_keywords, 320}, 7, 0, 18, 9},
    {"open (1, 0, 0) first 1", {contents_rows_console, 0}, 1, {contents_rows_list, 0}, {contents_rows_categories, 0}, {contents_rows_categories, 942}, {contents_rows_methods, 0}, {contents_rows_headlines, 0}, {contents_rows_headlines, 1120}, 1u, {contents_rows_headlines, 1120}, {contents_rows_headlines, 2800}, 0u, {contents_rows_headlines, 2800}, {contents_rows_headlines, 3360}, 0u, {contents_rows_keywords, 0}, {contents_rows_keywords, 64}, {contents_rows_keywords, 128}, {-1, 0}, {contents_rows_keywords, 256}, {contents_rows_keywords, 320}, 7, 6, 27, 11},
    {"open (0, 1, 0) first 0", {contents_rows_console, 0}, 0, {contents_rows_list, 0}, {contents_rows_categories, 0}, {contents_rows_categories, 942}, {contents_rows_methods, 0}, {contents_rows_headlines, 0}, {contents_rows_headlines, 1120}, 0u, {contents_rows_headlines, 1120}, {contents_rows_headlines, 2800}, 1u, {contents_rows_headlines, 2800}, {contents_rows_headlines, 3360}, 0u, {contents_rows_keywords, 0}, {contents_rows_keywords, 64}, {contents_rows_keywords, 128}, {-1, 0}, {contents_rows_keywords, 256}, {contents_rows_keywords, 320}, 13, 0, 38, 10},
    {"open (0, 1, 0) first 1", {contents_rows_console, 0}, 1, {contents_rows_list, 0}, {contents_rows_categories, 0}, {contents_rows_categories, 942}, {contents_rows_methods, 0}, {contents_rows_headlines, 0}, {contents_rows_headlines, 1120}, 0u, {contents_rows_headlines, 1120}, {contents_rows_headlines, 2800}, 1u, {contents_rows_headlines, 2800}, {contents_rows_headlines, 3360}, 0u, {contents_rows_keywords, 0}, {contents_rows_keywords, 64}, {contents_rows_keywords, 128}, {-1, 0}, {contents_rows_keywords, 256}, {contents_rows_keywords, 320}, 13, 7, 48, 14},
    {"open (1, 1, 1) first 0", {contents_rows_console, 0}, 0, {contents_rows_list, 0}, {contents_rows_categories, 0}, {contents_rows_categories, 942}, {contents_rows_methods, 0}, {contents_rows_headlines, 0}, {contents_rows_headlines, 1120}, 1u, {contents_rows_headlines, 1120}, {contents_rows_headlines, 2800}, 1u, {contents_rows_headlines, 2800}, {contents_rows_headlines, 3360}, 1u, {contents_rows_keywords, 0}, {contents_rows_keywords, 64}, {contents_rows_keywords, 128}, {-1, 0}, {contents_rows_keywords, 256}, {contents_rows_keywords, 320}, 20, 1, 62, 13},
    {"open (1, 1, 1) first 1", {contents_rows_console, 0}, 1, {contents_rows_list, 0}, {contents_rows_categories, 0}, {contents_rows_categories, 942}, {contents_rows_methods, 0}, {contents_rows_headlines, 0}, {contents_rows_headlines, 1120}, 1u, {contents_rows_headlines, 1120}, {contents_rows_headlines, 2800}, 1u, {contents_rows_headlines, 2800}, {contents_rows_headlines, 3360}, 1u, {contents_rows_keywords, 0}, {contents_rows_keywords, 64}, {contents_rows_keywords, 128}, {-1, 0}, {contents_rows_keywords, 256}, {contents_rows_keywords, 320}, 21, 7, 75, 15},
    {"first category empty", {contents_rows_console, 0}, 1, {contents_rows_list, 0}, {contents_rows_categories, 0}, {contents_rows_categories, 628}, {contents_rows_methods, 0}, {contents_rows_headlines, 0}, {contents_rows_headlines, 0}, 0u, {contents_rows_headlines, 0}, {contents_rows_headlines, 560}, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 28, 1, 90, 5},
    {"no list", {contents_rows_console, 0}, 1, {contents_rows_list, 0}, {contents_rows_categories, 0}, {contents_rows_categories, 0}, {contents_rows_methods, 0}, {-1, 0}, {-1, 0}, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 29, 0, 95, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ContentsRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ContentsRowsChange contents_rows_changes[] = {
    {contents_rows_console, 327708, 0x61},
    {contents_rows_console, 327709, 0x31},
    {contents_rows_console, 327710, 0x2e},
    {contents_rows_console, 327711, 0x68},
    {contents_rows_console, 327712, 0x74},
    {contents_rows_console, 327713, 0x6d},
    {contents_rows_categories, 312, 0x01},
    {contents_rows_console, 327708, 0x61},
    {contents_rows_console, 327709, 0x31},
    {contents_rows_console, 327710, 0x2e},
    {contents_rows_console, 327711, 0x68},
    {contents_rows_console, 327712, 0x74},
    {contents_rows_console, 327713, 0x6d},
    {contents_rows_console, 327708, 0x61},
    {contents_rows_console, 327709, 0x31},
    {contents_rows_console, 327710, 0x2e},
    {contents_rows_console, 327711, 0x68},
    {contents_rows_console, 327712, 0x74},
    {contents_rows_console, 327713, 0x6d},
    {contents_rows_categories, 312, 0x01},
    {contents_rows_row, 126, 0x01},
    {contents_rows_console, 327708, 0x61},
    {contents_rows_console, 327709, 0x31},
    {contents_rows_console, 327710, 0x2e},
    {contents_rows_console, 327711, 0x68},
    {contents_rows_console, 327712, 0x74},
    {contents_rows_console, 327713, 0x6d},
    {contents_rows_row, 126, 0x01},
    {contents_rows_categories, 312, 0x01},
};
enum ContentsRowsCalled : uint8_t { contents_rows_calls_clear_rows, contents_rows_calls_allocate, contents_rows_calls_category_row, contents_rows_calls_headline_row, contents_rows_calls_open_page, contents_rows_calls_select_row };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ContentsRowsCall {
    ContentsRowsCalled called{};
    uint8_t argument_count{};
    ContentsRowsRef arguments[4]{};
    ContentsRowsRef result{};
};
inline constexpr ContentsRowsCall contents_rows_calls[] = {
    {contents_rows_calls_clear_rows, 1, {{contents_rows_list, 0}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 8}, {contents_rows_list, 0}, {contents_rows_categories, 0}}, {contents_rows_row, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 322}, {contents_rows_list, 0}, {contents_rows_categories, 314}}, {contents_rows_row, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 636}, {contents_rows_list, 0}, {contents_rows_categories, 628}}, {contents_rows_row, 0}},
    {contents_rows_calls_clear_rows, 1, {{contents_rows_list, 0}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 8}, {contents_rows_list, 0}, {contents_rows_categories, 0}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 8}, {contents_rows_headlines, 264}}, {-1, 0}},
    {contents_rows_calls_open_page, 3, {{contents_rows_console, 0}, {contents_rows_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_rows_calls_select_row, 2, {{contents_rows_list, 0}, {-1, 1}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 568}, {contents_rows_headlines, 824}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 322}, {contents_rows_list, 0}, {contents_rows_categories, 314}}, {contents_rows_row, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 636}, {contents_rows_list, 0}, {contents_rows_categories, 628}}, {contents_rows_row, 0}},
    {contents_rows_calls_clear_rows, 1, {{contents_rows_list, 0}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 8}, {contents_rows_list, 0}, {contents_rows_categories, 0}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 8}, {contents_rows_headlines, 264}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 568}, {contents_rows_headlines, 824}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 322}, {contents_rows_list, 0}, {contents_rows_categories, 314}}, {contents_rows_row, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 636}, {contents_rows_list, 0}, {contents_rows_categories, 628}}, {contents_rows_row, 0}},
    {contents_rows_calls_clear_rows, 1, {{contents_rows_list, 0}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 8}, {contents_rows_list, 0}, {contents_rows_categories, 0}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 8}, {contents_rows_headlines, 264}}, {-1, 0}},
    {contents_rows_calls_open_page, 3, {{contents_rows_console, 0}, {contents_rows_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_rows_calls_select_row, 2, {{contents_rows_list, 0}, {-1, 1}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 568}, {contents_rows_headlines, 824}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 322}, {contents_rows_list, 0}, {contents_rows_categories, 314}}, {contents_rows_row, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 636}, {contents_rows_list, 0}, {contents_rows_categories, 628}}, {contents_rows_row, 0}},
    {contents_rows_calls_clear_rows, 1, {{contents_rows_list, 0}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 8}, {contents_rows_list, 0}, {contents_rows_categories, 0}}, {contents_rows_row, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 322}, {contents_rows_list, 0}, {contents_rows_categories, 314}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 1128}, {contents_rows_headlines, 1384}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 1688}, {contents_rows_headlines, 1944}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 2248}, {contents_rows_headlines, 2504}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 636}, {contents_rows_list, 0}, {contents_rows_categories, 628}}, {contents_rows_row, 0}},
    {contents_rows_calls_clear_rows, 1, {{contents_rows_list, 0}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 8}, {contents_rows_list, 0}, {contents_rows_categories, 0}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 8}, {contents_rows_headlines, 264}}, {-1, 0}},
    {contents_rows_calls_open_page, 3, {{contents_rows_console, 0}, {contents_rows_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_rows_calls_select_row, 2, {{contents_rows_list, 0}, {-1, 1}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 568}, {contents_rows_headlines, 824}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 322}, {contents_rows_list, 0}, {contents_rows_categories, 314}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 1128}, {contents_rows_headlines, 1384}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 1688}, {contents_rows_headlines, 1944}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 2248}, {contents_rows_headlines, 2504}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 636}, {contents_rows_list, 0}, {contents_rows_categories, 628}}, {contents_rows_row, 0}},
    {contents_rows_calls_clear_rows, 1, {{contents_rows_list, 0}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 8}, {contents_rows_list, 0}, {contents_rows_categories, 0}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 8}, {contents_rows_headlines, 264}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 568}, {contents_rows_headlines, 824}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 322}, {contents_rows_list, 0}, {contents_rows_categories, 314}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 1128}, {contents_rows_headlines, 1384}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 1688}, {contents_rows_headlines, 1944}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 2248}, {contents_rows_headlines, 2504}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 636}, {contents_rows_list, 0}, {contents_rows_categories, 628}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 2808}, {contents_rows_headlines, 3064}}, {-1, 0}},
    {contents_rows_calls_clear_rows, 1, {{contents_rows_list, 0}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 8}, {contents_rows_list, 0}, {contents_rows_categories, 0}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 8}, {contents_rows_headlines, 264}}, {-1, 0}},
    {contents_rows_calls_open_page, 3, {{contents_rows_console, 0}, {contents_rows_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_rows_calls_select_row, 2, {{contents_rows_list, 0}, {-1, 1}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 568}, {contents_rows_headlines, 824}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 322}, {contents_rows_list, 0}, {contents_rows_categories, 314}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 1128}, {contents_rows_headlines, 1384}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 1688}, {contents_rows_headlines, 1944}}, {-1, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 2248}, {contents_rows_headlines, 2504}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 636}, {contents_rows_list, 0}, {contents_rows_categories, 628}}, {contents_rows_row, 0}},
    {contents_rows_calls_headline_row, 3, {{contents_rows_console, 0}, {contents_rows_headlines, 2808}, {contents_rows_headlines, 3064}}, {-1, 0}},
    {contents_rows_calls_clear_rows, 1, {{contents_rows_list, 0}}, {-1, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 8}, {contents_rows_list, 0}, {contents_rows_categories, 0}}, {contents_rows_row, 0}},
    {contents_rows_calls_allocate, 1, {{-1, 259}}, {contents_rows_row, 0}},
    {contents_rows_calls_category_row, 4, {{contents_rows_row, 0}, {contents_rows_categories, 322}, {contents_rows_list, 0}, {contents_rows_categories, 314}}, {contents_rows_row, 0}},
    {contents_rows_calls_clear_rows, 1, {{contents_rows_list, 0}}, {-1, 0}},
};
// End of reference cases rrjxzwjwyk.

// Reference cases, generated: set mzjvgvkhrj, 17 cases. Do not edit by hand.
enum ContentsKeywordBuffer : int8_t { contents_keyword_console, contents_keyword_list, contents_keyword_methods, contents_keyword_categories, contents_keyword_headlines, contents_keyword_keywords, contents_keyword_word, contents_keyword_box_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ContentsKeywordRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ContentsKeywordCase {
    const char* name{};
    ContentsKeywordRef self{};
    ContentsKeywordRef wanted{};
    int32_t nth{};
    ContentsKeywordRef console_list{};
    ContentsKeywordRef console_begin{};
    ContentsKeywordRef console_end{};
    ContentsKeywordRef list_methods{};
    ContentsKeywordRef categories_first0{};
    ContentsKeywordRef categories_last0{};
    uint8_t categories_open0{};
    ContentsKeywordRef categories_first1{};
    ContentsKeywordRef categories_last1{};
    uint8_t categories_open1{};
    ContentsKeywordRef categories_first2{};
    ContentsKeywordRef categories_last2{};
    uint8_t categories_open2{};
    ContentsKeywordRef headlines_keywords0{};
    ContentsKeywordRef headlines_keywords1{};
    ContentsKeywordRef headlines_keywords2{};
    ContentsKeywordRef headlines_keywords3{};
    ContentsKeywordRef headlines_keywords4{};
    ContentsKeywordRef headlines_keywords5{};
    int32_t result{};
    /// Index into contents_keyword_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into contents_keyword_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ContentsKeywordCase contents_keyword_cases[] = {
    {"locator 0 of (1, 0, 0)", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 0, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 0u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 0, 6, 0, 3},
    {"locator 1 of (1, 0, 0)", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 1, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 0u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 6, 7, 3, 3},
    {"locator 2 of (1, 0, 0)", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 2, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 0u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 13, 7, 6, 3},
    {"locator 3 of (1, 0, 0)", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 3, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 0u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 20, 6, 9, 3},
    {"locator 7 of (1, 0, 0)", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 7, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 0u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 26, 7, 12, 3},
    {"locator 0 of (0, 0, 1)", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 0, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 0u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 1u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 33, 7, 15, 3},
    {"locator 1 of (0, 0, 1)", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 1, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 0u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 1u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 40, 7, 18, 3},
    {"locator 2 of (0, 0, 1)", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 2, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 0u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 1u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 47, 6, 21, 3},
    {"locator 3 of (0, 0, 1)", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 3, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 0u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 1u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 53, 7, 24, 3},
    {"locator 7 of (0, 0, 1)", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 7, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 0u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 1u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 60, 7, 27, 3},
    {"capitals", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 1, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 0u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 67, 14, 30, 3},
    {"part of a word", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 1, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 0u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 81, 7, 33, 3},
    {"units", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 0, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 1u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 0u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 88, 6, 36, 3},
    {"across words", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 0, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 1u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 0u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 1, 94, 7, 39, 3},
    {"unknown", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 0, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 0u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 0u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 0, 101, 0, 42, 4},
    {"unknown twice", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 3, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 942}, {contents_keyword_methods, 0}, {contents_keyword_headlines, 0}, {contents_keyword_headlines, 1120}, 1u, {contents_keyword_headlines, 1120}, {contents_keyword_headlines, 2800}, 1u, {contents_keyword_headlines, 2800}, {contents_keyword_headlines, 3360}, 1u, {contents_keyword_keywords, 0}, {contents_keyword_keywords, 64}, {contents_keyword_keywords, 128}, {-1, 0}, {contents_keyword_keywords, 256}, {contents_keyword_keywords, 320}, 0, 101, 2, 46, 6},
    {"no list", {contents_keyword_console, 0}, {contents_keyword_word, 0}, 0, {contents_keyword_list, 0}, {contents_keyword_categories, 0}, {contents_keyword_categories, 0}, {contents_keyword_methods, 0}, {-1, 0}, {-1, 0}, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0, 103, 0, 52, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ContentsKeywordChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ContentsKeywordChange contents_keyword_changes[] = {
    {contents_keyword_console, 327708, 0x61},
    {contents_keyword_console, 327709, 0x32},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_console, 327708, 0x62},
    {contents_keyword_console, 327709, 0x31},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_categories, 626, 0x01},
    {contents_keyword_console, 327708, 0x63},
    {contents_keyword_console, 327709, 0x31},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_categories, 940, 0x01},
    {contents_keyword_console, 327708, 0x61},
    {contents_keyword_console, 327709, 0x32},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_console, 327708, 0x62},
    {contents_keyword_console, 327709, 0x31},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_categories, 626, 0x01},
    {contents_keyword_console, 327708, 0x61},
    {contents_keyword_console, 327709, 0x32},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_categories, 312, 0x01},
    {contents_keyword_console, 327708, 0x62},
    {contents_keyword_console, 327709, 0x31},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_categories, 626, 0x01},
    {contents_keyword_console, 327708, 0x63},
    {contents_keyword_console, 327709, 0x31},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_console, 327708, 0x61},
    {contents_keyword_console, 327709, 0x32},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_categories, 312, 0x01},
    {contents_keyword_console, 327708, 0x62},
    {contents_keyword_console, 327709, 0x31},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_categories, 626, 0x01},
    {contents_keyword_console, 327708, 0x62},
    {contents_keyword_console, 327709, 0x31},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_categories, 626, 0x01},
    {contents_keyword_word, 0, 0x6c},
    {contents_keyword_word, 1, 0x6f},
    {contents_keyword_word, 2, 0x63},
    {contents_keyword_word, 3, 0x61},
    {contents_keyword_word, 4, 0x74},
    {contents_keyword_word, 5, 0x6f},
    {contents_keyword_word, 6, 0x72},
    {contents_keyword_console, 327708, 0x62},
    {contents_keyword_console, 327709, 0x31},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_categories, 626, 0x01},
    {contents_keyword_console, 327708, 0x62},
    {contents_keyword_console, 327709, 0x33},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_console, 327708, 0x63},
    {contents_keyword_console, 327709, 0x31},
    {contents_keyword_console, 327710, 0x2e},
    {contents_keyword_console, 327711, 0x68},
    {contents_keyword_console, 327712, 0x74},
    {contents_keyword_console, 327713, 0x6d},
    {contents_keyword_categories, 940, 0x01},
    {contents_keyword_word, 0, 0x64},
    {contents_keyword_word, 7, 0x6c},
};
enum ContentsKeywordCalled : uint8_t { contents_keyword_calls_open_page, contents_keyword_calls_make_rows, contents_keyword_calls_select_row, contents_keyword_calls_allocate, contents_keyword_calls_release, contents_keyword_calls_message };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ContentsKeywordCall {
    ContentsKeywordCalled called{};
    uint8_t argument_count{};
    ContentsKeywordRef arguments[6]{};
    ContentsKeywordRef result{};
};
inline constexpr ContentsKeywordCall contents_keyword_calls[] = {
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 2}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 4}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 8}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 2}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 4}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 2}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 4}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 8}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 2}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 4}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 4}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 4}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 6}}, {-1, 0}},
    {contents_keyword_calls_open_page, 3, {{contents_keyword_console, 0}, {contents_keyword_console, 327708}, {-1, 1}}, {-1, 0}},
    {contents_keyword_calls_make_rows, 2, {{contents_keyword_console, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_select_row, 2, {{contents_keyword_list, 0}, {-1, 8}}, {-1, 0}},
    {contents_keyword_calls_allocate, 1, {{-1, 33}}, {contents_keyword_box_text, 0}},
    {contents_keyword_calls_allocate, 1, {{-1, 135}}, {contents_keyword_box_text, 0}},
    {contents_keyword_calls_message, 6, {{contents_keyword_box_text, 0}, {contents_keyword_box_text, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_release, 1, {{contents_keyword_box_text, 0}}, {-1, 0}},
    {contents_keyword_calls_allocate, 1, {{-1, 33}}, {contents_keyword_box_text, 0}},
    {contents_keyword_calls_allocate, 1, {{-1, 65}}, {contents_keyword_box_text, 0}},
    {contents_keyword_calls_release, 1, {{contents_keyword_box_text, 0}}, {-1, 0}},
    {contents_keyword_calls_allocate, 1, {{-1, 135}}, {contents_keyword_box_text, 0}},
    {contents_keyword_calls_message, 6, {{contents_keyword_box_text, 0}, {contents_keyword_box_text, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_release, 1, {{contents_keyword_box_text, 0}}, {-1, 0}},
    {contents_keyword_calls_allocate, 1, {{-1, 33}}, {contents_keyword_box_text, 0}},
    {contents_keyword_calls_allocate, 1, {{-1, 135}}, {contents_keyword_box_text, 0}},
    {contents_keyword_calls_message, 6, {{contents_keyword_box_text, 0}, {contents_keyword_box_text, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {contents_keyword_calls_release, 1, {{contents_keyword_box_text, 0}}, {-1, 0}},
};
// End of reference cases mzjvgvkhrj.

// Reference cases, generated: set gjnphsmmnr, 18 cases. Do not edit by hand.
enum PageFieldsBuffer : int8_t { page_fields_console, page_fields_holder, page_fields_page, page_fields_value, page_fields_heap };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageFieldsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PageFieldsCase {
    const char* name{};
    PageFieldsRef self{};
    PageFieldsRef text{};
    uint32_t console_table{};
    PageFieldsRef holder_text{};
    PageFieldsRef open_console{};
    int32_t result{};
    /// Index into page_fields_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into page_fields_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PageFieldsCase page_fields_cases[] = {
    {"<$NAME|no$>", {page_fields_console, 0}, {page_fields_holder, 0}, 0u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 0, 11, 0, 8},
    {"<$NAME|no$> with fields", {page_fields_console, 0}, {page_fields_holder, 0}, 55u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 11, 16, 8, 12},
    {"a<$NAME|no$>b<$NONE|7$>.", {page_fields_console, 0}, {page_fields_holder, 0}, 0u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 27, 23, 20, 12},
    {"a<$NAME|no$>b<$NONE|7$>. with fields", {page_fields_console, 0}, {page_fields_holder, 0}, 55u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 50, 23, 32, 16},
    {"<$NONE$>|", {page_fields_console, 0}, {page_fields_holder, 0}, 0u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 73, 12, 48, 8},
    {"<$NONE$>| with fields", {page_fields_console, 0}, {page_fields_holder, 0}, 55u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 85, 12, 56, 10},
    {"<$NONE|$>x", {page_fields_console, 0}, {page_fields_holder, 0}, 0u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 97, 10, 66, 8},
    {"<$NONE|$>x with fields", {page_fields_console, 0}, {page_fields_holder, 0}, 55u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 107, 10, 74, 10},
    {"c<$NAME|no", {page_fields_console, 0}, {page_fields_holder, 0}, 0u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 117, 12, 84, 8},
    {"c<$NAME|no with fields", {page_fields_console, 0}, {page_fields_holder, 0}, 55u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 129, 17, 92, 12},
    {"c<$", {page_fields_console, 0}, {page_fields_holder, 0}, 0u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 146, 2, 104, 4},
    {"c<$ with fields", {page_fields_console, 0}, {page_fields_holder, 0}, 55u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 148, 2, 108, 6},
    {"<$NAME|a>b$>c", {page_fields_console, 0}, {page_fields_holder, 0}, 0u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 150, 13, 114, 8},
    {"<$NAME|a>b$>c with fields", {page_fields_console, 0}, {page_fields_holder, 0}, 55u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 163, 17, 122, 12},
    {"a < $ b", {page_fields_console, 0}, {page_fields_holder, 0}, 0u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 180, 8, 134, 4},
    {"a < $ b with fields", {page_fields_console, 0}, {page_fields_holder, 0}, 55u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 188, 8, 138, 4},
    {"<$NONE|a|b$>", {page_fields_console, 0}, {page_fields_holder, 0}, 0u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 196, 12, 142, 8},
    {"<$NONE|a|b$> with fields", {page_fields_console, 0}, {page_fields_holder, 0}, 55u, {page_fields_page, 0}, {page_fields_console, 0}, 1, 208, 12, 150, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PageFieldsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PageFieldsChange page_fields_changes[] = {
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x41},
    {page_fields_heap, 259, 0x4d},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 512, 0x6e},
    {page_fields_heap, 513, 0x6f},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x41},
    {page_fields_heap, 771, 0x4d},
    {page_fields_heap, 772, 0x45},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x41},
    {page_fields_heap, 259, 0x4d},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 512, 0x4f},
    {page_fields_heap, 513, 0x61},
    {page_fields_heap, 514, 0x5f},
    {page_fields_heap, 515, 0x74},
    {page_fields_heap, 516, 0x65},
    {page_fields_heap, 517, 0x73},
    {page_fields_heap, 518, 0x74},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x41},
    {page_fields_heap, 771, 0x4d},
    {page_fields_heap, 772, 0x45},
    {page_fields_holder, 1, 0x23},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x41},
    {page_fields_heap, 259, 0x4d},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 513, 0x4e},
    {page_fields_heap, 514, 0x4f},
    {page_fields_heap, 515, 0x4e},
    {page_fields_heap, 516, 0x45},
    {page_fields_heap, 768, 0x61},
    {page_fields_heap, 769, 0x6e},
    {page_fields_heap, 770, 0x6f},
    {page_fields_heap, 771, 0x62},
    {page_fields_heap, 772, 0x37},
    {page_fields_heap, 773, 0x2e},
    {page_fields_heap, 1025, 0x4e},
    {page_fields_heap, 1026, 0x41},
    {page_fields_heap, 1027, 0x4d},
    {page_fields_heap, 1028, 0x45},
    {page_fields_heap, 1281, 0x4e},
    {page_fields_heap, 1282, 0x4f},
    {page_fields_heap, 1283, 0x4e},
    {page_fields_heap, 1284, 0x45},
    {page_fields_holder, 1, 0x23},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x41},
    {page_fields_heap, 259, 0x4d},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 513, 0x4e},
    {page_fields_heap, 514, 0x4f},
    {page_fields_heap, 515, 0x4e},
    {page_fields_heap, 516, 0x45},
    {page_fields_heap, 768, 0x61},
    {page_fields_heap, 769, 0x6e},
    {page_fields_heap, 770, 0x6f},
    {page_fields_heap, 771, 0x62},
    {page_fields_heap, 772, 0x37},
    {page_fields_heap, 773, 0x2e},
    {page_fields_heap, 1025, 0x4e},
    {page_fields_heap, 1026, 0x41},
    {page_fields_heap, 1027, 0x4d},
    {page_fields_heap, 1028, 0x45},
    {page_fields_heap, 1281, 0x4e},
    {page_fields_heap, 1282, 0x4f},
    {page_fields_heap, 1283, 0x4e},
    {page_fields_heap, 1284, 0x45},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x4f},
    {page_fields_heap, 259, 0x4e},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 261, 0x24},
    {page_fields_heap, 512, 0x7c},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x4f},
    {page_fields_heap, 771, 0x4e},
    {page_fields_heap, 772, 0x45},
    {page_fields_heap, 773, 0x24},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x4f},
    {page_fields_heap, 259, 0x4e},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 261, 0x24},
    {page_fields_heap, 512, 0x7c},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x4f},
    {page_fields_heap, 771, 0x4e},
    {page_fields_heap, 772, 0x45},
    {page_fields_heap, 773, 0x24},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x4f},
    {page_fields_heap, 259, 0x4e},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 512, 0x78},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x4f},
    {page_fields_heap, 771, 0x4e},
    {page_fields_heap, 772, 0x45},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x4f},
    {page_fields_heap, 259, 0x4e},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 512, 0x78},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x4f},
    {page_fields_heap, 771, 0x4e},
    {page_fields_heap, 772, 0x45},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x41},
    {page_fields_heap, 259, 0x4d},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 512, 0x63},
    {page_fields_heap, 513, 0x6e},
    {page_fields_heap, 514, 0x6f},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x41},
    {page_fields_heap, 771, 0x4d},
    {page_fields_heap, 772, 0x45},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x41},
    {page_fields_heap, 259, 0x4d},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 512, 0x63},
    {page_fields_heap, 513, 0x4f},
    {page_fields_heap, 514, 0x61},
    {page_fields_heap, 515, 0x5f},
    {page_fields_heap, 516, 0x74},
    {page_fields_heap, 517, 0x65},
    {page_fields_heap, 518, 0x73},
    {page_fields_heap, 519, 0x74},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x41},
    {page_fields_heap, 771, 0x4d},
    {page_fields_heap, 772, 0x45},
    {page_fields_holder, 1, 0x21},
    {page_fields_heap, 256, 0x63},
    {page_fields_holder, 1, 0x21},
    {page_fields_heap, 256, 0x63},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x41},
    {page_fields_heap, 259, 0x4d},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 512, 0x61},
    {page_fields_heap, 513, 0x3e},
    {page_fields_heap, 514, 0x62},
    {page_fields_heap, 515, 0x63},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x41},
    {page_fields_heap, 771, 0x4d},
    {page_fields_heap, 772, 0x45},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x41},
    {page_fields_heap, 259, 0x4d},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 512, 0x4f},
    {page_fields_heap, 513, 0x61},
    {page_fields_heap, 514, 0x5f},
    {page_fields_heap, 515, 0x74},
    {page_fields_heap, 516, 0x65},
    {page_fields_heap, 517, 0x73},
    {page_fields_heap, 518, 0x74},
    {page_fields_heap, 519, 0x63},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x41},
    {page_fields_heap, 771, 0x4d},
    {page_fields_heap, 772, 0x45},
    {page_fields_holder, 1, 0x21},
    {page_fields_heap, 256, 0x61},
    {page_fields_heap, 257, 0x20},
    {page_fields_heap, 258, 0x3c},
    {page_fields_heap, 259, 0x20},
    {page_fields_heap, 260, 0x24},
    {page_fields_heap, 261, 0x20},
    {page_fields_heap, 262, 0x62},
    {page_fields_holder, 1, 0x21},
    {page_fields_heap, 256, 0x61},
    {page_fields_heap, 257, 0x20},
    {page_fields_heap, 258, 0x3c},
    {page_fields_heap, 259, 0x20},
    {page_fields_heap, 260, 0x24},
    {page_fields_heap, 261, 0x20},
    {page_fields_heap, 262, 0x62},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x4f},
    {page_fields_heap, 259, 0x4e},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 512, 0x61},
    {page_fields_heap, 513, 0x7c},
    {page_fields_heap, 514, 0x62},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x4f},
    {page_fields_heap, 771, 0x4e},
    {page_fields_heap, 772, 0x45},
    {page_fields_holder, 1, 0x22},
    {page_fields_heap, 257, 0x4e},
    {page_fields_heap, 258, 0x4f},
    {page_fields_heap, 259, 0x4e},
    {page_fields_heap, 260, 0x45},
    {page_fields_heap, 512, 0x61},
    {page_fields_heap, 513, 0x7c},
    {page_fields_heap, 514, 0x62},
    {page_fields_heap, 769, 0x4e},
    {page_fields_heap, 770, 0x4f},
    {page_fields_heap, 771, 0x4e},
    {page_fields_heap, 772, 0x45},
};
enum PageFieldsCalled : uint8_t { page_fields_calls_text_value, page_fields_calls_allocate, page_fields_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PageFieldsCall {
    PageFieldsCalled called{};
    uint8_t argument_count{};
    PageFieldsRef arguments[3]{};
    PageFieldsRef result{};
};
inline constexpr PageFieldsCall page_fields_calls[] = {
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 3}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 257}, {-2, 0}}, {-1, 1}},
    {page_fields_calls_release, 1, {{page_fields_value, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 8}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 769}, {-2, 0}}, {-1, 1}},
    {page_fields_calls_release, 1, {{page_fields_value, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 512}},
    {page_fields_calls_release, 1, {{page_fields_heap, 512}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 7}}, {page_fields_heap, 768}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 1024}},
    {page_fields_calls_release, 1, {{page_fields_heap, 1024}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 1280}},
    {page_fields_calls_release, 1, {{page_fields_heap, 1280}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 257}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 512}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 513}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 512}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 7}}, {page_fields_heap, 768}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 1024}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 1025}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 1024}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 1280}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 1281}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 1280}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 2}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 257}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 2}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 769}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 2}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 257}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 2}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 769}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 4}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 257}, {-2, 0}}, {-1, 1}},
    {page_fields_calls_release, 1, {{page_fields_value, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 9}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 769}, {-2, 0}}, {-1, 1}},
    {page_fields_calls_release, 1, {{page_fields_value, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 2}}, {page_fields_heap, 256}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 2}}, {page_fields_heap, 256}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 5}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 257}, {-2, 0}}, {-1, 1}},
    {page_fields_calls_release, 1, {{page_fields_value, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 9}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 769}, {-2, 0}}, {-1, 1}},
    {page_fields_calls_release, 1, {{page_fields_value, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 8}}, {page_fields_heap, 256}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 8}}, {page_fields_heap, 256}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 4}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 0}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 256}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 257}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 256}}, {-1, 0}},
    {page_fields_calls_allocate, 1, {{-1, 4}}, {page_fields_heap, 512}},
    {page_fields_calls_allocate, 1, {{-1, 33}}, {page_fields_heap, 768}},
    {page_fields_calls_text_value, 3, {{-1, 55}, {page_fields_heap, 769}, {-2, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 768}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_page, 0}}, {-1, 0}},
    {page_fields_calls_release, 1, {{page_fields_heap, 0}}, {-1, 0}},
};
// End of reference cases gjnphsmmnr.
// clang-format on

} // namespace by_test

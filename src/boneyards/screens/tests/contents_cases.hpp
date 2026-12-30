// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Known answers for a contents list: one record, its rows, a search by keyword
// and the fields of a page, one recorded case after another.
#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace by_test {

// clang-format off
inline constexpr oa::test::ReferenceCases contents_cases_file{"src/boneyards/screens/tests/cases/contents_cases.txt"};

enum ContentsRecordBuffer : int8_t { contents_record_kind_text, contents_record_id_text, contents_record_title_text, contents_record_sort_text, contents_record_parent_text, contents_record_head_text, contents_record_file_text, contents_record_console, contents_record_categories, contents_record_headlines, contents_record_words, contents_record_heap };

struct ContentsRecordCase {
    const char* name{};
    oa::test::Ref kind{};
    oa::test::Ref id{};
    oa::test::Ref title{};
    oa::test::Ref sort{};
    oa::test::Ref parent{};
    oa::test::Ref head{};
    oa::test::Ref file{};
    uint32_t record{};
    uint32_t context{};
    oa::test::Ref console_begin{};
    oa::test::Ref console_end{};
    int32_t categories_id0{};
    int32_t categories_sort0{};
    oa::test::Ref categories_first0{};
    oa::test::Ref categories_last0{};
    int32_t categories_id1{};
    int32_t categories_sort1{};
    oa::test::Ref categories_first1{};
    oa::test::Ref categories_last1{};
    int32_t categories_id2{};
    int32_t categories_sort2{};
    oa::test::Ref categories_first2{};
    oa::test::Ref categories_last2{};
    int32_t headlines_sort0{};
    int32_t headlines_sort1{};
    int32_t headlines_sort2{};
    int32_t headlines_sort3{};
    int32_t headlines_sort4{};
    int32_t headlines_sort5{};
    oa::test::Ref open_console{};
    int32_t result{};
    /// Index into contents_record_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into contents_record_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ContentsRecordCalled : uint8_t { contents_record_calls_text_value, contents_record_calls_number_value, contents_record_calls_allocate, contents_record_calls_release, contents_record_calls_add_category, contents_record_calls_add_headline };
using ContentsRecordCall = oa::test::Call<ContentsRecordCalled, 3>;

inline const auto& contents_record_cases = contents_cases_file.cases<ContentsRecordCase, 10>("contents_record");
inline const auto& contents_record_changes = contents_cases_file.changes<70>("contents_record");
inline const auto& contents_record_calls = contents_cases_file.calls<ContentsRecordCalled, 3, 80>("contents_record");


enum ContentsRowsBuffer : int8_t { contents_rows_console, contents_rows_list, contents_rows_methods, contents_rows_categories, contents_rows_headlines, contents_rows_keywords, contents_rows_row };

struct ContentsRowsCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t open_first{};
    oa::test::Ref console_list{};
    oa::test::Ref console_begin{};
    oa::test::Ref console_end{};
    oa::test::Ref list_methods{};
    oa::test::Ref categories_first0{};
    oa::test::Ref categories_last0{};
    uint8_t categories_open0{};
    oa::test::Ref categories_first1{};
    oa::test::Ref categories_last1{};
    uint8_t categories_open1{};
    oa::test::Ref categories_first2{};
    oa::test::Ref categories_last2{};
    uint8_t categories_open2{};
    oa::test::Ref headlines_keywords0{};
    oa::test::Ref headlines_keywords1{};
    oa::test::Ref headlines_keywords2{};
    oa::test::Ref headlines_keywords3{};
    oa::test::Ref headlines_keywords4{};
    oa::test::Ref headlines_keywords5{};
    /// Index into contents_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into contents_rows_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ContentsRowsCalled : uint8_t { contents_rows_calls_clear_rows, contents_rows_calls_allocate, contents_rows_calls_category_row, contents_rows_calls_headline_row, contents_rows_calls_open_page, contents_rows_calls_select_row };
using ContentsRowsCall = oa::test::Call<ContentsRowsCalled, 4>;

inline const auto& contents_rows_cases = contents_cases_file.cases<ContentsRowsCase, 10>("contents_rows");
inline const auto& contents_rows_changes = contents_cases_file.changes<29>("contents_rows");
inline const auto& contents_rows_calls = contents_cases_file.calls<ContentsRowsCalled, 4, 96>("contents_rows");


enum ContentsKeywordBuffer : int8_t { contents_keyword_console, contents_keyword_list, contents_keyword_methods, contents_keyword_categories, contents_keyword_headlines, contents_keyword_keywords, contents_keyword_word, contents_keyword_box_text };

struct ContentsKeywordCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref wanted{};
    int32_t nth{};
    oa::test::Ref console_list{};
    oa::test::Ref console_begin{};
    oa::test::Ref console_end{};
    oa::test::Ref list_methods{};
    oa::test::Ref categories_first0{};
    oa::test::Ref categories_last0{};
    uint8_t categories_open0{};
    oa::test::Ref categories_first1{};
    oa::test::Ref categories_last1{};
    uint8_t categories_open1{};
    oa::test::Ref categories_first2{};
    oa::test::Ref categories_last2{};
    uint8_t categories_open2{};
    oa::test::Ref headlines_keywords0{};
    oa::test::Ref headlines_keywords1{};
    oa::test::Ref headlines_keywords2{};
    oa::test::Ref headlines_keywords3{};
    oa::test::Ref headlines_keywords4{};
    oa::test::Ref headlines_keywords5{};
    int32_t result{};
    /// Index into contents_keyword_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into contents_keyword_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ContentsKeywordCalled : uint8_t { contents_keyword_calls_open_page, contents_keyword_calls_make_rows, contents_keyword_calls_select_row, contents_keyword_calls_allocate, contents_keyword_calls_release, contents_keyword_calls_message };
using ContentsKeywordCall = oa::test::Call<ContentsKeywordCalled, 6>;

inline const auto& contents_keyword_cases = contents_cases_file.cases<ContentsKeywordCase, 17>("contents_keyword");
inline const auto& contents_keyword_changes = contents_cases_file.changes<103>("contents_keyword");
inline const auto& contents_keyword_calls = contents_cases_file.calls<ContentsKeywordCalled, 6, 56>("contents_keyword");


enum PageFieldsBuffer : int8_t { page_fields_console, page_fields_holder, page_fields_page, page_fields_value, page_fields_heap };

struct PageFieldsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    uint32_t console_table{};
    oa::test::Ref holder_text{};
    oa::test::Ref open_console{};
    int32_t result{};
    /// Index into page_fields_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into page_fields_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PageFieldsCalled : uint8_t { page_fields_calls_text_value, page_fields_calls_allocate, page_fields_calls_release };
using PageFieldsCall = oa::test::Call<PageFieldsCalled, 3>;

inline const auto& page_fields_cases = contents_cases_file.cases<PageFieldsCase, 18>("page_fields");
inline const auto& page_fields_changes = contents_cases_file.changes<220>("page_fields");
inline const auto& page_fields_calls = contents_cases_file.calls<PageFieldsCalled, 3, 160>("page_fields");

// clang-format on

} // namespace by_test

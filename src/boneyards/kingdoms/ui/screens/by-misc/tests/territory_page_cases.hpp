// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded cases of the texts the Crusades' answers give a territory's page.
#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <string_view>

// clang-format off

inline constexpr oa::test::ReferenceCases territory_page_cases_file{"src/boneyards/kingdoms/ui/screens/by-misc/tests/cases/territory_page_cases.txt"};

enum OpenPageBuffer : int8_t { open_page_console_bytes, open_page_needed_bytes, open_page_dialog_bytes, open_page_list_bytes, open_page_territories, open_page_names, open_page_sent, open_page_field_name, open_page_heap_bytes, open_page_page_bytes, open_page_bag_bytes, open_page_words };

struct OpenPageCase {
    const char* name{};
    uint32_t index{};
    oa::test::Ref page{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref console_bytes_needed{};
    oa::test::Ref console_bytes_needed_end{};
    oa::test::Ref console_bytes_needed_room{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs[2]{};
    oa::test::Ref territories_t0_name{};
    uint32_t territories_t0_name_length{};
    uint32_t territories_t0_name_room{};
    oa::test::Ref territories_t0_description{};
    uint32_t territories_t0_description_length{};
    uint32_t territories_t0_description_room{};
    oa::test::Ref territories_t0_map_type{};
    uint32_t territories_t0_map_type_length{};
    uint32_t territories_t0_map_type_room{};
    oa::test::Ref territories_t1_name{};
    uint32_t territories_t1_name_length{};
    uint32_t territories_t1_name_room{};
    oa::test::Ref territories_t1_description{};
    uint32_t territories_t1_description_length{};
    uint32_t territories_t1_description_room{};
    oa::test::Ref territories_t1_map_type{};
    uint32_t territories_t1_map_type_length{};
    uint32_t territories_t1_map_type_room{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into open_page_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenPageCalled : uint8_t { open_page_calls_read_number, open_page_calls_read_text, open_page_calls_set_field, open_page_calls_first_field, open_page_calls_next_field, open_page_calls_field_type, open_page_calls_field_key, open_page_calls_field_int, open_page_calls_field_uint, open_page_calls_field_text, open_page_calls_lay_out, open_page_calls_free_memory, open_page_calls_new_memory };

inline const auto& open_page_cases = territory_page_cases_file.cases<OpenPageCase, 4>("open_page");
inline const auto& open_page_calls = territory_page_cases_file.calls<OpenPageCalled, 3, 6>("open_page");


enum OverviewHonorBuffer : int8_t { overview_honor_console_bytes, overview_honor_needed_bytes, overview_honor_dialog_bytes, overview_honor_list_bytes, overview_honor_territories, overview_honor_names, overview_honor_sent, overview_honor_field_name, overview_honor_heap_bytes, overview_honor_page_bytes, overview_honor_bag_bytes };

struct OverviewHonorCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref console_bytes_needed{};
    oa::test::Ref console_bytes_needed_end{};
    oa::test::Ref console_bytes_needed_room{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs[7]{};
    oa::test::Ref territories_t0_name{};
    uint32_t territories_t0_name_length{};
    uint32_t territories_t0_name_room{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    oa::test::Ref territories_t1_name{};
    uint32_t territories_t1_name_length{};
    uint32_t territories_t1_name_room{};
    uint32_t territories_t1_id{};
    uint32_t territories_t1_owner{};
    oa::test::Ref territories_t2_name{};
    uint32_t territories_t2_name_length{};
    uint32_t territories_t2_name_room{};
    uint32_t territories_t2_id{};
    uint32_t territories_t2_owner{};
    oa::test::Ref territories_t3_name{};
    uint32_t territories_t3_name_length{};
    uint32_t territories_t3_name_room{};
    uint32_t territories_t3_id{};
    uint32_t territories_t3_owner{};
    oa::test::Ref territories_t4_name{};
    uint32_t territories_t4_name_length{};
    uint32_t territories_t4_name_room{};
    uint32_t territories_t4_id{};
    uint32_t territories_t4_owner{};
    oa::test::Ref territories_t5_name{};
    uint32_t territories_t5_name_length{};
    uint32_t territories_t5_name_room{};
    uint32_t territories_t5_id{};
    uint32_t territories_t5_owner{};
    oa::test::Ref territories_t6_name{};
    uint32_t territories_t6_name_length{};
    uint32_t territories_t6_name_room{};
    uint32_t territories_t6_id{};
    uint32_t territories_t6_owner{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into overview_honor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into overview_honor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OverviewHonorCalled : uint8_t { overview_honor_calls_read_number, overview_honor_calls_read_text, overview_honor_calls_set_field, overview_honor_calls_first_field, overview_honor_calls_next_field, overview_honor_calls_field_type, overview_honor_calls_field_key, overview_honor_calls_field_int, overview_honor_calls_field_uint, overview_honor_calls_field_text, overview_honor_calls_lay_out, overview_honor_calls_free_memory, overview_honor_calls_new_memory };

inline const auto& overview_honor_cases = territory_page_cases_file.cases<OverviewHonorCase, 11>("overview_honor");
inline const auto& overview_honor_changes = territory_page_cases_file.changes<525>("overview_honor");
inline const auto& overview_honor_calls = territory_page_cases_file.calls<OverviewHonorCalled, 3, 207>("overview_honor");


enum OverviewTerrorBuffer : int8_t { overview_terror_console_bytes, overview_terror_needed_bytes, overview_terror_dialog_bytes, overview_terror_list_bytes, overview_terror_territories, overview_terror_names, overview_terror_sent, overview_terror_field_name, overview_terror_heap_bytes, overview_terror_page_bytes, overview_terror_bag_bytes };

struct OverviewTerrorCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref console_bytes_needed{};
    oa::test::Ref console_bytes_needed_end{};
    oa::test::Ref console_bytes_needed_room{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs[7]{};
    oa::test::Ref territories_t0_name{};
    uint32_t territories_t0_name_length{};
    uint32_t territories_t0_name_room{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    oa::test::Ref territories_t1_name{};
    uint32_t territories_t1_name_length{};
    uint32_t territories_t1_name_room{};
    uint32_t territories_t1_id{};
    uint32_t territories_t1_owner{};
    oa::test::Ref territories_t2_name{};
    uint32_t territories_t2_name_length{};
    uint32_t territories_t2_name_room{};
    uint32_t territories_t2_id{};
    uint32_t territories_t2_owner{};
    oa::test::Ref territories_t3_name{};
    uint32_t territories_t3_name_length{};
    uint32_t territories_t3_name_room{};
    uint32_t territories_t3_id{};
    uint32_t territories_t3_owner{};
    oa::test::Ref territories_t4_name{};
    uint32_t territories_t4_name_length{};
    uint32_t territories_t4_name_room{};
    uint32_t territories_t4_id{};
    uint32_t territories_t4_owner{};
    oa::test::Ref territories_t5_name{};
    uint32_t territories_t5_name_length{};
    uint32_t territories_t5_name_room{};
    uint32_t territories_t5_id{};
    uint32_t territories_t5_owner{};
    oa::test::Ref territories_t6_name{};
    uint32_t territories_t6_name_length{};
    uint32_t territories_t6_name_room{};
    uint32_t territories_t6_id{};
    uint32_t territories_t6_owner{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into overview_terror_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into overview_terror_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OverviewTerrorCalled : uint8_t { overview_terror_calls_read_number, overview_terror_calls_read_text, overview_terror_calls_set_field, overview_terror_calls_first_field, overview_terror_calls_next_field, overview_terror_calls_field_type, overview_terror_calls_field_key, overview_terror_calls_field_int, overview_terror_calls_field_uint, overview_terror_calls_field_text, overview_terror_calls_lay_out, overview_terror_calls_free_memory, overview_terror_calls_new_memory };

inline const auto& overview_terror_cases = territory_page_cases_file.cases<OverviewTerrorCase, 11>("overview_terror");
inline const auto& overview_terror_changes = territory_page_cases_file.changes<491>("overview_terror");
inline const auto& overview_terror_calls = territory_page_cases_file.calls<OverviewTerrorCalled, 3, 207>("overview_terror");


enum OverviewShareBuffer : int8_t { overview_share_console_bytes, overview_share_needed_bytes, overview_share_dialog_bytes, overview_share_list_bytes, overview_share_territories, overview_share_names, overview_share_sent, overview_share_field_name, overview_share_heap_bytes, overview_share_page_bytes, overview_share_bag_bytes };

struct OverviewShareCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref console_bytes_needed{};
    oa::test::Ref console_bytes_needed_end{};
    oa::test::Ref console_bytes_needed_room{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs[29]{};
    uint32_t territories_t0_owner{};
    uint32_t territories_t1_owner{};
    uint32_t territories_t2_owner{};
    uint32_t territories_t3_owner{};
    uint32_t territories_t4_owner{};
    uint32_t territories_t5_owner{};
    uint32_t territories_t6_owner{};
    uint32_t territories_t7_owner{};
    uint32_t territories_t8_owner{};
    uint32_t territories_t9_owner{};
    uint32_t territories_t10_owner{};
    uint32_t territories_t11_owner{};
    uint32_t territories_t12_owner{};
    uint32_t territories_t13_owner{};
    uint32_t territories_t14_owner{};
    uint32_t territories_t15_owner{};
    uint32_t territories_t16_owner{};
    uint32_t territories_t17_owner{};
    uint32_t territories_t18_owner{};
    uint32_t territories_t19_owner{};
    uint32_t territories_t20_owner{};
    uint32_t territories_t21_owner{};
    uint32_t territories_t22_owner{};
    uint32_t territories_t23_owner{};
    uint32_t territories_t24_owner{};
    uint32_t territories_t25_owner{};
    uint32_t territories_t26_owner{};
    uint32_t territories_t27_owner{};
    uint32_t territories_t28_owner{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into overview_share_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into overview_share_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OverviewShareCalled : uint8_t { overview_share_calls_read_number, overview_share_calls_read_text, overview_share_calls_set_field, overview_share_calls_first_field, overview_share_calls_next_field, overview_share_calls_field_type, overview_share_calls_field_key, overview_share_calls_field_int, overview_share_calls_field_uint, overview_share_calls_field_text, overview_share_calls_lay_out, overview_share_calls_free_memory, overview_share_calls_new_memory };

inline const auto& overview_share_cases = territory_page_cases_file.cases<OverviewShareCase, 11>("overview_share");
inline const auto& overview_share_changes = territory_page_cases_file.changes<39>("overview_share");
inline const auto& overview_share_calls = territory_page_cases_file.calls<OverviewShareCalled, 3, 132>("overview_share");


enum OverviewHundredBuffer : int8_t { overview_hundred_console_bytes, overview_hundred_needed_bytes, overview_hundred_dialog_bytes, overview_hundred_list_bytes, overview_hundred_territories, overview_hundred_names, overview_hundred_sent, overview_hundred_field_name, overview_hundred_heap_bytes, overview_hundred_page_bytes, overview_hundred_bag_bytes };

struct OverviewHundredCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref console_bytes_needed{};
    oa::test::Ref console_bytes_needed_end{};
    oa::test::Ref console_bytes_needed_room{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs[100]{};
    uint32_t territories_t0_owner{};
    uint32_t territories_t1_owner{};
    uint32_t territories_t2_owner{};
    uint32_t territories_t3_owner{};
    uint32_t territories_t4_owner{};
    uint32_t territories_t5_owner{};
    uint32_t territories_t6_owner{};
    uint32_t territories_t7_owner{};
    uint32_t territories_t8_owner{};
    uint32_t territories_t9_owner{};
    uint32_t territories_t10_owner{};
    uint32_t territories_t11_owner{};
    uint32_t territories_t12_owner{};
    uint32_t territories_t13_owner{};
    uint32_t territories_t14_owner{};
    uint32_t territories_t15_owner{};
    uint32_t territories_t16_owner{};
    uint32_t territories_t17_owner{};
    uint32_t territories_t18_owner{};
    uint32_t territories_t19_owner{};
    uint32_t territories_t20_owner{};
    uint32_t territories_t21_owner{};
    uint32_t territories_t22_owner{};
    uint32_t territories_t23_owner{};
    uint32_t territories_t24_owner{};
    uint32_t territories_t25_owner{};
    uint32_t territories_t26_owner{};
    uint32_t territories_t27_owner{};
    uint32_t territories_t28_owner{};
    uint32_t territories_t29_owner{};
    uint32_t territories_t30_owner{};
    uint32_t territories_t31_owner{};
    uint32_t territories_t32_owner{};
    uint32_t territories_t33_owner{};
    uint32_t territories_t34_owner{};
    uint32_t territories_t35_owner{};
    uint32_t territories_t36_owner{};
    uint32_t territories_t37_owner{};
    uint32_t territories_t38_owner{};
    uint32_t territories_t39_owner{};
    uint32_t territories_t40_owner{};
    uint32_t territories_t41_owner{};
    uint32_t territories_t42_owner{};
    uint32_t territories_t43_owner{};
    uint32_t territories_t44_owner{};
    uint32_t territories_t45_owner{};
    uint32_t territories_t46_owner{};
    uint32_t territories_t47_owner{};
    uint32_t territories_t48_owner{};
    uint32_t territories_t49_owner{};
    uint32_t territories_t50_owner{};
    uint32_t territories_t51_owner{};
    uint32_t territories_t52_owner{};
    uint32_t territories_t53_owner{};
    uint32_t territories_t54_owner{};
    uint32_t territories_t55_owner{};
    uint32_t territories_t56_owner{};
    uint32_t territories_t57_owner{};
    uint32_t territories_t58_owner{};
    uint32_t territories_t59_owner{};
    uint32_t territories_t60_owner{};
    uint32_t territories_t61_owner{};
    uint32_t territories_t62_owner{};
    uint32_t territories_t63_owner{};
    uint32_t territories_t64_owner{};
    uint32_t territories_t65_owner{};
    uint32_t territories_t66_owner{};
    uint32_t territories_t67_owner{};
    uint32_t territories_t68_owner{};
    uint32_t territories_t69_owner{};
    uint32_t territories_t70_owner{};
    uint32_t territories_t71_owner{};
    uint32_t territories_t72_owner{};
    uint32_t territories_t73_owner{};
    uint32_t territories_t74_owner{};
    uint32_t territories_t75_owner{};
    uint32_t territories_t76_owner{};
    uint32_t territories_t77_owner{};
    uint32_t territories_t78_owner{};
    uint32_t territories_t79_owner{};
    uint32_t territories_t80_owner{};
    uint32_t territories_t81_owner{};
    uint32_t territories_t82_owner{};
    uint32_t territories_t83_owner{};
    uint32_t territories_t84_owner{};
    uint32_t territories_t85_owner{};
    uint32_t territories_t86_owner{};
    uint32_t territories_t87_owner{};
    uint32_t territories_t88_owner{};
    uint32_t territories_t89_owner{};
    uint32_t territories_t90_owner{};
    uint32_t territories_t91_owner{};
    uint32_t territories_t92_owner{};
    uint32_t territories_t93_owner{};
    uint32_t territories_t94_owner{};
    uint32_t territories_t95_owner{};
    uint32_t territories_t96_owner{};
    uint32_t territories_t97_owner{};
    uint32_t territories_t98_owner{};
    uint32_t territories_t99_owner{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into overview_hundred_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into overview_hundred_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OverviewHundredCalled : uint8_t { overview_hundred_calls_read_number, overview_hundred_calls_read_text, overview_hundred_calls_set_field, overview_hundred_calls_first_field, overview_hundred_calls_next_field, overview_hundred_calls_field_type, overview_hundred_calls_field_key, overview_hundred_calls_field_int, overview_hundred_calls_field_uint, overview_hundred_calls_field_text, overview_hundred_calls_lay_out, overview_hundred_calls_free_memory, overview_hundred_calls_new_memory };

inline const auto& overview_hundred_cases = territory_page_cases_file.cases<OverviewHundredCase, 5>("overview_hundred");
inline const auto& overview_hundred_changes = territory_page_cases_file.changes<18>("overview_hundred");
inline const auto& overview_hundred_calls = territory_page_cases_file.calls<OverviewHundredCalled, 3, 60>("overview_hundred");


enum SentFieldsBuffer : int8_t { sent_fields_console_bytes, sent_fields_needed_bytes, sent_fields_dialog_bytes, sent_fields_list_bytes, sent_fields_territories, sent_fields_names, sent_fields_sent, sent_fields_field_name, sent_fields_heap_bytes, sent_fields_page_bytes, sent_fields_bag_bytes };

struct SentFieldsCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref console_bytes_needed{};
    oa::test::Ref console_bytes_needed_end{};
    oa::test::Ref console_bytes_needed_room{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into sent_fields_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sent_fields_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SentFieldsCalled : uint8_t { sent_fields_calls_read_number, sent_fields_calls_read_text, sent_fields_calls_set_field, sent_fields_calls_first_field, sent_fields_calls_next_field, sent_fields_calls_field_type, sent_fields_calls_field_key, sent_fields_calls_field_int, sent_fields_calls_field_uint, sent_fields_calls_field_text, sent_fields_calls_lay_out, sent_fields_calls_free_memory, sent_fields_calls_new_memory };

inline const auto& sent_fields_cases = territory_page_cases_file.cases<SentFieldsCase, 9>("sent_fields");
inline const auto& sent_fields_changes = territory_page_cases_file.changes<34>("sent_fields");
inline const auto& sent_fields_calls = territory_page_cases_file.calls<SentFieldsCalled, 3, 147>("sent_fields");


enum HistoryPageBuffer : int8_t { history_page_console_bytes, history_page_needed_bytes, history_page_dialog_bytes, history_page_list_bytes, history_page_territories, history_page_names, history_page_sent, history_page_field_name, history_page_heap_bytes, history_page_page_bytes, history_page_bag_bytes };

struct HistoryPageCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref console_bytes_needed{};
    oa::test::Ref console_bytes_needed_end{};
    oa::test::Ref console_bytes_needed_room{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into history_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into history_page_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HistoryPageCalled : uint8_t { history_page_calls_read_number, history_page_calls_read_text, history_page_calls_set_field, history_page_calls_first_field, history_page_calls_next_field, history_page_calls_field_type, history_page_calls_field_key, history_page_calls_field_int, history_page_calls_field_uint, history_page_calls_field_text, history_page_calls_lay_out, history_page_calls_free_memory, history_page_calls_new_memory };

inline const auto& history_page_cases = territory_page_cases_file.cases<HistoryPageCase, 5>("history_page");
inline const auto& history_page_changes = territory_page_cases_file.changes<45>("history_page");
inline const auto& history_page_calls = territory_page_cases_file.calls<HistoryPageCalled, 3, 67>("history_page");


enum MapPageBuffer : int8_t { map_page_console_bytes, map_page_needed_bytes, map_page_dialog_bytes, map_page_list_bytes, map_page_territories, map_page_names, map_page_sent, map_page_field_name, map_page_heap_bytes, map_page_page_bytes, map_page_bag_bytes };

struct MapPageCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref console_bytes_needed{};
    oa::test::Ref console_bytes_needed_end{};
    oa::test::Ref console_bytes_needed_room{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    oa::test::Ref territories_t0_map_text{};
    uint32_t territories_t0_map_length{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into map_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into map_page_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MapPageCalled : uint8_t { map_page_calls_read_number, map_page_calls_read_text, map_page_calls_set_field, map_page_calls_first_field, map_page_calls_next_field, map_page_calls_field_type, map_page_calls_field_key, map_page_calls_field_int, map_page_calls_field_uint, map_page_calls_field_text, map_page_calls_lay_out, map_page_calls_free_memory, map_page_calls_new_memory, map_page_calls_show_map };

inline const auto& map_page_cases = territory_page_cases_file.cases<MapPageCase, 8>("map_page");
inline const auto& map_page_changes = territory_page_cases_file.changes<106>("map_page");
inline const auto& map_page_calls = territory_page_cases_file.calls<MapPageCalled, 3, 129>("map_page");


enum ReconPageBuffer : int8_t { recon_page_console_bytes, recon_page_needed_bytes, recon_page_dialog_bytes, recon_page_list_bytes, recon_page_territories, recon_page_names, recon_page_sent, recon_page_field_name, recon_page_heap_bytes, recon_page_page_bytes, recon_page_bag_bytes };

struct ReconPageCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref bag{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref console_bytes_needed{};
    oa::test::Ref console_bytes_needed_end{};
    oa::test::Ref console_bytes_needed_room{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into recon_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into recon_page_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReconPageCalled : uint8_t { recon_page_calls_read_number, recon_page_calls_read_text, recon_page_calls_set_field, recon_page_calls_first_field, recon_page_calls_next_field, recon_page_calls_field_type, recon_page_calls_field_key, recon_page_calls_field_int, recon_page_calls_field_uint, recon_page_calls_field_text, recon_page_calls_lay_out, recon_page_calls_free_memory, recon_page_calls_new_memory };

inline const auto& recon_page_cases = territory_page_cases_file.cases<ReconPageCase, 3>("recon_page");
inline const auto& recon_page_changes = territory_page_cases_file.changes<276>("recon_page");
inline const auto& recon_page_calls = territory_page_cases_file.calls<ReconPageCalled, 3, 141>("recon_page");


enum MapBriefingBuffer : int8_t { map_briefing_console_bytes, map_briefing_needed_bytes, map_briefing_dialog_bytes, map_briefing_list_bytes, map_briefing_territories, map_briefing_names, map_briefing_sent, map_briefing_field_name, map_briefing_heap_bytes, map_briefing_page_bytes, map_briefing_bag_bytes, map_briefing_map_text, map_briefing_found, map_briefing_found_name, map_briefing_file_bytes };

struct MapBriefingCase {
    const char* name{};
    oa::test::Ref map{};
    oa::test::Ref bag{};
    int32_t console_bytes_selected{};
    oa::test::Ref console_bytes_dialog{};
    oa::test::Ref console_bytes_needed{};
    oa::test::Ref console_bytes_needed_end{};
    oa::test::Ref console_bytes_needed_room{};
    oa::test::Ref dialog_bytes_fields{};
    oa::test::Ref list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    oa::test::Ref found_first{};
    oa::test::Ref console{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into map_briefing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into map_briefing_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MapBriefingCalled : uint8_t { map_briefing_calls_read_number, map_briefing_calls_read_text, map_briefing_calls_set_field, map_briefing_calls_first_field, map_briefing_calls_next_field, map_briefing_calls_field_type, map_briefing_calls_field_key, map_briefing_calls_field_int, map_briefing_calls_field_uint, map_briefing_calls_field_text, map_briefing_calls_lay_out, map_briefing_calls_free_memory, map_briefing_calls_new_memory, map_briefing_calls_open_package, map_briefing_calls_close_package, map_briefing_calls_list_files, map_briefing_calls_free_name, map_briefing_calls_drop_name, map_briefing_calls_file_size, map_briefing_calls_read_file, map_briefing_calls_new_text, map_briefing_calls_free_text };

inline const auto& map_briefing_cases = territory_page_cases_file.cases<MapBriefingCase, 11>("map_briefing");
inline const auto& map_briefing_changes = territory_page_cases_file.changes<122>("map_briefing");
inline const auto& map_briefing_calls = territory_page_cases_file.calls<MapBriefingCalled, 4, 82>("map_briefing");


/// A text a case gave the page, in the order given. The text is null where the
/// record keeps its length only.
struct GivenText {
    int32_t test_case{};
    uint32_t length{};
    const char* text{};
};

inline constexpr GivenText overview_honor_given[] = {
    {0, 1u, "\x30"},
    {0, 1u, "\x30"},
    {1, 2u, "\x31\x34"},
    {1, 2u, "\x31\x34"},
    {1, 7u, "\x45\x73\x74\x6f\x72\x69\x6c"},
    {2, 2u, "\x31\x34"},
    {2, 2u, "\x31\x34"},
    {2, 26u, "\x45\x73\x74\x6f\x72\x69\x6c\x2c\x20\x4b\x61\x6e\x64\x72\x61\x2c\x20\x4c\x69\x68\x72\x20\x47\x61\x74\x65"},
    {2, 17u, "\x4b\x61\x6e\x64\x72\x61\x2c\x20\x4c\x69\x68\x72\x20\x47\x61\x74\x65"},
    {3, 2u, "\x32\x38"},
    {3, 2u, "\x32\x38"},
    {3, 25u, "\x54\x61\x72\x6f\x73\x20\x52\x65\x61\x63\x68\x2c\x20\x53\x75\x74\x65\x6b\x2c\x20\x41\x6c\x74\x75\x73"},
    {3, 11u, "\x54\x61\x72\x6f\x73\x20\x52\x65\x61\x63\x68"},
    {4, 2u, "\x31\x34"},
    {4, 2u, "\x31\x34"},
    {4, 14u, "\x45\x73\x74\x6f\x72\x69\x6c\x2c\x20\x53\x75\x74\x65\x6b"},
    {4, 7u, "\x45\x73\x74\x6f\x72\x69\x6c"},
    {5, 2u, "\x31\x34"},
    {5, 1u, "\x30"},
    {5, 12u, "\x56\x65\x6c\x64\x74\x2c\x20\x56\x65\x6c\x64\x74"},
    {6, 3u, "\x31\x30\x30"},
    {6, 1u, "\x30"},
    {6, 17u, "\x4b\x61\x6e\x64\x72\x61\x2c\x20\x4c\x69\x68\x72\x20\x47\x61\x74\x65"},
    {7, 1u, "\x30"},
    {7, 3u, "\x31\x30\x30"},
    {7, 23u, "\x41\x6c\x74\x75\x73\x2c\x20\x45\x73\x74\x6f\x72\x69\x6c\x2c\x20\x45\x73\x74\x6f\x72\x69\x6c"},
    {7, 23u, "\x41\x6c\x74\x75\x73\x2c\x20\x45\x73\x74\x6f\x72\x69\x6c\x2c\x20\x45\x73\x74\x6f\x72\x69\x6c"},
    {8, 2u, "\x34\x32"},
    {8, 2u, "\x35\x37"},
    {8, 5u, "\x41\x6c\x74\x75\x73"},
    {8, 5u, "\x41\x6c\x74\x75\x73"},
    {9, 2u, "\x34\x32"},
    {9, 2u, "\x34\x32"},
    {10, 2u, "\x32\x38"},
    {10, 2u, "\x37\x31"},
    {10, 25u, "\x53\x75\x74\x65\x6b\x2c\x20\x53\x75\x74\x65\x6b\x2c\x20\x54\x61\x72\x6f\x73\x20\x52\x65\x61\x63\x68"},
    {10, 25u, "\x53\x75\x74\x65\x6b\x2c\x20\x53\x75\x74\x65\x6b\x2c\x20\x54\x61\x72\x6f\x73\x20\x52\x65\x61\x63\x68"},
};

inline constexpr GivenText overview_terror_given[] = {
    {0, 1u, "\x30"},
    {0, 1u, "\x30"},
    {1, 2u, "\x31\x34"},
    {1, 2u, "\x31\x34"},
    {1, 7u, "\x45\x73\x74\x6f\x72\x69\x6c"},
    {1, 7u, "\x45\x73\x74\x6f\x72\x69\x6c"},
    {2, 2u, "\x31\x34"},
    {2, 2u, "\x31\x34"},
    {2, 26u, "\x45\x73\x74\x6f\x72\x69\x6c\x2c\x20\x4b\x61\x6e\x64\x72\x61\x2c\x20\x4c\x69\x68\x72\x20\x47\x61\x74\x65"},
    {2, 18u, "\x45\x73\x74\x6f\x72\x69\x6c\x2c\x20\x4c\x69\x68\x72\x20\x47\x61\x74\x65"},
    {3, 2u, "\x32\x38"},
    {3, 2u, "\x32\x38"},
    {3, 25u, "\x54\x61\x72\x6f\x73\x20\x52\x65\x61\x63\x68\x2c\x20\x53\x75\x74\x65\x6b\x2c\x20\x41\x6c\x74\x75\x73"},
    {3, 12u, "\x53\x75\x74\x65\x6b\x2c\x20\x41\x6c\x74\x75\x73"},
    {4, 2u, "\x31\x34"},
    {4, 2u, "\x31\x34"},
    {4, 14u, "\x45\x73\x74\x6f\x72\x69\x6c\x2c\x20\x53\x75\x74\x65\x6b"},
    {4, 5u, "\x53\x75\x74\x65\x6b"},
    {5, 2u, "\x31\x34"},
    {5, 1u, "\x30"},
    {5, 12u, "\x56\x65\x6c\x64\x74\x2c\x20\x56\x65\x6c\x64\x74"},
    {5, 12u, "\x56\x65\x6c\x64\x74\x2c\x20\x56\x65\x6c\x64\x74"},
    {6, 3u, "\x31\x30\x30"},
    {6, 1u, "\x30"},
    {6, 17u, "\x4b\x61\x6e\x64\x72\x61\x2c\x20\x4c\x69\x68\x72\x20\x47\x61\x74\x65"},
    {6, 17u, "\x4b\x61\x6e\x64\x72\x61\x2c\x20\x4c\x69\x68\x72\x20\x47\x61\x74\x65"},
    {7, 1u, "\x30"},
    {7, 3u, "\x31\x30\x30"},
    {7, 23u, "\x41\x6c\x74\x75\x73\x2c\x20\x45\x73\x74\x6f\x72\x69\x6c\x2c\x20\x45\x73\x74\x6f\x72\x69\x6c"},
    {8, 2u, "\x34\x32"},
    {8, 2u, "\x35\x37"},
    {8, 5u, "\x41\x6c\x74\x75\x73"},
    {9, 2u, "\x34\x32"},
    {9, 2u, "\x34\x32"},
    {10, 2u, "\x32\x38"},
    {10, 2u, "\x37\x31"},
    {10, 25u, "\x53\x75\x74\x65\x6b\x2c\x20\x53\x75\x74\x65\x6b\x2c\x20\x54\x61\x72\x6f\x73\x20\x52\x65\x61\x63\x68"},
};

inline constexpr GivenText overview_share_given[] = {
    {0, 1u, "\x30"},
    {0, 1u, "\x30"},
    {1, 3u, "\x31\x30\x30"},
    {1, 1u, "\x30"},
    {2, 1u, "\x30"},
    {2, 3u, "\x31\x30\x30"},
    {3, 1u, "\x33"},
    {3, 2u, "\x39\x36"},
    {4, 1u, "\x36"},
    {4, 2u, "\x31\x30"},
    {5, 2u, "\x32\x34"},
    {5, 2u, "\x33\x31"},
    {6, 2u, "\x34\x38"},
    {6, 2u, "\x35\x31"},
    {7, 2u, "\x35\x38"},
    {7, 2u, "\x34\x31"},
    {8, 2u, "\x36\x38"},
    {8, 2u, "\x31\x33"},
    {9, 2u, "\x39\x36"},
    {9, 1u, "\x33"},
    {10, 2u, "\x34\x34"},
    {10, 2u, "\x33\x37"},
};

inline constexpr GivenText overview_hundred_given[] = {
    {0, 2u, "\x32\x38"},
    {0, 2u, "\x35\x36"},
    {1, 2u, "\x35\x37"},
    {1, 2u, "\x32\x38"},
    {2, 1u, "\x37"},
    {2, 2u, "\x31\x34"},
    {3, 2u, "\x35\x35"},
    {3, 2u, "\x33\x35"},
    {4, 2u, "\x35\x36"},
    {4, 1u, "\x31"},
};

inline constexpr GivenText sent_fields_given[] = {
    {0, 1u, "\x37"},
    {1, 2u, "\x2d\x34"},
    {2, 11u, "\x2d\x32\x31\x34\x37\x34\x38\x33\x36\x34\x38"},
    {3, 1u, "\x39"},
    {4, 2u, "\x2d\x31"},
    {5, 17u, "\x53\x69\x65\x67\x65\x2c\x20\x6f\x66\x20\x20\x41\x6c\x74\x75\x73\x20"},
    {6, 0u, ""},
};

inline constexpr GivenText history_page_given[] = {
    {1, 7u, "\x2c\x20\x48\x6f\x6e\x6f\x72"},
    {1, 7u, "\x2c\x20\x48\x6f\x6e\x6f\x72"},
    {1, 7u, "\x2c\x20\x48\x6f\x6e\x6f\x72"},
    {2, 8u, "\x2c\x20\x54\x65\x72\x72\x6f\x72"},
    {2, 8u, "\x2c\x20\x54\x65\x72\x72\x6f\x72"},
    {2, 8u, "\x2c\x20\x54\x65\x72\x72\x6f\x72"},
};

inline constexpr GivenText map_page_given[] = {
    {0, 9u, "\x43\x6f\x6e\x74\x65\x73\x74\x65\x64"},
    {1, 14u, "\x4f\x72\x64\x65\x72\x20\x6f\x66\x20\x48\x6f\x6e\x6f\x72"},
    {2, 17u, nullptr},
    {3, 9u, "\x43\x6f\x6e\x74\x65\x73\x74\x65\x64"},
    {4, 9u, "\x43\x6f\x6e\x74\x65\x73\x74\x65\x64"},
    {4, 2u, "\x4f\x6e"},
    {4, 2u, "\x4f\x6e"},
    {4, 2u, "\x4f\x6e"},
    {5, 9u, "\x43\x6f\x6e\x74\x65\x73\x74\x65\x64"},
    {5, 2u, "\x4f\x6e"},
    {5, 2u, "\x4f\x6e"},
    {5, 2u, "\x4f\x6e"},
    {6, 14u, "\x4f\x72\x64\x65\x72\x20\x6f\x66\x20\x48\x6f\x6e\x6f\x72"},
    {6, 14u, "\x22\x53\x75\x74\x65\x6b\x27\x73\x20\x47\x61\x74\x65\x22"},
    {7, 14u, "\x4f\x72\x64\x65\x72\x20\x6f\x66\x20\x48\x6f\x6e\x6f\x72"},
    {7, 2u, "\x22\x22"},
};

inline constexpr GivenText recon_page_given[] = {
    {0, 6u, "\x2c\x45\x6c\x73\x69\x6e"},
    {0, 6u, "\x2c\x45\x6c\x73\x69\x6e"},
    {0, 6u, "\x2c\x45\x6c\x73\x69\x6e"},
    {0, 6u, "\x2c\x45\x6c\x73\x69\x6e"},
    {1, 14u, "\x2c\x48\x6f\x75\x73\x65\x20\x6f\x66\x20\x4c\x69\x68\x72"},
    {1, 14u, "\x2c\x48\x6f\x75\x73\x65\x20\x6f\x66\x20\x4c\x69\x68\x72"},
    {1, 14u, "\x2c\x48\x6f\x75\x73\x65\x20\x6f\x66\x20\x4c\x69\x68\x72"},
    {1, 14u, "\x2c\x48\x6f\x75\x73\x65\x20\x6f\x66\x20\x4c\x69\x68\x72"},
    {2, 1u, "\x2c"},
    {2, 1u, "\x2c"},
    {2, 1u, "\x2c"},
    {2, 1u, "\x2c"},
};

/// The list each overview-honor case was sent; null for none.
inline constexpr const char* overview_honor_lists[] = {
    nullptr,
    "\x32\x33",
    "\x32\x33\x20\x32\x65\x33\x20\x34\x61",
    "\x37\x20\x35\x20\x31",
    "\x32\x33\x20\x66\x66\x66\x20\x35",
    "\x36\x62\x20\x36\x62",
    "\x32\x45\x33\x20\x34\x41",
    "\x31\x20\x20\x32\x33",
    "\x31\x20\x78\x79\x7a\x20\x32\x33",
    "",
    "\x20\x35\x20\x37",
};

/// The list each overview-terror case was sent; null for none.
inline constexpr const char* overview_terror_lists[] = {
    nullptr,
    "\x32\x33",
    "\x32\x33\x20\x32\x65\x33\x20\x34\x61",
    "\x37\x20\x35\x20\x31",
    "\x32\x33\x20\x66\x66\x66\x20\x35",
    "\x36\x62\x20\x36\x62",
    "\x32\x45\x33\x20\x34\x41",
    "\x31\x20\x20\x32\x33",
    "\x31\x20\x78\x79\x7a\x20\x32\x33",
    "",
    "\x20\x35\x20\x37",
};

/// Who holds each territory in each overview-honor case, a digit each.
inline constexpr std::string_view overview_honor_owners[] = {
    "0000000",
    "0120000",
    "0120000",
    "1020102",
    "0200100",
    "0000010",
    "1111111",
    "2222222",
    "2121212",
    "1112220",
    "1122222",
};

/// Who holds each territory in each overview-terror case, a digit each.
inline constexpr std::string_view overview_terror_owners[] = {
    "0000000",
    "0120000",
    "0120000",
    "1020102",
    "0200100",
    "0000010",
    "1111111",
    "2222222",
    "2121212",
    "1112220",
    "1122222",
};

/// Who holds each territory in each overview-share case, a digit each.
inline constexpr std::string_view overview_share_owners[] = {
    "00000000000000000000000000000",
    "11111111111111111111111111111",
    "22222222222222222222222222222",
    "12222222222222222222222222222",
    "11222000000000000000000000000",
    "11111112222222220000000000000",
    "11111111111111222222222222222",
    "11111111111111111222222222222",
    "11111111111111111111222200000",
    "11111111111111111111111111112",
    "11111111111112222222222200000",
};

/// Who holds each territory in each overview-hundred case, a digit each.
inline constexpr std::string_view overview_hundred_owners[] = {
    "1111111111111111111111111111122222222222222222222222222222222222222222222222222222222200000000000000",
    "1111111111111111111111111111111111111111111111111111111111222222222222222222222222222200000000000000",
    "1111111222222222222220000000000000000000000000000000000000000000000000000000000000000000000000000000",
    "1111111111111111111111111111111111111111111111111111111222222222222222222222222222222222220000000000",
    "1111111111111111111111111111111111111111111111111111111120000000000000000000000000000000000000000000",
};

/// The text each map-page case was sent.
inline constexpr std::string_view map_page_texts[] = {
    {"", 0},
    {"", 0},
    {"", 0},
    {"", 0},
    {"", 0},
    {"", 0},
    {"\x53\x75\x74\x65\x6b\x27\x73\x20\x47\x61\x74\x65", 12},
    {"", 0},
};

/// The text each recon-page case was sent.
inline constexpr std::string_view recon_page_texts[] = {
    {"\x45\x6c\x73\x69\x6e", 5},
    {"\x48\x6f\x75\x73\x65\x20\x6f\x66\x20\x4c\x69\x68\x72", 13},
    {"", 0},
};

struct SentField {
    int32_t kind{}; ///< 1 a number, 2 a count, 3 a text
    uint32_t number{};
    std::string_view text{};
};

/// The field each sent-fields case was sent.
inline constexpr SentField sent_fields_inputs[] = {
    {1, 7u, {"", 0}},
    {1, 4294967292u, {"", 0}},
    {1, 2147483648u, {"", 0}},
    {2, 9u, {"", 0}},
    {2, 4294967295u, {"", 0}},
    {3, 0u, {"\x53\x69\x65\x67\x65\x2c\x20\x6f\x66\x20\x20\x41\x6c\x74\x75\x73\x20", 17}},
    {3, 0u, {"", 0}},
    {4, 0u, {"", 0}},
    {1, 0u, {"", 0}},
};

struct BriefingInput {
    int32_t package{}; ///< 0 none, 1 one with a map, 2 one without
    std::string_view text{};
};

/// What each map-briefing case read.
inline constexpr BriefingInput map_briefing_inputs[] = {
    {0, {"\x48\x6f\x6c\x64\x20\x74\x68\x65\x20\x67\x61\x74\x65\x2e", 14}},
    {1, {"\x48\x6f\x6c\x64\x20\x74\x68\x65\x20\x67\x61\x74\x65\x2e", 14}},
    {2, {"\x48\x6f\x6c\x64\x20\x74\x68\x65\x20\x67\x61\x74\x65\x2e", 14}},
    {0, {"", 0}},
    {0, {"\x48\x6f\x6c\x64\x2e\x0d\x0a\x20\x0d\x0a", 10}},
    {0, {"\x20\x20\x48\x6f\x6c\x64\x2e\x0d\x0a", 9}},
    {0, {"\x48\x6f\x6c\x64\x2e\x09", 6}},
    {0, {"\x20\x20\x20\x20", 4}},
    {0, {"\x0d\x0a\x0d\x0a", 4}},
    {0, {"\x78", 1}},
    {0, {"\x4f\x6e\x65\x2e\x0d\x0a\x0d\x0a\x54\x77\x6f\x2e\x20\x0a", 14}},
};

/// How many of its letters each map-briefing case gave the page; -1 for no text.
inline constexpr int32_t map_briefing_kept[] = {
    14,
    14,
    -1,
    -1,
    5,
    7,
    6,
    1,
    1,
    1,
    12,
};

// clang-format on

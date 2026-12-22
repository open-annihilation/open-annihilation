// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded cases of the texts the Crusades' answers give a territory's page.
#pragma once

#include <cstdint>
#include <string_view>

// clang-format off

// Reference cases, generated: set hgrpkxhrmh, 4 cases. Do not edit by hand.
enum OpenPageBuffer : int8_t { open_page_console_bytes, open_page_needed_bytes, open_page_dialog_bytes, open_page_list_bytes, open_page_territories, open_page_names, open_page_sent, open_page_field_name, open_page_heap_bytes, open_page_page_bytes, open_page_bag_bytes, open_page_words };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenPageRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OpenPageCase {
    const char* name{};
    uint32_t index{};
    OpenPageRef page{};
    int32_t console_bytes_selected{};
    OpenPageRef console_bytes_dialog{};
    OpenPageRef console_bytes_needed{};
    OpenPageRef console_bytes_needed_end{};
    OpenPageRef console_bytes_needed_room{};
    OpenPageRef dialog_bytes_fields{};
    OpenPageRef list_bytes_refs[2]{};
    OpenPageRef territories_t0_name{};
    uint32_t territories_t0_name_length{};
    uint32_t territories_t0_name_room{};
    OpenPageRef territories_t0_description{};
    uint32_t territories_t0_description_length{};
    uint32_t territories_t0_description_room{};
    OpenPageRef territories_t0_map_type{};
    uint32_t territories_t0_map_type_length{};
    uint32_t territories_t0_map_type_room{};
    OpenPageRef territories_t1_name{};
    uint32_t territories_t1_name_length{};
    uint32_t territories_t1_name_room{};
    OpenPageRef territories_t1_description{};
    uint32_t territories_t1_description_length{};
    uint32_t territories_t1_description_room{};
    OpenPageRef territories_t1_map_type{};
    uint32_t territories_t1_map_type_length{};
    uint32_t territories_t1_map_type_room{};
    OpenPageRef console{};
    OpenPageRef list_first{};
    OpenPageRef list_end{};
    uint32_t dialogs_open{};
    bool dialogs_open_written{};
    uint32_t dialogs_open_after{};
    /// Index into open_page_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OpenPageCase open_page_cases[] = {
    {"the first territory", 0u, {open_page_page_bytes, 0}, 5, {open_page_dialog_bytes, 0}, {open_page_needed_bytes, 0}, {open_page_needed_bytes, 0}, {-1, 939534848}, {open_page_page_bytes, 0}, {{open_page_territories, 0}, {open_page_territories, 576}}, {open_page_words, 1}, 5u, 5u, {open_page_words, 33}, 19u, 19u, {open_page_words, 65}, 7u, 7u, {open_page_words, 97}, 9u, 9u, {open_page_words, 129}, 14u, 14u, {open_page_words, 161}, 0u, 0u, {open_page_console_bytes, 0}, {open_page_list_bytes, 0}, {-1, 939535624}, 1u, false, 0, 0, 3},
    {"the second territory", 1u, {open_page_page_bytes, 0}, 5, {open_page_dialog_bytes, 0}, {open_page_needed_bytes, 0}, {open_page_needed_bytes, 0}, {-1, 939534848}, {open_page_page_bytes, 0}, {{open_page_territories, 0}, {open_page_territories, 576}}, {open_page_words, 1}, 5u, 5u, {open_page_words, 33}, 19u, 19u, {open_page_words, 65}, 7u, 7u, {open_page_words, 97}, 9u, 9u, {open_page_words, 129}, 14u, 14u, {open_page_words, 161}, 0u, 0u, {open_page_console_bytes, 0}, {open_page_list_bytes, 0}, {-1, 939535624}, 1u, false, 0, 3, 3},
    {"past the last territory", 2u, {open_page_page_bytes, 0}, 5, {open_page_dialog_bytes, 0}, {open_page_needed_bytes, 0}, {open_page_needed_bytes, 0}, {-1, 939534848}, {open_page_page_bytes, 0}, {{open_page_territories, 0}, {open_page_territories, 576}}, {open_page_words, 1}, 5u, 5u, {open_page_words, 33}, 19u, 19u, {open_page_words, 65}, 7u, 7u, {open_page_words, 97}, 9u, 9u, {open_page_words, 129}, 14u, 14u, {open_page_words, 161}, 0u, 0u, {open_page_console_bytes, 0}, {open_page_list_bytes, 0}, {-1, 939535624}, 1u, false, 0, 6, 0},
    {"no page open", 1u, {open_page_page_bytes, 0}, 5, {-1, 0}, {open_page_needed_bytes, 0}, {open_page_needed_bytes, 0}, {-1, 939534848}, {open_page_page_bytes, 0}, {{open_page_territories, 0}, {open_page_territories, 576}}, {open_page_words, 1}, 5u, 5u, {open_page_words, 33}, 19u, 19u, {open_page_words, 65}, 7u, 7u, {open_page_words, 97}, 9u, 9u, {open_page_words, 129}, 14u, 14u, {open_page_words, 161}, 0u, 0u, {open_page_console_bytes, 0}, {open_page_list_bytes, 0}, {-1, 939535624}, 1u, false, 0, 6, 0},
};
enum OpenPageCalled : uint8_t { open_page_calls_read_number, open_page_calls_read_text, open_page_calls_set_field, open_page_calls_first_field, open_page_calls_next_field, open_page_calls_field_type, open_page_calls_field_key, open_page_calls_field_int, open_page_calls_field_uint, open_page_calls_field_text, open_page_calls_lay_out, open_page_calls_free_memory, open_page_calls_new_memory };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenPageCall {
    OpenPageCalled called{};
    uint8_t argument_count{};
    OpenPageRef arguments[3]{};
    OpenPageRef result{};
};
inline constexpr OpenPageCall open_page_calls[] = {
    {open_page_calls_set_field, 3, {{open_page_page_bytes, 0}, {-3, 0}, {open_page_territories, 37}}, {-1, 0}},
    {open_page_calls_set_field, 3, {{open_page_page_bytes, 0}, {-3, 0}, {open_page_territories, 53}}, {-1, 0}},
    {open_page_calls_set_field, 3, {{open_page_page_bytes, 0}, {-3, 0}, {open_page_territories, 483}}, {-1, 0}},
    {open_page_calls_set_field, 3, {{open_page_page_bytes, 0}, {-3, 0}, {open_page_territories, 613}}, {-1, 0}},
    {open_page_calls_set_field, 3, {{open_page_page_bytes, 0}, {-3, 0}, {open_page_territories, 629}}, {-1, 0}},
    {open_page_calls_set_field, 3, {{open_page_page_bytes, 0}, {-3, 0}, {open_page_territories, 1059}}, {-1, 0}},
};
// End of reference cases hgrpkxhrmh.

// Reference cases, generated: set pvkhqvwhws, 11 cases. Do not edit by hand.
enum OverviewHonorBuffer : int8_t { overview_honor_console_bytes, overview_honor_needed_bytes, overview_honor_dialog_bytes, overview_honor_list_bytes, overview_honor_territories, overview_honor_names, overview_honor_sent, overview_honor_field_name, overview_honor_heap_bytes, overview_honor_page_bytes, overview_honor_bag_bytes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OverviewHonorRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OverviewHonorCase {
    const char* name{};
    uint32_t command{};
    OverviewHonorRef bag{};
    int32_t console_bytes_selected{};
    OverviewHonorRef console_bytes_dialog{};
    OverviewHonorRef console_bytes_needed{};
    OverviewHonorRef console_bytes_needed_end{};
    OverviewHonorRef console_bytes_needed_room{};
    OverviewHonorRef dialog_bytes_fields{};
    OverviewHonorRef list_bytes_refs[7]{};
    OverviewHonorRef territories_t0_name{};
    uint32_t territories_t0_name_length{};
    uint32_t territories_t0_name_room{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    OverviewHonorRef territories_t1_name{};
    uint32_t territories_t1_name_length{};
    uint32_t territories_t1_name_room{};
    uint32_t territories_t1_id{};
    uint32_t territories_t1_owner{};
    OverviewHonorRef territories_t2_name{};
    uint32_t territories_t2_name_length{};
    uint32_t territories_t2_name_room{};
    uint32_t territories_t2_id{};
    uint32_t territories_t2_owner{};
    OverviewHonorRef territories_t3_name{};
    uint32_t territories_t3_name_length{};
    uint32_t territories_t3_name_room{};
    uint32_t territories_t3_id{};
    uint32_t territories_t3_owner{};
    OverviewHonorRef territories_t4_name{};
    uint32_t territories_t4_name_length{};
    uint32_t territories_t4_name_room{};
    uint32_t territories_t4_id{};
    uint32_t territories_t4_owner{};
    OverviewHonorRef territories_t5_name{};
    uint32_t territories_t5_name_length{};
    uint32_t territories_t5_name_room{};
    uint32_t territories_t5_id{};
    uint32_t territories_t5_owner{};
    OverviewHonorRef territories_t6_name{};
    uint32_t territories_t6_name_length{};
    uint32_t territories_t6_name_room{};
    uint32_t territories_t6_id{};
    uint32_t territories_t6_owner{};
    OverviewHonorRef console{};
    OverviewHonorRef list_first{};
    OverviewHonorRef list_end{};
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
inline constexpr OverviewHonorCase overview_honor_cases[] = {
    {"no list", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 0u, {overview_honor_names, 33}, 7u, 7u, 35u, 0u, {overview_honor_names, 65}, 6u, 6u, 739u, 0u, {overview_honor_names, 97}, 9u, 9u, 74u, 0u, {overview_honor_names, 129}, 5u, 5u, 5u, 0u, {overview_honor_names, 161}, 5u, 5u, 107u, 0u, {overview_honor_names, 193}, 11u, 11u, 7u, 0u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 0, 2, 0, 12},
    {"one the side holds", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 0u, {overview_honor_names, 33}, 7u, 7u, 35u, 1u, {overview_honor_names, 65}, 6u, 6u, 739u, 2u, {overview_honor_names, 97}, 9u, 9u, 74u, 0u, {overview_honor_names, 129}, 5u, 5u, 5u, 0u, {overview_honor_names, 161}, 5u, 5u, 107u, 0u, {overview_honor_names, 193}, 11u, 11u, 7u, 0u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 2, 18, 12, 17},
    {"two of three", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 0u, {overview_honor_names, 33}, 7u, 7u, 35u, 1u, {overview_honor_names, 65}, 6u, 6u, 739u, 2u, {overview_honor_names, 97}, 9u, 9u, 74u, 0u, {overview_honor_names, 129}, 5u, 5u, 5u, 0u, {overview_honor_names, 161}, 5u, 5u, 107u, 0u, {overview_honor_names, 193}, 11u, 11u, 7u, 0u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 20, 90, 29, 22},
    {"in the order sent", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 1u, {overview_honor_names, 33}, 7u, 7u, 35u, 0u, {overview_honor_names, 65}, 6u, 6u, 739u, 2u, {overview_honor_names, 97}, 9u, 9u, 74u, 0u, {overview_honor_names, 129}, 5u, 5u, 5u, 1u, {overview_honor_names, 161}, 5u, 5u, 107u, 0u, {overview_honor_names, 193}, 11u, 11u, 7u, 2u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 110, 76, 51, 22},
    {"one the map does not hold", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 0u, {overview_honor_names, 33}, 7u, 7u, 35u, 2u, {overview_honor_names, 65}, 6u, 6u, 739u, 0u, {overview_honor_names, 97}, 9u, 9u, 74u, 0u, {overview_honor_names, 129}, 5u, 5u, 5u, 1u, {overview_honor_names, 161}, 5u, 5u, 107u, 0u, {overview_honor_names, 193}, 11u, 11u, 7u, 0u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 186, 46, 73, 22},
    {"one twice", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 0u, {overview_honor_names, 33}, 7u, 7u, 35u, 0u, {overview_honor_names, 65}, 6u, 6u, 739u, 0u, {overview_honor_names, 97}, 9u, 9u, 74u, 0u, {overview_honor_names, 129}, 5u, 5u, 5u, 0u, {overview_honor_names, 161}, 5u, 5u, 107u, 1u, {overview_honor_names, 193}, 11u, 11u, 7u, 0u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 232, 27, 95, 17},
    {"large letters", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 1u, {overview_honor_names, 33}, 7u, 7u, 35u, 1u, {overview_honor_names, 65}, 6u, 6u, 739u, 1u, {overview_honor_names, 97}, 9u, 9u, 74u, 1u, {overview_honor_names, 129}, 5u, 5u, 5u, 1u, {overview_honor_names, 161}, 5u, 5u, 107u, 1u, {overview_honor_names, 193}, 11u, 11u, 7u, 1u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 259, 38, 112, 17},
    {"two spaces", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 2u, {overview_honor_names, 33}, 7u, 7u, 35u, 2u, {overview_honor_names, 65}, 6u, 6u, 739u, 2u, {overview_honor_names, 97}, 9u, 9u, 74u, 2u, {overview_honor_names, 129}, 5u, 5u, 5u, 2u, {overview_honor_names, 161}, 5u, 5u, 107u, 2u, {overview_honor_names, 193}, 11u, 11u, 7u, 2u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 297, 96, 129, 22},
    {"a word", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 2u, {overview_honor_names, 33}, 7u, 7u, 35u, 1u, {overview_honor_names, 65}, 6u, 6u, 739u, 2u, {overview_honor_names, 97}, 9u, 9u, 74u, 1u, {overview_honor_names, 129}, 5u, 5u, 5u, 2u, {overview_honor_names, 161}, 5u, 5u, 107u, 1u, {overview_honor_names, 193}, 11u, 11u, 7u, 2u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 393, 24, 151, 22},
    {"empty", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 1u, {overview_honor_names, 33}, 7u, 7u, 35u, 1u, {overview_honor_names, 65}, 6u, 6u, 739u, 1u, {overview_honor_names, 97}, 9u, 9u, 74u, 2u, {overview_honor_names, 129}, 5u, 5u, 5u, 2u, {overview_honor_names, 161}, 5u, 5u, 107u, 2u, {overview_honor_names, 193}, 11u, 11u, 7u, 0u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 417, 4, 173, 12},
    {"a space first", 0u, {overview_honor_bag_bytes, 0}, 5, {overview_honor_dialog_bytes, 0}, {overview_honor_needed_bytes, 0}, {overview_honor_needed_bytes, 0}, {-1, 939534848}, {overview_honor_page_bytes, 0}, {{overview_honor_territories, 0}, {overview_honor_territories, 576}, {overview_honor_territories, 1152}, {overview_honor_territories, 1728}, {overview_honor_territories, 2304}, {overview_honor_territories, 2880}, {overview_honor_territories, 3456}}, {overview_honor_names, 1}, 5u, 5u, 1u, 1u, {overview_honor_names, 33}, 7u, 7u, 35u, 1u, {overview_honor_names, 65}, 6u, 6u, 739u, 2u, {overview_honor_names, 97}, 9u, 9u, 74u, 2u, {overview_honor_names, 129}, 5u, 5u, 5u, 2u, {overview_honor_names, 161}, 5u, 5u, 107u, 2u, {overview_honor_names, 193}, 11u, 11u, 7u, 2u, {overview_honor_console_bytes, 0}, {overview_honor_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 421, 104, 185, 22},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OverviewHonorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OverviewHonorChange overview_honor_changes[] = {
    {overview_honor_heap_bytes, 1, 0x30},
    {overview_honor_heap_bytes, 129, 0x30},
    {overview_honor_heap_bytes, 1, 0x31},
    {overview_honor_heap_bytes, 2, 0x34},
    {overview_honor_heap_bytes, 129, 0x31},
    {overview_honor_heap_bytes, 130, 0x34},
    {overview_honor_heap_bytes, 257, 0x45},
    {overview_honor_heap_bytes, 258, 0x73},
    {overview_honor_heap_bytes, 259, 0x74},
    {overview_honor_heap_bytes, 260, 0x6f},
    {overview_honor_heap_bytes, 261, 0x72},
    {overview_honor_heap_bytes, 262, 0x69},
    {overview_honor_heap_bytes, 263, 0x6c},
    {overview_honor_heap_bytes, 385, 0x45},
    {overview_honor_heap_bytes, 386, 0x73},
    {overview_honor_heap_bytes, 387, 0x74},
    {overview_honor_heap_bytes, 388, 0x6f},
    {overview_honor_heap_bytes, 389, 0x72},
    {overview_honor_heap_bytes, 390, 0x69},
    {overview_honor_heap_bytes, 391, 0x6c},
    {overview_honor_heap_bytes, 1, 0x31},
    {overview_honor_heap_bytes, 2, 0x34},
    {overview_honor_heap_bytes, 129, 0x31},
    {overview_honor_heap_bytes, 130, 0x34},
    {overview_honor_heap_bytes, 257, 0x45},
    {overview_honor_heap_bytes, 258, 0x73},
    {overview_honor_heap_bytes, 259, 0x74},
    {overview_honor_heap_bytes, 260, 0x6f},
    {overview_honor_heap_bytes, 261, 0x72},
    {overview_honor_heap_bytes, 262, 0x69},
    {overview_honor_heap_bytes, 263, 0x6c},
    {overview_honor_heap_bytes, 264, 0x2c},
    {overview_honor_heap_bytes, 265, 0x20},
    {overview_honor_heap_bytes, 266, 0x4b},
    {overview_honor_heap_bytes, 267, 0x61},
    {overview_honor_heap_bytes, 268, 0x6e},
    {overview_honor_heap_bytes, 269, 0x64},
    {overview_honor_heap_bytes, 270, 0x72},
    {overview_honor_heap_bytes, 271, 0x61},
    {overview_honor_heap_bytes, 272, 0x2c},
    {overview_honor_heap_bytes, 273, 0x20},
    {overview_honor_heap_bytes, 274, 0x4c},
    {overview_honor_heap_bytes, 275, 0x69},
    {overview_honor_heap_bytes, 276, 0x68},
    {overview_honor_heap_bytes, 277, 0x72},
    {overview_honor_heap_bytes, 278, 0x20},
    {overview_honor_heap_bytes, 279, 0x47},
    {overview_honor_heap_bytes, 280, 0x61},
    {overview_honor_heap_bytes, 281, 0x74},
    {overview_honor_heap_bytes, 282, 0x65},
    {overview_honor_heap_bytes, 385, 0x4b},
    {overview_honor_heap_bytes, 386, 0x61},
    {overview_honor_heap_bytes, 387, 0x6e},
    {overview_honor_heap_bytes, 388, 0x64},
    {overview_honor_heap_bytes, 389, 0x72},
    {overview_honor_heap_bytes, 390, 0x61},
    {overview_honor_heap_bytes, 391, 0x2c},
    {overview_honor_heap_bytes, 392, 0x20},
    {overview_honor_heap_bytes, 393, 0x4c},
    {overview_honor_heap_bytes, 394, 0x69},
    {overview_honor_heap_bytes, 395, 0x68},
    {overview_honor_heap_bytes, 396, 0x72},
    {overview_honor_heap_bytes, 397, 0x20},
    {overview_honor_heap_bytes, 398, 0x47},
    {overview_honor_heap_bytes, 399, 0x61},
    {overview_honor_heap_bytes, 400, 0x74},
    {overview_honor_heap_bytes, 401, 0x65},
    {overview_honor_heap_bytes, 513, 0x45},
    {overview_honor_heap_bytes, 514, 0x73},
    {overview_honor_heap_bytes, 515, 0x74},
    {overview_honor_heap_bytes, 516, 0x6f},
    {overview_honor_heap_bytes, 517, 0x72},
    {overview_honor_heap_bytes, 518, 0x69},
    {overview_honor_heap_bytes, 519, 0x6c},
    {overview_honor_heap_bytes, 520, 0x2c},
    {overview_honor_heap_bytes, 521, 0x20},
    {overview_honor_heap_bytes, 522, 0x4b},
    {overview_honor_heap_bytes, 523, 0x61},
    {overview_honor_heap_bytes, 524, 0x6e},
    {overview_honor_heap_bytes, 525, 0x64},
    {overview_honor_heap_bytes, 526, 0x72},
    {overview_honor_heap_bytes, 527, 0x61},
    {overview_honor_heap_bytes, 528, 0x2c},
    {overview_honor_heap_bytes, 529, 0x20},
    {overview_honor_heap_bytes, 530, 0x4c},
    {overview_honor_heap_bytes, 531, 0x69},
    {overview_honor_heap_bytes, 532, 0x68},
    {overview_honor_heap_bytes, 533, 0x72},
    {overview_honor_heap_bytes, 534, 0x20},
    {overview_honor_heap_bytes, 535, 0x47},
    {overview_honor_heap_bytes, 536, 0x61},
    {overview_honor_heap_bytes, 537, 0x74},
    {overview_honor_heap_bytes, 538, 0x65},
    {overview_honor_heap_bytes, 641, 0x4b},
    {overview_honor_heap_bytes, 642, 0x61},
    {overview_honor_heap_bytes, 643, 0x6e},
    {overview_honor_heap_bytes, 644, 0x64},
    {overview_honor_heap_bytes, 645, 0x72},
    {overview_honor_heap_bytes, 646, 0x61},
    {overview_honor_heap_bytes, 647, 0x2c},
    {overview_honor_heap_bytes, 648, 0x20},
    {overview_honor_heap_bytes, 649, 0x4c},
    {overview_honor_heap_bytes, 650, 0x69},
    {overview_honor_heap_bytes, 651, 0x68},
    {overview_honor_heap_bytes, 652, 0x72},
    {overview_honor_heap_bytes, 653, 0x20},
    {overview_honor_heap_bytes, 654, 0x47},
    {overview_honor_heap_bytes, 655, 0x61},
    {overview_honor_heap_bytes, 656, 0x74},
    {overview_honor_heap_bytes, 657, 0x65},
    {overview_honor_heap_bytes, 1, 0x32},
    {overview_honor_heap_bytes, 2, 0x38},
    {overview_honor_heap_bytes, 129, 0x32},
    {overview_honor_heap_bytes, 130, 0x38},
    {overview_honor_heap_bytes, 257, 0x54},
    {overview_honor_heap_bytes, 258, 0x61},
    {overview_honor_heap_bytes, 259, 0x72},
    {overview_honor_heap_bytes, 260, 0x6f},
    {overview_honor_heap_bytes, 261, 0x73},
    {overview_honor_heap_bytes, 262, 0x20},
    {overview_honor_heap_bytes, 263, 0x52},
    {overview_honor_heap_bytes, 264, 0x65},
    {overview_honor_heap_bytes, 265, 0x61},
    {overview_honor_heap_bytes, 266, 0x63},
    {overview_honor_heap_bytes, 267, 0x68},
    {overview_honor_heap_bytes, 385, 0x54},
    {overview_honor_heap_bytes, 386, 0x61},
    {overview_honor_heap_bytes, 387, 0x72},
    {overview_honor_heap_bytes, 388, 0x6f},
    {overview_honor_heap_bytes, 389, 0x73},
    {overview_honor_heap_bytes, 390, 0x20},
    {overview_honor_heap_bytes, 391, 0x52},
    {overview_honor_heap_bytes, 392, 0x65},
    {overview_honor_heap_bytes, 393, 0x61},
    {overview_honor_heap_bytes, 394, 0x63},
    {overview_honor_heap_bytes, 395, 0x68},
    {overview_honor_heap_bytes, 396, 0x2c},
    {overview_honor_heap_bytes, 397, 0x20},
    {overview_honor_heap_bytes, 398, 0x53},
    {overview_honor_heap_bytes, 399, 0x75},
    {overview_honor_heap_bytes, 400, 0x74},
    {overview_honor_heap_bytes, 401, 0x65},
    {overview_honor_heap_bytes, 402, 0x6b},
    {overview_honor_heap_bytes, 403, 0x2c},
    {overview_honor_heap_bytes, 404, 0x20},
    {overview_honor_heap_bytes, 405, 0x41},
    {overview_honor_heap_bytes, 406, 0x6c},
    {overview_honor_heap_bytes, 407, 0x74},
    {overview_honor_heap_bytes, 408, 0x75},
    {overview_honor_heap_bytes, 409, 0x73},
    {overview_honor_heap_bytes, 513, 0x54},
    {overview_honor_heap_bytes, 514, 0x61},
    {overview_honor_heap_bytes, 515, 0x72},
    {overview_honor_heap_bytes, 516, 0x6f},
    {overview_honor_heap_bytes, 517, 0x73},
    {overview_honor_heap_bytes, 518, 0x20},
    {overview_honor_heap_bytes, 519, 0x52},
    {overview_honor_heap_bytes, 520, 0x65},
    {overview_honor_heap_bytes, 521, 0x61},
    {overview_honor_heap_bytes, 522, 0x63},
    {overview_honor_heap_bytes, 523, 0x68},
    {overview_honor_heap_bytes, 524, 0x2c},
    {overview_honor_heap_bytes, 525, 0x20},
    {overview_honor_heap_bytes, 526, 0x53},
    {overview_honor_heap_bytes, 527, 0x75},
    {overview_honor_heap_bytes, 528, 0x74},
    {overview_honor_heap_bytes, 529, 0x65},
    {overview_honor_heap_bytes, 530, 0x6b},
    {overview_honor_heap_bytes, 531, 0x2c},
    {overview_honor_heap_bytes, 532, 0x20},
    {overview_honor_heap_bytes, 533, 0x41},
    {overview_honor_heap_bytes, 534, 0x6c},
    {overview_honor_heap_bytes, 535, 0x74},
    {overview_honor_heap_bytes, 536, 0x75},
    {overview_honor_heap_bytes, 537, 0x73},
    {overview_honor_heap_bytes, 641, 0x54},
    {overview_honor_heap_bytes, 642, 0x61},
    {overview_honor_heap_bytes, 643, 0x72},
    {overview_honor_heap_bytes, 644, 0x6f},
    {overview_honor_heap_bytes, 645, 0x73},
    {overview_honor_heap_bytes, 646, 0x20},
    {overview_honor_heap_bytes, 647, 0x52},
    {overview_honor_heap_bytes, 648, 0x65},
    {overview_honor_heap_bytes, 649, 0x61},
    {overview_honor_heap_bytes, 650, 0x63},
    {overview_honor_heap_bytes, 651, 0x68},
    {overview_honor_heap_bytes, 1, 0x31},
    {overview_honor_heap_bytes, 2, 0x34},
    {overview_honor_heap_bytes, 129, 0x31},
    {overview_honor_heap_bytes, 130, 0x34},
    {overview_honor_heap_bytes, 257, 0x45},
    {overview_honor_heap_bytes, 258, 0x73},
    {overview_honor_heap_bytes, 259, 0x74},
    {overview_honor_heap_bytes, 260, 0x6f},
    {overview_honor_heap_bytes, 261, 0x72},
    {overview_honor_heap_bytes, 262, 0x69},
    {overview_honor_heap_bytes, 263, 0x6c},
    {overview_honor_heap_bytes, 385, 0x45},
    {overview_honor_heap_bytes, 386, 0x73},
    {overview_honor_heap_bytes, 387, 0x74},
    {overview_honor_heap_bytes, 388, 0x6f},
    {overview_honor_heap_bytes, 389, 0x72},
    {overview_honor_heap_bytes, 390, 0x69},
    {overview_honor_heap_bytes, 391, 0x6c},
    {overview_honor_heap_bytes, 392, 0x2c},
    {overview_honor_heap_bytes, 393, 0x20},
    {overview_honor_heap_bytes, 394, 0x53},
    {overview_honor_heap_bytes, 395, 0x75},
    {overview_honor_heap_bytes, 396, 0x74},
    {overview_honor_heap_bytes, 397, 0x65},
    {overview_honor_heap_bytes, 398, 0x6b},
    {overview_honor_heap_bytes, 513, 0x45},
    {overview_honor_heap_bytes, 514, 0x73},
    {overview_honor_heap_bytes, 515, 0x74},
    {overview_honor_heap_bytes, 516, 0x6f},
    {overview_honor_heap_bytes, 517, 0x72},
    {overview_honor_heap_bytes, 518, 0x69},
    {overview_honor_heap_bytes, 519, 0x6c},
    {overview_honor_heap_bytes, 520, 0x2c},
    {overview_honor_heap_bytes, 521, 0x20},
    {overview_honor_heap_bytes, 522, 0x53},
    {overview_honor_heap_bytes, 523, 0x75},
    {overview_honor_heap_bytes, 524, 0x74},
    {overview_honor_heap_bytes, 525, 0x65},
    {overview_honor_heap_bytes, 526, 0x6b},
    {overview_honor_heap_bytes, 641, 0x45},
    {overview_honor_heap_bytes, 642, 0x73},
    {overview_honor_heap_bytes, 643, 0x74},
    {overview_honor_heap_bytes, 644, 0x6f},
    {overview_honor_heap_bytes, 645, 0x72},
    {overview_honor_heap_bytes, 646, 0x69},
    {overview_honor_heap_bytes, 647, 0x6c},
    {overview_honor_heap_bytes, 1, 0x31},
    {overview_honor_heap_bytes, 2, 0x34},
    {overview_honor_heap_bytes, 129, 0x30},
    {overview_honor_heap_bytes, 257, 0x56},
    {overview_honor_heap_bytes, 258, 0x65},
    {overview_honor_heap_bytes, 259, 0x6c},
    {overview_honor_heap_bytes, 260, 0x64},
    {overview_honor_heap_bytes, 261, 0x74},
    {overview_honor_heap_bytes, 262, 0x2c},
    {overview_honor_heap_bytes, 263, 0x20},
    {overview_honor_heap_bytes, 264, 0x56},
    {overview_honor_heap_bytes, 265, 0x65},
    {overview_honor_heap_bytes, 266, 0x6c},
    {overview_honor_heap_bytes, 267, 0x64},
    {overview_honor_heap_bytes, 268, 0x74},
    {overview_honor_heap_bytes, 385, 0x56},
    {overview_honor_heap_bytes, 386, 0x65},
    {overview_honor_heap_bytes, 387, 0x6c},
    {overview_honor_heap_bytes, 388, 0x64},
    {overview_honor_heap_bytes, 389, 0x74},
    {overview_honor_heap_bytes, 390, 0x2c},
    {overview_honor_heap_bytes, 391, 0x20},
    {overview_honor_heap_bytes, 392, 0x56},
    {overview_honor_heap_bytes, 393, 0x65},
    {overview_honor_heap_bytes, 394, 0x6c},
    {overview_honor_heap_bytes, 395, 0x64},
    {overview_honor_heap_bytes, 396, 0x74},
    {overview_honor_heap_bytes, 1, 0x31},
    {overview_honor_heap_bytes, 2, 0x30},
    {overview_honor_heap_bytes, 3, 0x30},
    {overview_honor_heap_bytes, 129, 0x30},
    {overview_honor_heap_bytes, 257, 0x4b},
    {overview_honor_heap_bytes, 258, 0x61},
    {overview_honor_heap_bytes, 259, 0x6e},
    {overview_honor_heap_bytes, 260, 0x64},
    {overview_honor_heap_bytes, 261, 0x72},
    {overview_honor_heap_bytes, 262, 0x61},
    {overview_honor_heap_bytes, 263, 0x2c},
    {overview_honor_heap_bytes, 264, 0x20},
    {overview_honor_heap_bytes, 265, 0x4c},
    {overview_honor_heap_bytes, 266, 0x69},
    {overview_honor_heap_bytes, 267, 0x68},
    {overview_honor_heap_bytes, 268, 0x72},
    {overview_honor_heap_bytes, 269, 0x20},
    {overview_honor_heap_bytes, 270, 0x47},
    {overview_honor_heap_bytes, 271, 0x61},
    {overview_honor_heap_bytes, 272, 0x74},
    {overview_honor_heap_bytes, 273, 0x65},
    {overview_honor_heap_bytes, 385, 0x4b},
    {overview_honor_heap_bytes, 386, 0x61},
    {overview_honor_heap_bytes, 387, 0x6e},
    {overview_honor_heap_bytes, 388, 0x64},
    {overview_honor_heap_bytes, 389, 0x72},
    {overview_honor_heap_bytes, 390, 0x61},
    {overview_honor_heap_bytes, 391, 0x2c},
    {overview_honor_heap_bytes, 392, 0x20},
    {overview_honor_heap_bytes, 393, 0x4c},
    {overview_honor_heap_bytes, 394, 0x69},
    {overview_honor_heap_bytes, 395, 0x68},
    {overview_honor_heap_bytes, 396, 0x72},
    {overview_honor_heap_bytes, 397, 0x20},
    {overview_honor_heap_bytes, 398, 0x47},
    {overview_honor_heap_bytes, 399, 0x61},
    {overview_honor_heap_bytes, 400, 0x74},
    {overview_honor_heap_bytes, 401, 0x65},
    {overview_honor_heap_bytes, 1, 0x30},
    {overview_honor_heap_bytes, 129, 0x31},
    {overview_honor_heap_bytes, 130, 0x30},
    {overview_honor_heap_bytes, 131, 0x30},
    {overview_honor_heap_bytes, 257, 0x41},
    {overview_honor_heap_bytes, 258, 0x6c},
    {overview_honor_heap_bytes, 259, 0x74},
    {overview_honor_heap_bytes, 260, 0x75},
    {overview_honor_heap_bytes, 261, 0x73},
    {overview_honor_heap_bytes, 262, 0x2c},
    {overview_honor_heap_bytes, 263, 0x20},
    {overview_honor_heap_bytes, 264, 0x45},
    {overview_honor_heap_bytes, 265, 0x73},
    {overview_honor_heap_bytes, 266, 0x74},
    {overview_honor_heap_bytes, 267, 0x6f},
    {overview_honor_heap_bytes, 268, 0x72},
    {overview_honor_heap_bytes, 269, 0x69},
    {overview_honor_heap_bytes, 270, 0x6c},
    {overview_honor_heap_bytes, 271, 0x2c},
    {overview_honor_heap_bytes, 272, 0x20},
    {overview_honor_heap_bytes, 273, 0x45},
    {overview_honor_heap_bytes, 274, 0x73},
    {overview_honor_heap_bytes, 275, 0x74},
    {overview_honor_heap_bytes, 276, 0x6f},
    {overview_honor_heap_bytes, 277, 0x72},
    {overview_honor_heap_bytes, 278, 0x69},
    {overview_honor_heap_bytes, 279, 0x6c},
    {overview_honor_heap_bytes, 385, 0x41},
    {overview_honor_heap_bytes, 386, 0x6c},
    {overview_honor_heap_bytes, 387, 0x74},
    {overview_honor_heap_bytes, 388, 0x75},
    {overview_honor_heap_bytes, 389, 0x73},
    {overview_honor_heap_bytes, 390, 0x2c},
    {overview_honor_heap_bytes, 391, 0x20},
    {overview_honor_heap_bytes, 392, 0x45},
    {overview_honor_heap_bytes, 393, 0x73},
    {overview_honor_heap_bytes, 394, 0x74},
    {overview_honor_heap_bytes, 395, 0x6f},
    {overview_honor_heap_bytes, 396, 0x72},
    {overview_honor_heap_bytes, 397, 0x69},
    {overview_honor_heap_bytes, 398, 0x6c},
    {overview_honor_heap_bytes, 399, 0x2c},
    {overview_honor_heap_bytes, 400, 0x20},
    {overview_honor_heap_bytes, 401, 0x45},
    {overview_honor_heap_bytes, 402, 0x73},
    {overview_honor_heap_bytes, 403, 0x74},
    {overview_honor_heap_bytes, 404, 0x6f},
    {overview_honor_heap_bytes, 405, 0x72},
    {overview_honor_heap_bytes, 406, 0x69},
    {overview_honor_heap_bytes, 407, 0x6c},
    {overview_honor_heap_bytes, 513, 0x41},
    {overview_honor_heap_bytes, 514, 0x6c},
    {overview_honor_heap_bytes, 515, 0x74},
    {overview_honor_heap_bytes, 516, 0x75},
    {overview_honor_heap_bytes, 517, 0x73},
    {overview_honor_heap_bytes, 518, 0x2c},
    {overview_honor_heap_bytes, 519, 0x20},
    {overview_honor_heap_bytes, 520, 0x45},
    {overview_honor_heap_bytes, 521, 0x73},
    {overview_honor_heap_bytes, 522, 0x74},
    {overview_honor_heap_bytes, 523, 0x6f},
    {overview_honor_heap_bytes, 524, 0x72},
    {overview_honor_heap_bytes, 525, 0x69},
    {overview_honor_heap_bytes, 526, 0x6c},
    {overview_honor_heap_bytes, 527, 0x2c},
    {overview_honor_heap_bytes, 528, 0x20},
    {overview_honor_heap_bytes, 529, 0x45},
    {overview_honor_heap_bytes, 530, 0x73},
    {overview_honor_heap_bytes, 531, 0x74},
    {overview_honor_heap_bytes, 532, 0x6f},
    {overview_honor_heap_bytes, 533, 0x72},
    {overview_honor_heap_bytes, 534, 0x69},
    {overview_honor_heap_bytes, 535, 0x6c},
    {overview_honor_heap_bytes, 641, 0x41},
    {overview_honor_heap_bytes, 642, 0x6c},
    {overview_honor_heap_bytes, 643, 0x74},
    {overview_honor_heap_bytes, 644, 0x75},
    {overview_honor_heap_bytes, 645, 0x73},
    {overview_honor_heap_bytes, 646, 0x2c},
    {overview_honor_heap_bytes, 647, 0x20},
    {overview_honor_heap_bytes, 648, 0x45},
    {overview_honor_heap_bytes, 649, 0x73},
    {overview_honor_heap_bytes, 650, 0x74},
    {overview_honor_heap_bytes, 651, 0x6f},
    {overview_honor_heap_bytes, 652, 0x72},
    {overview_honor_heap_bytes, 653, 0x69},
    {overview_honor_heap_bytes, 654, 0x6c},
    {overview_honor_heap_bytes, 655, 0x2c},
    {overview_honor_heap_bytes, 656, 0x20},
    {overview_honor_heap_bytes, 657, 0x45},
    {overview_honor_heap_bytes, 658, 0x73},
    {overview_honor_heap_bytes, 659, 0x74},
    {overview_honor_heap_bytes, 660, 0x6f},
    {overview_honor_heap_bytes, 661, 0x72},
    {overview_honor_heap_bytes, 662, 0x69},
    {overview_honor_heap_bytes, 663, 0x6c},
    {overview_honor_heap_bytes, 1, 0x34},
    {overview_honor_heap_bytes, 2, 0x32},
    {overview_honor_heap_bytes, 129, 0x35},
    {overview_honor_heap_bytes, 130, 0x37},
    {overview_honor_heap_bytes, 257, 0x41},
    {overview_honor_heap_bytes, 258, 0x6c},
    {overview_honor_heap_bytes, 259, 0x74},
    {overview_honor_heap_bytes, 260, 0x75},
    {overview_honor_heap_bytes, 261, 0x73},
    {overview_honor_heap_bytes, 385, 0x41},
    {overview_honor_heap_bytes, 386, 0x6c},
    {overview_honor_heap_bytes, 387, 0x74},
    {overview_honor_heap_bytes, 388, 0x75},
    {overview_honor_heap_bytes, 389, 0x73},
    {overview_honor_heap_bytes, 513, 0x41},
    {overview_honor_heap_bytes, 514, 0x6c},
    {overview_honor_heap_bytes, 515, 0x74},
    {overview_honor_heap_bytes, 516, 0x75},
    {overview_honor_heap_bytes, 517, 0x73},
    {overview_honor_heap_bytes, 641, 0x41},
    {overview_honor_heap_bytes, 642, 0x6c},
    {overview_honor_heap_bytes, 643, 0x74},
    {overview_honor_heap_bytes, 644, 0x75},
    {overview_honor_heap_bytes, 645, 0x73},
    {overview_honor_heap_bytes, 1, 0x34},
    {overview_honor_heap_bytes, 2, 0x32},
    {overview_honor_heap_bytes, 129, 0x34},
    {overview_honor_heap_bytes, 130, 0x32},
    {overview_honor_heap_bytes, 1, 0x32},
    {overview_honor_heap_bytes, 2, 0x38},
    {overview_honor_heap_bytes, 129, 0x37},
    {overview_honor_heap_bytes, 130, 0x31},
    {overview_honor_heap_bytes, 257, 0x53},
    {overview_honor_heap_bytes, 258, 0x75},
    {overview_honor_heap_bytes, 259, 0x74},
    {overview_honor_heap_bytes, 260, 0x65},
    {overview_honor_heap_bytes, 261, 0x6b},
    {overview_honor_heap_bytes, 262, 0x2c},
    {overview_honor_heap_bytes, 263, 0x20},
    {overview_honor_heap_bytes, 264, 0x53},
    {overview_honor_heap_bytes, 265, 0x75},
    {overview_honor_heap_bytes, 266, 0x74},
    {overview_honor_heap_bytes, 267, 0x65},
    {overview_honor_heap_bytes, 268, 0x6b},
    {overview_honor_heap_bytes, 269, 0x2c},
    {overview_honor_heap_bytes, 270, 0x20},
    {overview_honor_heap_bytes, 271, 0x54},
    {overview_honor_heap_bytes, 272, 0x61},
    {overview_honor_heap_bytes, 273, 0x72},
    {overview_honor_heap_bytes, 274, 0x6f},
    {overview_honor_heap_bytes, 275, 0x73},
    {overview_honor_heap_bytes, 276, 0x20},
    {overview_honor_heap_bytes, 277, 0x52},
    {overview_honor_heap_bytes, 278, 0x65},
    {overview_honor_heap_bytes, 279, 0x61},
    {overview_honor_heap_bytes, 280, 0x63},
    {overview_honor_heap_bytes, 281, 0x68},
    {overview_honor_heap_bytes, 385, 0x53},
    {overview_honor_heap_bytes, 386, 0x75},
    {overview_honor_heap_bytes, 387, 0x74},
    {overview_honor_heap_bytes, 388, 0x65},
    {overview_honor_heap_bytes, 389, 0x6b},
    {overview_honor_heap_bytes, 390, 0x2c},
    {overview_honor_heap_bytes, 391, 0x20},
    {overview_honor_heap_bytes, 392, 0x53},
    {overview_honor_heap_bytes, 393, 0x75},
    {overview_honor_heap_bytes, 394, 0x74},
    {overview_honor_heap_bytes, 395, 0x65},
    {overview_honor_heap_bytes, 396, 0x6b},
    {overview_honor_heap_bytes, 397, 0x2c},
    {overview_honor_heap_bytes, 398, 0x20},
    {overview_honor_heap_bytes, 399, 0x54},
    {overview_honor_heap_bytes, 400, 0x61},
    {overview_honor_heap_bytes, 401, 0x72},
    {overview_honor_heap_bytes, 402, 0x6f},
    {overview_honor_heap_bytes, 403, 0x73},
    {overview_honor_heap_bytes, 404, 0x20},
    {overview_honor_heap_bytes, 405, 0x52},
    {overview_honor_heap_bytes, 406, 0x65},
    {overview_honor_heap_bytes, 407, 0x61},
    {overview_honor_heap_bytes, 408, 0x63},
    {overview_honor_heap_bytes, 409, 0x68},
    {overview_honor_heap_bytes, 513, 0x53},
    {overview_honor_heap_bytes, 514, 0x75},
    {overview_honor_heap_bytes, 515, 0x74},
    {overview_honor_heap_bytes, 516, 0x65},
    {overview_honor_heap_bytes, 517, 0x6b},
    {overview_honor_heap_bytes, 518, 0x2c},
    {overview_honor_heap_bytes, 519, 0x20},
    {overview_honor_heap_bytes, 520, 0x53},
    {overview_honor_heap_bytes, 521, 0x75},
    {overview_honor_heap_bytes, 522, 0x74},
    {overview_honor_heap_bytes, 523, 0x65},
    {overview_honor_heap_bytes, 524, 0x6b},
    {overview_honor_heap_bytes, 525, 0x2c},
    {overview_honor_heap_bytes, 526, 0x20},
    {overview_honor_heap_bytes, 527, 0x54},
    {overview_honor_heap_bytes, 528, 0x61},
    {overview_honor_heap_bytes, 529, 0x72},
    {overview_honor_heap_bytes, 530, 0x6f},
    {overview_honor_heap_bytes, 531, 0x73},
    {overview_honor_heap_bytes, 532, 0x20},
    {overview_honor_heap_bytes, 533, 0x52},
    {overview_honor_heap_bytes, 534, 0x65},
    {overview_honor_heap_bytes, 535, 0x61},
    {overview_honor_heap_bytes, 536, 0x63},
    {overview_honor_heap_bytes, 537, 0x68},
    {overview_honor_heap_bytes, 641, 0x53},
    {overview_honor_heap_bytes, 642, 0x75},
    {overview_honor_heap_bytes, 643, 0x74},
    {overview_honor_heap_bytes, 644, 0x65},
    {overview_honor_heap_bytes, 645, 0x6b},
    {overview_honor_heap_bytes, 646, 0x2c},
    {overview_honor_heap_bytes, 647, 0x20},
    {overview_honor_heap_bytes, 648, 0x53},
    {overview_honor_heap_bytes, 649, 0x75},
    {overview_honor_heap_bytes, 650, 0x74},
    {overview_honor_heap_bytes, 651, 0x65},
    {overview_honor_heap_bytes, 652, 0x6b},
    {overview_honor_heap_bytes, 653, 0x2c},
    {overview_honor_heap_bytes, 654, 0x20},
    {overview_honor_heap_bytes, 655, 0x54},
    {overview_honor_heap_bytes, 656, 0x61},
    {overview_honor_heap_bytes, 657, 0x72},
    {overview_honor_heap_bytes, 658, 0x6f},
    {overview_honor_heap_bytes, 659, 0x73},
    {overview_honor_heap_bytes, 660, 0x20},
    {overview_honor_heap_bytes, 661, 0x52},
    {overview_honor_heap_bytes, 662, 0x65},
    {overview_honor_heap_bytes, 663, 0x61},
    {overview_honor_heap_bytes, 664, 0x63},
    {overview_honor_heap_bytes, 665, 0x68},
};
enum OverviewHonorCalled : uint8_t { overview_honor_calls_read_number, overview_honor_calls_read_text, overview_honor_calls_set_field, overview_honor_calls_first_field, overview_honor_calls_next_field, overview_honor_calls_field_type, overview_honor_calls_field_key, overview_honor_calls_field_int, overview_honor_calls_field_uint, overview_honor_calls_field_text, overview_honor_calls_lay_out, overview_honor_calls_free_memory, overview_honor_calls_new_memory };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OverviewHonorCall {
    OverviewHonorCalled called{};
    uint8_t argument_count{};
    OverviewHonorRef arguments[3]{};
    OverviewHonorRef result{};
};
inline constexpr OverviewHonorCall overview_honor_calls[] = {
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 256}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 384}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 384}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 256}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 256}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 384}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 512}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 512}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 640}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 640}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 384}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 256}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 256}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 384}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 512}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 512}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 640}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 640}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 256}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 384}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 256}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 384}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 512}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 512}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 640}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 640}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 256}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 384}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 256}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 384}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 384}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 256}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 256}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 384}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 384}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 256}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 256}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 384}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 512}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 512}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 640}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 640}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 256}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 384}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 256}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 384}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 512}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 512}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 640}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 640}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 256}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 384}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 0}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 128}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 128}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 256}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 384}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 512}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 512}}, {-1, 0}},
    {overview_honor_calls_new_memory, 1, {{-1, 33}}, {overview_honor_heap_bytes, 640}},
    {overview_honor_calls_set_field, 3, {{overview_honor_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 640}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 256}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_heap_bytes, 384}}, {-1, 0}},
    {overview_honor_calls_read_text, 3, {{overview_honor_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_honor_calls_first_field, 1, {{overview_honor_bag_bytes, 0}}, {-1, 0}},
    {overview_honor_calls_free_memory, 1, {{overview_honor_sent, 0}}, {-1, 0}},
};
// End of reference cases pvkhqvwhws.

// Reference cases, generated: set qqxhrjnzgg, 11 cases. Do not edit by hand.
enum OverviewTerrorBuffer : int8_t { overview_terror_console_bytes, overview_terror_needed_bytes, overview_terror_dialog_bytes, overview_terror_list_bytes, overview_terror_territories, overview_terror_names, overview_terror_sent, overview_terror_field_name, overview_terror_heap_bytes, overview_terror_page_bytes, overview_terror_bag_bytes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OverviewTerrorRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OverviewTerrorCase {
    const char* name{};
    uint32_t command{};
    OverviewTerrorRef bag{};
    int32_t console_bytes_selected{};
    OverviewTerrorRef console_bytes_dialog{};
    OverviewTerrorRef console_bytes_needed{};
    OverviewTerrorRef console_bytes_needed_end{};
    OverviewTerrorRef console_bytes_needed_room{};
    OverviewTerrorRef dialog_bytes_fields{};
    OverviewTerrorRef list_bytes_refs[7]{};
    OverviewTerrorRef territories_t0_name{};
    uint32_t territories_t0_name_length{};
    uint32_t territories_t0_name_room{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    OverviewTerrorRef territories_t1_name{};
    uint32_t territories_t1_name_length{};
    uint32_t territories_t1_name_room{};
    uint32_t territories_t1_id{};
    uint32_t territories_t1_owner{};
    OverviewTerrorRef territories_t2_name{};
    uint32_t territories_t2_name_length{};
    uint32_t territories_t2_name_room{};
    uint32_t territories_t2_id{};
    uint32_t territories_t2_owner{};
    OverviewTerrorRef territories_t3_name{};
    uint32_t territories_t3_name_length{};
    uint32_t territories_t3_name_room{};
    uint32_t territories_t3_id{};
    uint32_t territories_t3_owner{};
    OverviewTerrorRef territories_t4_name{};
    uint32_t territories_t4_name_length{};
    uint32_t territories_t4_name_room{};
    uint32_t territories_t4_id{};
    uint32_t territories_t4_owner{};
    OverviewTerrorRef territories_t5_name{};
    uint32_t territories_t5_name_length{};
    uint32_t territories_t5_name_room{};
    uint32_t territories_t5_id{};
    uint32_t territories_t5_owner{};
    OverviewTerrorRef territories_t6_name{};
    uint32_t territories_t6_name_length{};
    uint32_t territories_t6_name_room{};
    uint32_t territories_t6_id{};
    uint32_t territories_t6_owner{};
    OverviewTerrorRef console{};
    OverviewTerrorRef list_first{};
    OverviewTerrorRef list_end{};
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
inline constexpr OverviewTerrorCase overview_terror_cases[] = {
    {"no list", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 0u, {overview_terror_names, 33}, 7u, 7u, 35u, 0u, {overview_terror_names, 65}, 6u, 6u, 739u, 0u, {overview_terror_names, 97}, 9u, 9u, 74u, 0u, {overview_terror_names, 129}, 5u, 5u, 5u, 0u, {overview_terror_names, 161}, 5u, 5u, 107u, 0u, {overview_terror_names, 193}, 11u, 11u, 7u, 0u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 0, 2, 0, 12},
    {"one the side holds", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 0u, {overview_terror_names, 33}, 7u, 7u, 35u, 1u, {overview_terror_names, 65}, 6u, 6u, 739u, 2u, {overview_terror_names, 97}, 9u, 9u, 74u, 0u, {overview_terror_names, 129}, 5u, 5u, 5u, 0u, {overview_terror_names, 161}, 5u, 5u, 107u, 0u, {overview_terror_names, 193}, 11u, 11u, 7u, 0u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 2, 32, 12, 22},
    {"two of three", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 0u, {overview_terror_names, 33}, 7u, 7u, 35u, 1u, {overview_terror_names, 65}, 6u, 6u, 739u, 2u, {overview_terror_names, 97}, 9u, 9u, 74u, 0u, {overview_terror_names, 129}, 5u, 5u, 5u, 0u, {overview_terror_names, 161}, 5u, 5u, 107u, 0u, {overview_terror_names, 193}, 11u, 11u, 7u, 0u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 34, 92, 34, 22},
    {"in the order sent", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 1u, {overview_terror_names, 33}, 7u, 7u, 35u, 0u, {overview_terror_names, 65}, 6u, 6u, 739u, 2u, {overview_terror_names, 97}, 9u, 9u, 74u, 0u, {overview_terror_names, 129}, 5u, 5u, 5u, 1u, {overview_terror_names, 161}, 5u, 5u, 107u, 0u, {overview_terror_names, 193}, 11u, 11u, 7u, 2u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 126, 78, 56, 22},
    {"one the map does not hold", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 0u, {overview_terror_names, 33}, 7u, 7u, 35u, 2u, {overview_terror_names, 65}, 6u, 6u, 739u, 0u, {overview_terror_names, 97}, 9u, 9u, 74u, 0u, {overview_terror_names, 129}, 5u, 5u, 5u, 1u, {overview_terror_names, 161}, 5u, 5u, 107u, 0u, {overview_terror_names, 193}, 11u, 11u, 7u, 0u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 204, 42, 78, 22},
    {"one twice", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 0u, {overview_terror_names, 33}, 7u, 7u, 35u, 0u, {overview_terror_names, 65}, 6u, 6u, 739u, 0u, {overview_terror_names, 97}, 9u, 9u, 74u, 0u, {overview_terror_names, 129}, 5u, 5u, 5u, 0u, {overview_terror_names, 161}, 5u, 5u, 107u, 1u, {overview_terror_names, 193}, 11u, 11u, 7u, 0u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 246, 51, 100, 22},
    {"large letters", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 1u, {overview_terror_names, 33}, 7u, 7u, 35u, 1u, {overview_terror_names, 65}, 6u, 6u, 739u, 1u, {overview_terror_names, 97}, 9u, 9u, 74u, 1u, {overview_terror_names, 129}, 5u, 5u, 5u, 1u, {overview_terror_names, 161}, 5u, 5u, 107u, 1u, {overview_terror_names, 193}, 11u, 11u, 7u, 1u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 297, 72, 122, 22},
    {"two spaces", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 2u, {overview_terror_names, 33}, 7u, 7u, 35u, 2u, {overview_terror_names, 65}, 6u, 6u, 739u, 2u, {overview_terror_names, 97}, 9u, 9u, 74u, 2u, {overview_terror_names, 129}, 5u, 5u, 5u, 2u, {overview_terror_names, 161}, 5u, 5u, 107u, 2u, {overview_terror_names, 193}, 11u, 11u, 7u, 2u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 369, 50, 144, 17},
    {"a word", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 2u, {overview_terror_names, 33}, 7u, 7u, 35u, 1u, {overview_terror_names, 65}, 6u, 6u, 739u, 2u, {overview_terror_names, 97}, 9u, 9u, 74u, 1u, {overview_terror_names, 129}, 5u, 5u, 5u, 2u, {overview_terror_names, 161}, 5u, 5u, 107u, 1u, {overview_terror_names, 193}, 11u, 11u, 7u, 2u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 419, 14, 161, 17},
    {"empty", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 1u, {overview_terror_names, 33}, 7u, 7u, 35u, 1u, {overview_terror_names, 65}, 6u, 6u, 739u, 1u, {overview_terror_names, 97}, 9u, 9u, 74u, 2u, {overview_terror_names, 129}, 5u, 5u, 5u, 2u, {overview_terror_names, 161}, 5u, 5u, 107u, 2u, {overview_terror_names, 193}, 11u, 11u, 7u, 0u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 433, 4, 178, 12},
    {"a space first", 0u, {overview_terror_bag_bytes, 0}, 5, {overview_terror_dialog_bytes, 0}, {overview_terror_needed_bytes, 0}, {overview_terror_needed_bytes, 0}, {-1, 939534848}, {overview_terror_page_bytes, 0}, {{overview_terror_territories, 0}, {overview_terror_territories, 576}, {overview_terror_territories, 1152}, {overview_terror_territories, 1728}, {overview_terror_territories, 2304}, {overview_terror_territories, 2880}, {overview_terror_territories, 3456}}, {overview_terror_names, 1}, 5u, 5u, 1u, 1u, {overview_terror_names, 33}, 7u, 7u, 35u, 1u, {overview_terror_names, 65}, 6u, 6u, 739u, 2u, {overview_terror_names, 97}, 9u, 9u, 74u, 2u, {overview_terror_names, 129}, 5u, 5u, 5u, 2u, {overview_terror_names, 161}, 5u, 5u, 107u, 2u, {overview_terror_names, 193}, 11u, 11u, 7u, 2u, {overview_terror_console_bytes, 0}, {overview_terror_list_bytes, 0}, {-1, 939535644}, 1u, false, 0, 437, 54, 190, 17},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OverviewTerrorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OverviewTerrorChange overview_terror_changes[] = {
    {overview_terror_heap_bytes, 1, 0x30},
    {overview_terror_heap_bytes, 129, 0x30},
    {overview_terror_heap_bytes, 1, 0x31},
    {overview_terror_heap_bytes, 2, 0x34},
    {overview_terror_heap_bytes, 129, 0x31},
    {overview_terror_heap_bytes, 130, 0x34},
    {overview_terror_heap_bytes, 257, 0x45},
    {overview_terror_heap_bytes, 258, 0x73},
    {overview_terror_heap_bytes, 259, 0x74},
    {overview_terror_heap_bytes, 260, 0x6f},
    {overview_terror_heap_bytes, 261, 0x72},
    {overview_terror_heap_bytes, 262, 0x69},
    {overview_terror_heap_bytes, 263, 0x6c},
    {overview_terror_heap_bytes, 385, 0x45},
    {overview_terror_heap_bytes, 386, 0x73},
    {overview_terror_heap_bytes, 387, 0x74},
    {overview_terror_heap_bytes, 388, 0x6f},
    {overview_terror_heap_bytes, 389, 0x72},
    {overview_terror_heap_bytes, 390, 0x69},
    {overview_terror_heap_bytes, 391, 0x6c},
    {overview_terror_heap_bytes, 513, 0x45},
    {overview_terror_heap_bytes, 514, 0x73},
    {overview_terror_heap_bytes, 515, 0x74},
    {overview_terror_heap_bytes, 516, 0x6f},
    {overview_terror_heap_bytes, 517, 0x72},
    {overview_terror_heap_bytes, 518, 0x69},
    {overview_terror_heap_bytes, 519, 0x6c},
    {overview_terror_heap_bytes, 641, 0x45},
    {overview_terror_heap_bytes, 642, 0x73},
    {overview_terror_heap_bytes, 643, 0x74},
    {overview_terror_heap_bytes, 644, 0x6f},
    {overview_terror_heap_bytes, 645, 0x72},
    {overview_terror_heap_bytes, 646, 0x69},
    {overview_terror_heap_bytes, 647, 0x6c},
    {overview_terror_heap_bytes, 1, 0x31},
    {overview_terror_heap_bytes, 2, 0x34},
    {overview_terror_heap_bytes, 129, 0x31},
    {overview_terror_heap_bytes, 130, 0x34},
    {overview_terror_heap_bytes, 257, 0x45},
    {overview_terror_heap_bytes, 258, 0x73},
    {overview_terror_heap_bytes, 259, 0x74},
    {overview_terror_heap_bytes, 260, 0x6f},
    {overview_terror_heap_bytes, 261, 0x72},
    {overview_terror_heap_bytes, 262, 0x69},
    {overview_terror_heap_bytes, 263, 0x6c},
    {overview_terror_heap_bytes, 264, 0x2c},
    {overview_terror_heap_bytes, 265, 0x20},
    {overview_terror_heap_bytes, 266, 0x4c},
    {overview_terror_heap_bytes, 267, 0x69},
    {overview_terror_heap_bytes, 268, 0x68},
    {overview_terror_heap_bytes, 269, 0x72},
    {overview_terror_heap_bytes, 270, 0x20},
    {overview_terror_heap_bytes, 271, 0x47},
    {overview_terror_heap_bytes, 272, 0x61},
    {overview_terror_heap_bytes, 273, 0x74},
    {overview_terror_heap_bytes, 274, 0x65},
    {overview_terror_heap_bytes, 385, 0x45},
    {overview_terror_heap_bytes, 386, 0x73},
    {overview_terror_heap_bytes, 387, 0x74},
    {overview_terror_heap_bytes, 388, 0x6f},
    {overview_terror_heap_bytes, 389, 0x72},
    {overview_terror_heap_bytes, 390, 0x69},
    {overview_terror_heap_bytes, 391, 0x6c},
    {overview_terror_heap_bytes, 392, 0x2c},
    {overview_terror_heap_bytes, 393, 0x20},
    {overview_terror_heap_bytes, 394, 0x4b},
    {overview_terror_heap_bytes, 395, 0x61},
    {overview_terror_heap_bytes, 396, 0x6e},
    {overview_terror_heap_bytes, 397, 0x64},
    {overview_terror_heap_bytes, 398, 0x72},
    {overview_terror_heap_bytes, 399, 0x61},
    {overview_terror_heap_bytes, 400, 0x2c},
    {overview_terror_heap_bytes, 401, 0x20},
    {overview_terror_heap_bytes, 402, 0x4c},
    {overview_terror_heap_bytes, 403, 0x69},
    {overview_terror_heap_bytes, 404, 0x68},
    {overview_terror_heap_bytes, 405, 0x72},
    {overview_terror_heap_bytes, 406, 0x20},
    {overview_terror_heap_bytes, 407, 0x47},
    {overview_terror_heap_bytes, 408, 0x61},
    {overview_terror_heap_bytes, 409, 0x74},
    {overview_terror_heap_bytes, 410, 0x65},
    {overview_terror_heap_bytes, 513, 0x45},
    {overview_terror_heap_bytes, 514, 0x73},
    {overview_terror_heap_bytes, 515, 0x74},
    {overview_terror_heap_bytes, 516, 0x6f},
    {overview_terror_heap_bytes, 517, 0x72},
    {overview_terror_heap_bytes, 518, 0x69},
    {overview_terror_heap_bytes, 519, 0x6c},
    {overview_terror_heap_bytes, 520, 0x2c},
    {overview_terror_heap_bytes, 521, 0x20},
    {overview_terror_heap_bytes, 522, 0x4b},
    {overview_terror_heap_bytes, 523, 0x61},
    {overview_terror_heap_bytes, 524, 0x6e},
    {overview_terror_heap_bytes, 525, 0x64},
    {overview_terror_heap_bytes, 526, 0x72},
    {overview_terror_heap_bytes, 527, 0x61},
    {overview_terror_heap_bytes, 528, 0x2c},
    {overview_terror_heap_bytes, 529, 0x20},
    {overview_terror_heap_bytes, 530, 0x4c},
    {overview_terror_heap_bytes, 531, 0x69},
    {overview_terror_heap_bytes, 532, 0x68},
    {overview_terror_heap_bytes, 533, 0x72},
    {overview_terror_heap_bytes, 534, 0x20},
    {overview_terror_heap_bytes, 535, 0x47},
    {overview_terror_heap_bytes, 536, 0x61},
    {overview_terror_heap_bytes, 537, 0x74},
    {overview_terror_heap_bytes, 538, 0x65},
    {overview_terror_heap_bytes, 641, 0x45},
    {overview_terror_heap_bytes, 642, 0x73},
    {overview_terror_heap_bytes, 643, 0x74},
    {overview_terror_heap_bytes, 644, 0x6f},
    {overview_terror_heap_bytes, 645, 0x72},
    {overview_terror_heap_bytes, 646, 0x69},
    {overview_terror_heap_bytes, 647, 0x6c},
    {overview_terror_heap_bytes, 648, 0x2c},
    {overview_terror_heap_bytes, 649, 0x20},
    {overview_terror_heap_bytes, 650, 0x4c},
    {overview_terror_heap_bytes, 651, 0x69},
    {overview_terror_heap_bytes, 652, 0x68},
    {overview_terror_heap_bytes, 653, 0x72},
    {overview_terror_heap_bytes, 654, 0x20},
    {overview_terror_heap_bytes, 655, 0x47},
    {overview_terror_heap_bytes, 656, 0x61},
    {overview_terror_heap_bytes, 657, 0x74},
    {overview_terror_heap_bytes, 658, 0x65},
    {overview_terror_heap_bytes, 1, 0x32},
    {overview_terror_heap_bytes, 2, 0x38},
    {overview_terror_heap_bytes, 129, 0x32},
    {overview_terror_heap_bytes, 130, 0x38},
    {overview_terror_heap_bytes, 257, 0x54},
    {overview_terror_heap_bytes, 258, 0x61},
    {overview_terror_heap_bytes, 259, 0x72},
    {overview_terror_heap_bytes, 260, 0x6f},
    {overview_terror_heap_bytes, 261, 0x73},
    {overview_terror_heap_bytes, 262, 0x20},
    {overview_terror_heap_bytes, 263, 0x52},
    {overview_terror_heap_bytes, 264, 0x65},
    {overview_terror_heap_bytes, 265, 0x61},
    {overview_terror_heap_bytes, 266, 0x63},
    {overview_terror_heap_bytes, 267, 0x68},
    {overview_terror_heap_bytes, 268, 0x2c},
    {overview_terror_heap_bytes, 269, 0x20},
    {overview_terror_heap_bytes, 270, 0x53},
    {overview_terror_heap_bytes, 271, 0x75},
    {overview_terror_heap_bytes, 272, 0x74},
    {overview_terror_heap_bytes, 273, 0x65},
    {overview_terror_heap_bytes, 274, 0x6b},
    {overview_terror_heap_bytes, 275, 0x2c},
    {overview_terror_heap_bytes, 276, 0x20},
    {overview_terror_heap_bytes, 277, 0x41},
    {overview_terror_heap_bytes, 278, 0x6c},
    {overview_terror_heap_bytes, 279, 0x74},
    {overview_terror_heap_bytes, 280, 0x75},
    {overview_terror_heap_bytes, 281, 0x73},
    {overview_terror_heap_bytes, 385, 0x53},
    {overview_terror_heap_bytes, 386, 0x75},
    {overview_terror_heap_bytes, 387, 0x74},
    {overview_terror_heap_bytes, 388, 0x65},
    {overview_terror_heap_bytes, 389, 0x6b},
    {overview_terror_heap_bytes, 390, 0x2c},
    {overview_terror_heap_bytes, 391, 0x20},
    {overview_terror_heap_bytes, 392, 0x41},
    {overview_terror_heap_bytes, 393, 0x6c},
    {overview_terror_heap_bytes, 394, 0x74},
    {overview_terror_heap_bytes, 395, 0x75},
    {overview_terror_heap_bytes, 396, 0x73},
    {overview_terror_heap_bytes, 513, 0x54},
    {overview_terror_heap_bytes, 514, 0x61},
    {overview_terror_heap_bytes, 515, 0x72},
    {overview_terror_heap_bytes, 516, 0x6f},
    {overview_terror_heap_bytes, 517, 0x73},
    {overview_terror_heap_bytes, 518, 0x20},
    {overview_terror_heap_bytes, 519, 0x52},
    {overview_terror_heap_bytes, 520, 0x65},
    {overview_terror_heap_bytes, 521, 0x61},
    {overview_terror_heap_bytes, 522, 0x63},
    {overview_terror_heap_bytes, 523, 0x68},
    {overview_terror_heap_bytes, 524, 0x2c},
    {overview_terror_heap_bytes, 525, 0x20},
    {overview_terror_heap_bytes, 526, 0x53},
    {overview_terror_heap_bytes, 527, 0x75},
    {overview_terror_heap_bytes, 528, 0x74},
    {overview_terror_heap_bytes, 529, 0x65},
    {overview_terror_heap_bytes, 530, 0x6b},
    {overview_terror_heap_bytes, 531, 0x2c},
    {overview_terror_heap_bytes, 532, 0x20},
    {overview_terror_heap_bytes, 533, 0x41},
    {overview_terror_heap_bytes, 534, 0x6c},
    {overview_terror_heap_bytes, 535, 0x74},
    {overview_terror_heap_bytes, 536, 0x75},
    {overview_terror_heap_bytes, 537, 0x73},
    {overview_terror_heap_bytes, 641, 0x53},
    {overview_terror_heap_bytes, 642, 0x75},
    {overview_terror_heap_bytes, 643, 0x74},
    {overview_terror_heap_bytes, 644, 0x65},
    {overview_terror_heap_bytes, 645, 0x6b},
    {overview_terror_heap_bytes, 646, 0x2c},
    {overview_terror_heap_bytes, 647, 0x20},
    {overview_terror_heap_bytes, 648, 0x41},
    {overview_terror_heap_bytes, 649, 0x6c},
    {overview_terror_heap_bytes, 650, 0x74},
    {overview_terror_heap_bytes, 651, 0x75},
    {overview_terror_heap_bytes, 652, 0x73},
    {overview_terror_heap_bytes, 1, 0x31},
    {overview_terror_heap_bytes, 2, 0x34},
    {overview_terror_heap_bytes, 129, 0x31},
    {overview_terror_heap_bytes, 130, 0x34},
    {overview_terror_heap_bytes, 257, 0x45},
    {overview_terror_heap_bytes, 258, 0x73},
    {overview_terror_heap_bytes, 259, 0x74},
    {overview_terror_heap_bytes, 260, 0x6f},
    {overview_terror_heap_bytes, 261, 0x72},
    {overview_terror_heap_bytes, 262, 0x69},
    {overview_terror_heap_bytes, 263, 0x6c},
    {overview_terror_heap_bytes, 264, 0x2c},
    {overview_terror_heap_bytes, 265, 0x20},
    {overview_terror_heap_bytes, 266, 0x53},
    {overview_terror_heap_bytes, 267, 0x75},
    {overview_terror_heap_bytes, 268, 0x74},
    {overview_terror_heap_bytes, 269, 0x65},
    {overview_terror_heap_bytes, 270, 0x6b},
    {overview_terror_heap_bytes, 385, 0x53},
    {overview_terror_heap_bytes, 386, 0x75},
    {overview_terror_heap_bytes, 387, 0x74},
    {overview_terror_heap_bytes, 388, 0x65},
    {overview_terror_heap_bytes, 389, 0x6b},
    {overview_terror_heap_bytes, 513, 0x45},
    {overview_terror_heap_bytes, 514, 0x73},
    {overview_terror_heap_bytes, 515, 0x74},
    {overview_terror_heap_bytes, 516, 0x6f},
    {overview_terror_heap_bytes, 517, 0x72},
    {overview_terror_heap_bytes, 518, 0x69},
    {overview_terror_heap_bytes, 519, 0x6c},
    {overview_terror_heap_bytes, 520, 0x2c},
    {overview_terror_heap_bytes, 521, 0x20},
    {overview_terror_heap_bytes, 522, 0x53},
    {overview_terror_heap_bytes, 523, 0x75},
    {overview_terror_heap_bytes, 524, 0x74},
    {overview_terror_heap_bytes, 525, 0x65},
    {overview_terror_heap_bytes, 526, 0x6b},
    {overview_terror_heap_bytes, 641, 0x53},
    {overview_terror_heap_bytes, 642, 0x75},
    {overview_terror_heap_bytes, 643, 0x74},
    {overview_terror_heap_bytes, 644, 0x65},
    {overview_terror_heap_bytes, 645, 0x6b},
    {overview_terror_heap_bytes, 1, 0x31},
    {overview_terror_heap_bytes, 2, 0x34},
    {overview_terror_heap_bytes, 129, 0x30},
    {overview_terror_heap_bytes, 257, 0x56},
    {overview_terror_heap_bytes, 258, 0x65},
    {overview_terror_heap_bytes, 259, 0x6c},
    {overview_terror_heap_bytes, 260, 0x64},
    {overview_terror_heap_bytes, 261, 0x74},
    {overview_terror_heap_bytes, 262, 0x2c},
    {overview_terror_heap_bytes, 263, 0x20},
    {overview_terror_heap_bytes, 264, 0x56},
    {overview_terror_heap_bytes, 265, 0x65},
    {overview_terror_heap_bytes, 266, 0x6c},
    {overview_terror_heap_bytes, 267, 0x64},
    {overview_terror_heap_bytes, 268, 0x74},
    {overview_terror_heap_bytes, 385, 0x56},
    {overview_terror_heap_bytes, 386, 0x65},
    {overview_terror_heap_bytes, 387, 0x6c},
    {overview_terror_heap_bytes, 388, 0x64},
    {overview_terror_heap_bytes, 389, 0x74},
    {overview_terror_heap_bytes, 390, 0x2c},
    {overview_terror_heap_bytes, 391, 0x20},
    {overview_terror_heap_bytes, 392, 0x56},
    {overview_terror_heap_bytes, 393, 0x65},
    {overview_terror_heap_bytes, 394, 0x6c},
    {overview_terror_heap_bytes, 395, 0x64},
    {overview_terror_heap_bytes, 396, 0x74},
    {overview_terror_heap_bytes, 513, 0x56},
    {overview_terror_heap_bytes, 514, 0x65},
    {overview_terror_heap_bytes, 515, 0x6c},
    {overview_terror_heap_bytes, 516, 0x64},
    {overview_terror_heap_bytes, 517, 0x74},
    {overview_terror_heap_bytes, 518, 0x2c},
    {overview_terror_heap_bytes, 519, 0x20},
    {overview_terror_heap_bytes, 520, 0x56},
    {overview_terror_heap_bytes, 521, 0x65},
    {overview_terror_heap_bytes, 522, 0x6c},
    {overview_terror_heap_bytes, 523, 0x64},
    {overview_terror_heap_bytes, 524, 0x74},
    {overview_terror_heap_bytes, 641, 0x56},
    {overview_terror_heap_bytes, 642, 0x65},
    {overview_terror_heap_bytes, 643, 0x6c},
    {overview_terror_heap_bytes, 644, 0x64},
    {overview_terror_heap_bytes, 645, 0x74},
    {overview_terror_heap_bytes, 646, 0x2c},
    {overview_terror_heap_bytes, 647, 0x20},
    {overview_terror_heap_bytes, 648, 0x56},
    {overview_terror_heap_bytes, 649, 0x65},
    {overview_terror_heap_bytes, 650, 0x6c},
    {overview_terror_heap_bytes, 651, 0x64},
    {overview_terror_heap_bytes, 652, 0x74},
    {overview_terror_heap_bytes, 1, 0x31},
    {overview_terror_heap_bytes, 2, 0x30},
    {overview_terror_heap_bytes, 3, 0x30},
    {overview_terror_heap_bytes, 129, 0x30},
    {overview_terror_heap_bytes, 257, 0x4b},
    {overview_terror_heap_bytes, 258, 0x61},
    {overview_terror_heap_bytes, 259, 0x6e},
    {overview_terror_heap_bytes, 260, 0x64},
    {overview_terror_heap_bytes, 261, 0x72},
    {overview_terror_heap_bytes, 262, 0x61},
    {overview_terror_heap_bytes, 263, 0x2c},
    {overview_terror_heap_bytes, 264, 0x20},
    {overview_terror_heap_bytes, 265, 0x4c},
    {overview_terror_heap_bytes, 266, 0x69},
    {overview_terror_heap_bytes, 267, 0x68},
    {overview_terror_heap_bytes, 268, 0x72},
    {overview_terror_heap_bytes, 269, 0x20},
    {overview_terror_heap_bytes, 270, 0x47},
    {overview_terror_heap_bytes, 271, 0x61},
    {overview_terror_heap_bytes, 272, 0x74},
    {overview_terror_heap_bytes, 273, 0x65},
    {overview_terror_heap_bytes, 385, 0x4b},
    {overview_terror_heap_bytes, 386, 0x61},
    {overview_terror_heap_bytes, 387, 0x6e},
    {overview_terror_heap_bytes, 388, 0x64},
    {overview_terror_heap_bytes, 389, 0x72},
    {overview_terror_heap_bytes, 390, 0x61},
    {overview_terror_heap_bytes, 391, 0x2c},
    {overview_terror_heap_bytes, 392, 0x20},
    {overview_terror_heap_bytes, 393, 0x4c},
    {overview_terror_heap_bytes, 394, 0x69},
    {overview_terror_heap_bytes, 395, 0x68},
    {overview_terror_heap_bytes, 396, 0x72},
    {overview_terror_heap_bytes, 397, 0x20},
    {overview_terror_heap_bytes, 398, 0x47},
    {overview_terror_heap_bytes, 399, 0x61},
    {overview_terror_heap_bytes, 400, 0x74},
    {overview_terror_heap_bytes, 401, 0x65},
    {overview_terror_heap_bytes, 513, 0x4b},
    {overview_terror_heap_bytes, 514, 0x61},
    {overview_terror_heap_bytes, 515, 0x6e},
    {overview_terror_heap_bytes, 516, 0x64},
    {overview_terror_heap_bytes, 517, 0x72},
    {overview_terror_heap_bytes, 518, 0x61},
    {overview_terror_heap_bytes, 519, 0x2c},
    {overview_terror_heap_bytes, 520, 0x20},
    {overview_terror_heap_bytes, 521, 0x4c},
    {overview_terror_heap_bytes, 522, 0x69},
    {overview_terror_heap_bytes, 523, 0x68},
    {overview_terror_heap_bytes, 524, 0x72},
    {overview_terror_heap_bytes, 525, 0x20},
    {overview_terror_heap_bytes, 526, 0x47},
    {overview_terror_heap_bytes, 527, 0x61},
    {overview_terror_heap_bytes, 528, 0x74},
    {overview_terror_heap_bytes, 529, 0x65},
    {overview_terror_heap_bytes, 641, 0x4b},
    {overview_terror_heap_bytes, 642, 0x61},
    {overview_terror_heap_bytes, 643, 0x6e},
    {overview_terror_heap_bytes, 644, 0x64},
    {overview_terror_heap_bytes, 645, 0x72},
    {overview_terror_heap_bytes, 646, 0x61},
    {overview_terror_heap_bytes, 647, 0x2c},
    {overview_terror_heap_bytes, 648, 0x20},
    {overview_terror_heap_bytes, 649, 0x4c},
    {overview_terror_heap_bytes, 650, 0x69},
    {overview_terror_heap_bytes, 651, 0x68},
    {overview_terror_heap_bytes, 652, 0x72},
    {overview_terror_heap_bytes, 653, 0x20},
    {overview_terror_heap_bytes, 654, 0x47},
    {overview_terror_heap_bytes, 655, 0x61},
    {overview_terror_heap_bytes, 656, 0x74},
    {overview_terror_heap_bytes, 657, 0x65},
    {overview_terror_heap_bytes, 1, 0x30},
    {overview_terror_heap_bytes, 129, 0x31},
    {overview_terror_heap_bytes, 130, 0x30},
    {overview_terror_heap_bytes, 131, 0x30},
    {overview_terror_heap_bytes, 257, 0x41},
    {overview_terror_heap_bytes, 258, 0x6c},
    {overview_terror_heap_bytes, 259, 0x74},
    {overview_terror_heap_bytes, 260, 0x75},
    {overview_terror_heap_bytes, 261, 0x73},
    {overview_terror_heap_bytes, 262, 0x2c},
    {overview_terror_heap_bytes, 263, 0x20},
    {overview_terror_heap_bytes, 264, 0x45},
    {overview_terror_heap_bytes, 265, 0x73},
    {overview_terror_heap_bytes, 266, 0x74},
    {overview_terror_heap_bytes, 267, 0x6f},
    {overview_terror_heap_bytes, 268, 0x72},
    {overview_terror_heap_bytes, 269, 0x69},
    {overview_terror_heap_bytes, 270, 0x6c},
    {overview_terror_heap_bytes, 271, 0x2c},
    {overview_terror_heap_bytes, 272, 0x20},
    {overview_terror_heap_bytes, 273, 0x45},
    {overview_terror_heap_bytes, 274, 0x73},
    {overview_terror_heap_bytes, 275, 0x74},
    {overview_terror_heap_bytes, 276, 0x6f},
    {overview_terror_heap_bytes, 277, 0x72},
    {overview_terror_heap_bytes, 278, 0x69},
    {overview_terror_heap_bytes, 279, 0x6c},
    {overview_terror_heap_bytes, 385, 0x41},
    {overview_terror_heap_bytes, 386, 0x6c},
    {overview_terror_heap_bytes, 387, 0x74},
    {overview_terror_heap_bytes, 388, 0x75},
    {overview_terror_heap_bytes, 389, 0x73},
    {overview_terror_heap_bytes, 390, 0x2c},
    {overview_terror_heap_bytes, 391, 0x20},
    {overview_terror_heap_bytes, 392, 0x45},
    {overview_terror_heap_bytes, 393, 0x73},
    {overview_terror_heap_bytes, 394, 0x74},
    {overview_terror_heap_bytes, 395, 0x6f},
    {overview_terror_heap_bytes, 396, 0x72},
    {overview_terror_heap_bytes, 397, 0x69},
    {overview_terror_heap_bytes, 398, 0x6c},
    {overview_terror_heap_bytes, 399, 0x2c},
    {overview_terror_heap_bytes, 400, 0x20},
    {overview_terror_heap_bytes, 401, 0x45},
    {overview_terror_heap_bytes, 402, 0x73},
    {overview_terror_heap_bytes, 403, 0x74},
    {overview_terror_heap_bytes, 404, 0x6f},
    {overview_terror_heap_bytes, 405, 0x72},
    {overview_terror_heap_bytes, 406, 0x69},
    {overview_terror_heap_bytes, 407, 0x6c},
    {overview_terror_heap_bytes, 1, 0x34},
    {overview_terror_heap_bytes, 2, 0x32},
    {overview_terror_heap_bytes, 129, 0x35},
    {overview_terror_heap_bytes, 130, 0x37},
    {overview_terror_heap_bytes, 257, 0x41},
    {overview_terror_heap_bytes, 258, 0x6c},
    {overview_terror_heap_bytes, 259, 0x74},
    {overview_terror_heap_bytes, 260, 0x75},
    {overview_terror_heap_bytes, 261, 0x73},
    {overview_terror_heap_bytes, 385, 0x41},
    {overview_terror_heap_bytes, 386, 0x6c},
    {overview_terror_heap_bytes, 387, 0x74},
    {overview_terror_heap_bytes, 388, 0x75},
    {overview_terror_heap_bytes, 389, 0x73},
    {overview_terror_heap_bytes, 1, 0x34},
    {overview_terror_heap_bytes, 2, 0x32},
    {overview_terror_heap_bytes, 129, 0x34},
    {overview_terror_heap_bytes, 130, 0x32},
    {overview_terror_heap_bytes, 1, 0x32},
    {overview_terror_heap_bytes, 2, 0x38},
    {overview_terror_heap_bytes, 129, 0x37},
    {overview_terror_heap_bytes, 130, 0x31},
    {overview_terror_heap_bytes, 257, 0x53},
    {overview_terror_heap_bytes, 258, 0x75},
    {overview_terror_heap_bytes, 259, 0x74},
    {overview_terror_heap_bytes, 260, 0x65},
    {overview_terror_heap_bytes, 261, 0x6b},
    {overview_terror_heap_bytes, 262, 0x2c},
    {overview_terror_heap_bytes, 263, 0x20},
    {overview_terror_heap_bytes, 264, 0x53},
    {overview_terror_heap_bytes, 265, 0x75},
    {overview_terror_heap_bytes, 266, 0x74},
    {overview_terror_heap_bytes, 267, 0x65},
    {overview_terror_heap_bytes, 268, 0x6b},
    {overview_terror_heap_bytes, 269, 0x2c},
    {overview_terror_heap_bytes, 270, 0x20},
    {overview_terror_heap_bytes, 271, 0x54},
    {overview_terror_heap_bytes, 272, 0x61},
    {overview_terror_heap_bytes, 273, 0x72},
    {overview_terror_heap_bytes, 274, 0x6f},
    {overview_terror_heap_bytes, 275, 0x73},
    {overview_terror_heap_bytes, 276, 0x20},
    {overview_terror_heap_bytes, 277, 0x52},
    {overview_terror_heap_bytes, 278, 0x65},
    {overview_terror_heap_bytes, 279, 0x61},
    {overview_terror_heap_bytes, 280, 0x63},
    {overview_terror_heap_bytes, 281, 0x68},
    {overview_terror_heap_bytes, 385, 0x53},
    {overview_terror_heap_bytes, 386, 0x75},
    {overview_terror_heap_bytes, 387, 0x74},
    {overview_terror_heap_bytes, 388, 0x65},
    {overview_terror_heap_bytes, 389, 0x6b},
    {overview_terror_heap_bytes, 390, 0x2c},
    {overview_terror_heap_bytes, 391, 0x20},
    {overview_terror_heap_bytes, 392, 0x53},
    {overview_terror_heap_bytes, 393, 0x75},
    {overview_terror_heap_bytes, 394, 0x74},
    {overview_terror_heap_bytes, 395, 0x65},
    {overview_terror_heap_bytes, 396, 0x6b},
    {overview_terror_heap_bytes, 397, 0x2c},
    {overview_terror_heap_bytes, 398, 0x20},
    {overview_terror_heap_bytes, 399, 0x54},
    {overview_terror_heap_bytes, 400, 0x61},
    {overview_terror_heap_bytes, 401, 0x72},
    {overview_terror_heap_bytes, 402, 0x6f},
    {overview_terror_heap_bytes, 403, 0x73},
    {overview_terror_heap_bytes, 404, 0x20},
    {overview_terror_heap_bytes, 405, 0x52},
    {overview_terror_heap_bytes, 406, 0x65},
    {overview_terror_heap_bytes, 407, 0x61},
    {overview_terror_heap_bytes, 408, 0x63},
    {overview_terror_heap_bytes, 409, 0x68},
};
enum OverviewTerrorCalled : uint8_t { overview_terror_calls_read_number, overview_terror_calls_read_text, overview_terror_calls_set_field, overview_terror_calls_first_field, overview_terror_calls_next_field, overview_terror_calls_field_type, overview_terror_calls_field_key, overview_terror_calls_field_int, overview_terror_calls_field_uint, overview_terror_calls_field_text, overview_terror_calls_lay_out, overview_terror_calls_free_memory, overview_terror_calls_new_memory };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OverviewTerrorCall {
    OverviewTerrorCalled called{};
    uint8_t argument_count{};
    OverviewTerrorRef arguments[3]{};
    OverviewTerrorRef result{};
};
inline constexpr OverviewTerrorCall overview_terror_calls[] = {
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 256}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 384}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 512}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 512}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 640}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 640}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 256}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 384}}, {-1, 0}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 256}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 384}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 512}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 512}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 640}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 640}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 256}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 384}}, {-1, 0}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 256}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 384}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 512}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 512}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 640}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 640}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 384}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 256}}, {-1, 0}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 256}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 384}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 512}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 512}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 640}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 640}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 384}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 256}}, {-1, 0}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 256}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 384}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 512}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 512}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 640}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 640}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 256}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 384}}, {-1, 0}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 256}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 384}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 512}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 512}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 640}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 640}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 256}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 384}}, {-1, 0}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 256}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 384}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 384}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 256}}, {-1, 0}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 256}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 384}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 384}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 256}}, {-1, 0}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 0}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 128}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 128}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_read_text, 3, {{overview_terror_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 256}},
    {overview_terror_calls_new_memory, 1, {{-1, 33}}, {overview_terror_heap_bytes, 384}},
    {overview_terror_calls_set_field, 3, {{overview_terror_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 384}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_heap_bytes, 256}}, {-1, 0}},
    {overview_terror_calls_first_field, 1, {{overview_terror_bag_bytes, 0}}, {-1, 0}},
    {overview_terror_calls_free_memory, 1, {{overview_terror_sent, 0}}, {-1, 0}},
};
// End of reference cases qqxhrjnzgg.

// Reference cases, generated: set hxmnjthxmt, 11 cases. Do not edit by hand.
enum OverviewShareBuffer : int8_t { overview_share_console_bytes, overview_share_needed_bytes, overview_share_dialog_bytes, overview_share_list_bytes, overview_share_territories, overview_share_names, overview_share_sent, overview_share_field_name, overview_share_heap_bytes, overview_share_page_bytes, overview_share_bag_bytes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OverviewShareRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OverviewShareCase {
    const char* name{};
    uint32_t command{};
    OverviewShareRef bag{};
    int32_t console_bytes_selected{};
    OverviewShareRef console_bytes_dialog{};
    OverviewShareRef console_bytes_needed{};
    OverviewShareRef console_bytes_needed_end{};
    OverviewShareRef console_bytes_needed_room{};
    OverviewShareRef dialog_bytes_fields{};
    OverviewShareRef list_bytes_refs[29]{};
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
    OverviewShareRef console{};
    OverviewShareRef list_first{};
    OverviewShareRef list_end{};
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
inline constexpr OverviewShareCase overview_share_cases[] = {
    {"0 and 0", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 0, 2, 0, 12},
    {"29 and 0", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 2, 4, 12, 12},
    {"0 and 29", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 6, 4, 24, 12},
    {"1 and 28", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 10, 3, 36, 12},
    {"2 and 3", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 1u, 1u, 2u, 2u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 13, 3, 48, 12},
    {"7 and 9", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 16, 4, 60, 12},
    {"14 and 15", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 20, 4, 72, 12},
    {"17 and 12", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 24, 4, 84, 12},
    {"20 and 4", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 0u, 0u, 0u, 0u, 0u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 28, 4, 96, 12},
    {"28 and 1", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 32, 3, 108, 12},
    {"13 and 11", 0u, {overview_share_bag_bytes, 0}, 5, {overview_share_dialog_bytes, 0}, {overview_share_needed_bytes, 0}, {overview_share_needed_bytes, 0}, {-1, 939534848}, {overview_share_page_bytes, 0}, {{overview_share_territories, 0}, {overview_share_territories, 576}, {overview_share_territories, 1152}, {overview_share_territories, 1728}, {overview_share_territories, 2304}, {overview_share_territories, 2880}, {overview_share_territories, 3456}, {overview_share_territories, 4032}, {overview_share_territories, 4608}, {overview_share_territories, 5184}, {overview_share_territories, 5760}, {overview_share_territories, 6336}, {overview_share_territories, 6912}, {overview_share_territories, 7488}, {overview_share_territories, 8064}, {overview_share_territories, 8640}, {overview_share_territories, 9216}, {overview_share_territories, 9792}, {overview_share_territories, 10368}, {overview_share_territories, 10944}, {overview_share_territories, 11520}, {overview_share_territories, 12096}, {overview_share_territories, 12672}, {overview_share_territories, 13248}, {overview_share_territories, 13824}, {overview_share_territories, 14400}, {overview_share_territories, 14976}, {overview_share_territories, 15552}, {overview_share_territories, 16128}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 0u, 0u, 0u, 0u, 0u, {overview_share_console_bytes, 0}, {overview_share_list_bytes, 0}, {-1, 939535732}, 1u, false, 0, 35, 4, 120, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OverviewShareChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OverviewShareChange overview_share_changes[] = {
    {overview_share_heap_bytes, 1, 0x30},
    {overview_share_heap_bytes, 129, 0x30},
    {overview_share_heap_bytes, 1, 0x31},
    {overview_share_heap_bytes, 2, 0x30},
    {overview_share_heap_bytes, 3, 0x30},
    {overview_share_heap_bytes, 129, 0x30},
    {overview_share_heap_bytes, 1, 0x30},
    {overview_share_heap_bytes, 129, 0x31},
    {overview_share_heap_bytes, 130, 0x30},
    {overview_share_heap_bytes, 131, 0x30},
    {overview_share_heap_bytes, 1, 0x33},
    {overview_share_heap_bytes, 129, 0x39},
    {overview_share_heap_bytes, 130, 0x36},
    {overview_share_heap_bytes, 1, 0x36},
    {overview_share_heap_bytes, 129, 0x31},
    {overview_share_heap_bytes, 130, 0x30},
    {overview_share_heap_bytes, 1, 0x32},
    {overview_share_heap_bytes, 2, 0x34},
    {overview_share_heap_bytes, 129, 0x33},
    {overview_share_heap_bytes, 130, 0x31},
    {overview_share_heap_bytes, 1, 0x34},
    {overview_share_heap_bytes, 2, 0x38},
    {overview_share_heap_bytes, 129, 0x35},
    {overview_share_heap_bytes, 130, 0x31},
    {overview_share_heap_bytes, 1, 0x35},
    {overview_share_heap_bytes, 2, 0x38},
    {overview_share_heap_bytes, 129, 0x34},
    {overview_share_heap_bytes, 130, 0x31},
    {overview_share_heap_bytes, 1, 0x36},
    {overview_share_heap_bytes, 2, 0x38},
    {overview_share_heap_bytes, 129, 0x31},
    {overview_share_heap_bytes, 130, 0x33},
    {overview_share_heap_bytes, 1, 0x39},
    {overview_share_heap_bytes, 2, 0x36},
    {overview_share_heap_bytes, 129, 0x33},
    {overview_share_heap_bytes, 1, 0x34},
    {overview_share_heap_bytes, 2, 0x34},
    {overview_share_heap_bytes, 129, 0x33},
    {overview_share_heap_bytes, 130, 0x37},
};
enum OverviewShareCalled : uint8_t { overview_share_calls_read_number, overview_share_calls_read_text, overview_share_calls_set_field, overview_share_calls_first_field, overview_share_calls_next_field, overview_share_calls_field_type, overview_share_calls_field_key, overview_share_calls_field_int, overview_share_calls_field_uint, overview_share_calls_field_text, overview_share_calls_lay_out, overview_share_calls_free_memory, overview_share_calls_new_memory };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OverviewShareCall {
    OverviewShareCalled called{};
    uint8_t argument_count{};
    OverviewShareRef arguments[3]{};
    OverviewShareRef result{};
};
inline constexpr OverviewShareCall overview_share_calls[] = {
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 0}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 0}}, {-1, 0}},
    {overview_share_calls_new_memory, 1, {{-1, 33}}, {overview_share_heap_bytes, 128}},
    {overview_share_calls_set_field, 3, {{overview_share_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_heap_bytes, 128}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_read_text, 3, {{overview_share_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_share_calls_first_field, 1, {{overview_share_bag_bytes, 0}}, {-1, 0}},
    {overview_share_calls_free_memory, 1, {{overview_share_sent, 0}}, {-1, 0}},
};
// End of reference cases hxmnjthxmt.

// Reference cases, generated: set vgrxsszvmg, 5 cases. Do not edit by hand.
enum OverviewHundredBuffer : int8_t { overview_hundred_console_bytes, overview_hundred_needed_bytes, overview_hundred_dialog_bytes, overview_hundred_list_bytes, overview_hundred_territories, overview_hundred_names, overview_hundred_sent, overview_hundred_field_name, overview_hundred_heap_bytes, overview_hundred_page_bytes, overview_hundred_bag_bytes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OverviewHundredRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OverviewHundredCase {
    const char* name{};
    uint32_t command{};
    OverviewHundredRef bag{};
    int32_t console_bytes_selected{};
    OverviewHundredRef console_bytes_dialog{};
    OverviewHundredRef console_bytes_needed{};
    OverviewHundredRef console_bytes_needed_end{};
    OverviewHundredRef console_bytes_needed_room{};
    OverviewHundredRef dialog_bytes_fields{};
    OverviewHundredRef list_bytes_refs[100]{};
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
    OverviewHundredRef console{};
    OverviewHundredRef list_first{};
    OverviewHundredRef list_end{};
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
inline constexpr OverviewHundredCase overview_hundred_cases[] = {
    {"29 and 57", 0u, {overview_hundred_bag_bytes, 0}, 5, {overview_hundred_dialog_bytes, 0}, {overview_hundred_needed_bytes, 0}, {overview_hundred_needed_bytes, 0}, {-1, 939534848}, {overview_hundred_page_bytes, 0}, {{overview_hundred_territories, 0}, {overview_hundred_territories, 576}, {overview_hundred_territories, 1152}, {overview_hundred_territories, 1728}, {overview_hundred_territories, 2304}, {overview_hundred_territories, 2880}, {overview_hundred_territories, 3456}, {overview_hundred_territories, 4032}, {overview_hundred_territories, 4608}, {overview_hundred_territories, 5184}, {overview_hundred_territories, 5760}, {overview_hundred_territories, 6336}, {overview_hundred_territories, 6912}, {overview_hundred_territories, 7488}, {overview_hundred_territories, 8064}, {overview_hundred_territories, 8640}, {overview_hundred_territories, 9216}, {overview_hundred_territories, 9792}, {overview_hundred_territories, 10368}, {overview_hundred_territories, 10944}, {overview_hundred_territories, 11520}, {overview_hundred_territories, 12096}, {overview_hundred_territories, 12672}, {overview_hundred_territories, 13248}, {overview_hundred_territories, 13824}, {overview_hundred_territories, 14400}, {overview_hundred_territories, 14976}, {overview_hundred_territories, 15552}, {overview_hundred_territories, 16128}, {overview_hundred_territories, 16704}, {overview_hundred_territories, 17280}, {overview_hundred_territories, 17856}, {overview_hundred_territories, 18432}, {overview_hundred_territories, 19008}, {overview_hundred_territories, 19584}, {overview_hundred_territories, 20160}, {overview_hundred_territories, 20736}, {overview_hundred_territories, 21312}, {overview_hundred_territories, 21888}, {overview_hundred_territories, 22464}, {overview_hundred_territories, 23040}, {overview_hundred_territories, 23616}, {overview_hundred_territories, 24192}, {overview_hundred_territories, 24768}, {overview_hundred_territories, 25344}, {overview_hundred_territories, 25920}, {overview_hundred_territories, 26496}, {overview_hundred_territories, 27072}, {overview_hundred_territories, 27648}, {overview_hundred_territories, 28224}, {overview_hundred_territories, 28800}, {overview_hundred_territories, 29376}, {overview_hundred_territories, 29952}, {overview_hundred_territories, 30528}, {overview_hundred_territories, 31104}, {overview_hundred_territories, 31680}, {overview_hundred_territories, 32256}, {overview_hundred_territories, 32832}, {overview_hundred_territories, 33408}, {overview_hundred_territories, 33984}, {overview_hundred_territories, 34560}, {overview_hundred_territories, 35136}, {overview_hundred_territories, 35712}, {overview_hundred_territories, 36288}, {overview_hundred_territories, 36864}, {overview_hundred_territories, 37440}, {overview_hundred_territories, 38016}, {overview_hundred_territories, 38592}, {overview_hundred_territories, 39168}, {overview_hundred_territories, 39744}, {overview_hundred_territories, 40320}, {overview_hundred_territories, 40896}, {overview_hundred_territories, 41472}, {overview_hundred_territories, 42048}, {overview_hundred_territories, 42624}, {overview_hundred_territories, 43200}, {overview_hundred_territories, 43776}, {overview_hundred_territories, 44352}, {overview_hundred_territories, 44928}, {overview_hundred_territories, 45504}, {overview_hundred_territories, 46080}, {overview_hundred_territories, 46656}, {overview_hundred_territories, 47232}, {overview_hundred_territories, 47808}, {overview_hundred_territories, 48384}, {overview_hundred_territories, 48960}, {overview_hundred_territories, 49536}, {overview_hundred_territories, 50112}, {overview_hundred_territories, 50688}, {overview_hundred_territories, 51264}, {overview_hundred_territories, 51840}, {overview_hundred_territories, 52416}, {overview_hundred_territories, 52992}, {overview_hundred_territories, 53568}, {overview_hundred_territories, 54144}, {overview_hundred_territories, 54720}, {overview_hundred_territories, 55296}, {overview_hundred_territories, 55872}, {overview_hundred_territories, 56448}, {overview_hundred_territories, 57024}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {overview_hundred_console_bytes, 0}, {overview_hundred_list_bytes, 0}, {-1, 939536016}, 1u, false, 0, 0, 4, 0, 12},
    {"58 and 28", 0u, {overview_hundred_bag_bytes, 0}, 5, {overview_hundred_dialog_bytes, 0}, {overview_hundred_needed_bytes, 0}, {overview_hundred_needed_bytes, 0}, {-1, 939534848}, {overview_hundred_page_bytes, 0}, {{overview_hundred_territories, 0}, {overview_hundred_territories, 576}, {overview_hundred_territories, 1152}, {overview_hundred_territories, 1728}, {overview_hundred_territories, 2304}, {overview_hundred_territories, 2880}, {overview_hundred_territories, 3456}, {overview_hundred_territories, 4032}, {overview_hundred_territories, 4608}, {overview_hundred_territories, 5184}, {overview_hundred_territories, 5760}, {overview_hundred_territories, 6336}, {overview_hundred_territories, 6912}, {overview_hundred_territories, 7488}, {overview_hundred_territories, 8064}, {overview_hundred_territories, 8640}, {overview_hundred_territories, 9216}, {overview_hundred_territories, 9792}, {overview_hundred_territories, 10368}, {overview_hundred_territories, 10944}, {overview_hundred_territories, 11520}, {overview_hundred_territories, 12096}, {overview_hundred_territories, 12672}, {overview_hundred_territories, 13248}, {overview_hundred_territories, 13824}, {overview_hundred_territories, 14400}, {overview_hundred_territories, 14976}, {overview_hundred_territories, 15552}, {overview_hundred_territories, 16128}, {overview_hundred_territories, 16704}, {overview_hundred_territories, 17280}, {overview_hundred_territories, 17856}, {overview_hundred_territories, 18432}, {overview_hundred_territories, 19008}, {overview_hundred_territories, 19584}, {overview_hundred_territories, 20160}, {overview_hundred_territories, 20736}, {overview_hundred_territories, 21312}, {overview_hundred_territories, 21888}, {overview_hundred_territories, 22464}, {overview_hundred_territories, 23040}, {overview_hundred_territories, 23616}, {overview_hundred_territories, 24192}, {overview_hundred_territories, 24768}, {overview_hundred_territories, 25344}, {overview_hundred_territories, 25920}, {overview_hundred_territories, 26496}, {overview_hundred_territories, 27072}, {overview_hundred_territories, 27648}, {overview_hundred_territories, 28224}, {overview_hundred_territories, 28800}, {overview_hundred_territories, 29376}, {overview_hundred_territories, 29952}, {overview_hundred_territories, 30528}, {overview_hundred_territories, 31104}, {overview_hundred_territories, 31680}, {overview_hundred_territories, 32256}, {overview_hundred_territories, 32832}, {overview_hundred_territories, 33408}, {overview_hundred_territories, 33984}, {overview_hundred_territories, 34560}, {overview_hundred_territories, 35136}, {overview_hundred_territories, 35712}, {overview_hundred_territories, 36288}, {overview_hundred_territories, 36864}, {overview_hundred_territories, 37440}, {overview_hundred_territories, 38016}, {overview_hundred_territories, 38592}, {overview_hundred_territories, 39168}, {overview_hundred_territories, 39744}, {overview_hundred_territories, 40320}, {overview_hundred_territories, 40896}, {overview_hundred_territories, 41472}, {overview_hundred_territories, 42048}, {overview_hundred_territories, 42624}, {overview_hundred_territories, 43200}, {overview_hundred_territories, 43776}, {overview_hundred_territories, 44352}, {overview_hundred_territories, 44928}, {overview_hundred_territories, 45504}, {overview_hundred_territories, 46080}, {overview_hundred_territories, 46656}, {overview_hundred_territories, 47232}, {overview_hundred_territories, 47808}, {overview_hundred_territories, 48384}, {overview_hundred_territories, 48960}, {overview_hundred_territories, 49536}, {overview_hundred_territories, 50112}, {overview_hundred_territories, 50688}, {overview_hundred_territories, 51264}, {overview_hundred_territories, 51840}, {overview_hundred_territories, 52416}, {overview_hundred_territories, 52992}, {overview_hundred_territories, 53568}, {overview_hundred_territories, 54144}, {overview_hundred_territories, 54720}, {overview_hundred_territories, 55296}, {overview_hundred_territories, 55872}, {overview_hundred_territories, 56448}, {overview_hundred_territories, 57024}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {overview_hundred_console_bytes, 0}, {overview_hundred_list_bytes, 0}, {-1, 939536016}, 1u, false, 0, 4, 4, 12, 12},
    {"7 and 14", 0u, {overview_hundred_bag_bytes, 0}, 5, {overview_hundred_dialog_bytes, 0}, {overview_hundred_needed_bytes, 0}, {overview_hundred_needed_bytes, 0}, {-1, 939534848}, {overview_hundred_page_bytes, 0}, {{overview_hundred_territories, 0}, {overview_hundred_territories, 576}, {overview_hundred_territories, 1152}, {overview_hundred_territories, 1728}, {overview_hundred_territories, 2304}, {overview_hundred_territories, 2880}, {overview_hundred_territories, 3456}, {overview_hundred_territories, 4032}, {overview_hundred_territories, 4608}, {overview_hundred_territories, 5184}, {overview_hundred_territories, 5760}, {overview_hundred_territories, 6336}, {overview_hundred_territories, 6912}, {overview_hundred_territories, 7488}, {overview_hundred_territories, 8064}, {overview_hundred_territories, 8640}, {overview_hundred_territories, 9216}, {overview_hundred_territories, 9792}, {overview_hundred_territories, 10368}, {overview_hundred_territories, 10944}, {overview_hundred_territories, 11520}, {overview_hundred_territories, 12096}, {overview_hundred_territories, 12672}, {overview_hundred_territories, 13248}, {overview_hundred_territories, 13824}, {overview_hundred_territories, 14400}, {overview_hundred_territories, 14976}, {overview_hundred_territories, 15552}, {overview_hundred_territories, 16128}, {overview_hundred_territories, 16704}, {overview_hundred_territories, 17280}, {overview_hundred_territories, 17856}, {overview_hundred_territories, 18432}, {overview_hundred_territories, 19008}, {overview_hundred_territories, 19584}, {overview_hundred_territories, 20160}, {overview_hundred_territories, 20736}, {overview_hundred_territories, 21312}, {overview_hundred_territories, 21888}, {overview_hundred_territories, 22464}, {overview_hundred_territories, 23040}, {overview_hundred_territories, 23616}, {overview_hundred_territories, 24192}, {overview_hundred_territories, 24768}, {overview_hundred_territories, 25344}, {overview_hundred_territories, 25920}, {overview_hundred_territories, 26496}, {overview_hundred_territories, 27072}, {overview_hundred_territories, 27648}, {overview_hundred_territories, 28224}, {overview_hundred_territories, 28800}, {overview_hundred_territories, 29376}, {overview_hundred_territories, 29952}, {overview_hundred_territories, 30528}, {overview_hundred_territories, 31104}, {overview_hundred_territories, 31680}, {overview_hundred_territories, 32256}, {overview_hundred_territories, 32832}, {overview_hundred_territories, 33408}, {overview_hundred_territories, 33984}, {overview_hundred_territories, 34560}, {overview_hundred_territories, 35136}, {overview_hundred_territories, 35712}, {overview_hundred_territories, 36288}, {overview_hundred_territories, 36864}, {overview_hundred_territories, 37440}, {overview_hundred_territories, 38016}, {overview_hundred_territories, 38592}, {overview_hundred_territories, 39168}, {overview_hundred_territories, 39744}, {overview_hundred_territories, 40320}, {overview_hundred_territories, 40896}, {overview_hundred_territories, 41472}, {overview_hundred_territories, 42048}, {overview_hundred_territories, 42624}, {overview_hundred_territories, 43200}, {overview_hundred_territories, 43776}, {overview_hundred_territories, 44352}, {overview_hundred_territories, 44928}, {overview_hundred_territories, 45504}, {overview_hundred_territories, 46080}, {overview_hundred_territories, 46656}, {overview_hundred_territories, 47232}, {overview_hundred_territories, 47808}, {overview_hundred_territories, 48384}, {overview_hundred_territories, 48960}, {overview_hundred_territories, 49536}, {overview_hundred_territories, 50112}, {overview_hundred_territories, 50688}, {overview_hundred_territories, 51264}, {overview_hundred_territories, 51840}, {overview_hundred_territories, 52416}, {overview_hundred_territories, 52992}, {overview_hundred_territories, 53568}, {overview_hundred_territories, 54144}, {overview_hundred_territories, 54720}, {overview_hundred_territories, 55296}, {overview_hundred_territories, 55872}, {overview_hundred_territories, 56448}, {overview_hundred_territories, 57024}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {overview_hundred_console_bytes, 0}, {overview_hundred_list_bytes, 0}, {-1, 939536016}, 1u, false, 0, 8, 3, 24, 12},
    {"55 and 35", 0u, {overview_hundred_bag_bytes, 0}, 5, {overview_hundred_dialog_bytes, 0}, {overview_hundred_needed_bytes, 0}, {overview_hundred_needed_bytes, 0}, {-1, 939534848}, {overview_hundred_page_bytes, 0}, {{overview_hundred_territories, 0}, {overview_hundred_territories, 576}, {overview_hundred_territories, 1152}, {overview_hundred_territories, 1728}, {overview_hundred_territories, 2304}, {overview_hundred_territories, 2880}, {overview_hundred_territories, 3456}, {overview_hundred_territories, 4032}, {overview_hundred_territories, 4608}, {overview_hundred_territories, 5184}, {overview_hundred_territories, 5760}, {overview_hundred_territories, 6336}, {overview_hundred_territories, 6912}, {overview_hundred_territories, 7488}, {overview_hundred_territories, 8064}, {overview_hundred_territories, 8640}, {overview_hundred_territories, 9216}, {overview_hundred_territories, 9792}, {overview_hundred_territories, 10368}, {overview_hundred_territories, 10944}, {overview_hundred_territories, 11520}, {overview_hundred_territories, 12096}, {overview_hundred_territories, 12672}, {overview_hundred_territories, 13248}, {overview_hundred_territories, 13824}, {overview_hundred_territories, 14400}, {overview_hundred_territories, 14976}, {overview_hundred_territories, 15552}, {overview_hundred_territories, 16128}, {overview_hundred_territories, 16704}, {overview_hundred_territories, 17280}, {overview_hundred_territories, 17856}, {overview_hundred_territories, 18432}, {overview_hundred_territories, 19008}, {overview_hundred_territories, 19584}, {overview_hundred_territories, 20160}, {overview_hundred_territories, 20736}, {overview_hundred_territories, 21312}, {overview_hundred_territories, 21888}, {overview_hundred_territories, 22464}, {overview_hundred_territories, 23040}, {overview_hundred_territories, 23616}, {overview_hundred_territories, 24192}, {overview_hundred_territories, 24768}, {overview_hundred_territories, 25344}, {overview_hundred_territories, 25920}, {overview_hundred_territories, 26496}, {overview_hundred_territories, 27072}, {overview_hundred_territories, 27648}, {overview_hundred_territories, 28224}, {overview_hundred_territories, 28800}, {overview_hundred_territories, 29376}, {overview_hundred_territories, 29952}, {overview_hundred_territories, 30528}, {overview_hundred_territories, 31104}, {overview_hundred_territories, 31680}, {overview_hundred_territories, 32256}, {overview_hundred_territories, 32832}, {overview_hundred_territories, 33408}, {overview_hundred_territories, 33984}, {overview_hundred_territories, 34560}, {overview_hundred_territories, 35136}, {overview_hundred_territories, 35712}, {overview_hundred_territories, 36288}, {overview_hundred_territories, 36864}, {overview_hundred_territories, 37440}, {overview_hundred_territories, 38016}, {overview_hundred_territories, 38592}, {overview_hundred_territories, 39168}, {overview_hundred_territories, 39744}, {overview_hundred_territories, 40320}, {overview_hundred_territories, 40896}, {overview_hundred_territories, 41472}, {overview_hundred_territories, 42048}, {overview_hundred_territories, 42624}, {overview_hundred_territories, 43200}, {overview_hundred_territories, 43776}, {overview_hundred_territories, 44352}, {overview_hundred_territories, 44928}, {overview_hundred_territories, 45504}, {overview_hundred_territories, 46080}, {overview_hundred_territories, 46656}, {overview_hundred_territories, 47232}, {overview_hundred_territories, 47808}, {overview_hundred_territories, 48384}, {overview_hundred_territories, 48960}, {overview_hundred_territories, 49536}, {overview_hundred_territories, 50112}, {overview_hundred_territories, 50688}, {overview_hundred_territories, 51264}, {overview_hundred_territories, 51840}, {overview_hundred_territories, 52416}, {overview_hundred_territories, 52992}, {overview_hundred_territories, 53568}, {overview_hundred_territories, 54144}, {overview_hundred_territories, 54720}, {overview_hundred_territories, 55296}, {overview_hundred_territories, 55872}, {overview_hundred_territories, 56448}, {overview_hundred_territories, 57024}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {overview_hundred_console_bytes, 0}, {overview_hundred_list_bytes, 0}, {-1, 939536016}, 1u, false, 0, 11, 4, 36, 12},
    {"56 and 1", 0u, {overview_hundred_bag_bytes, 0}, 5, {overview_hundred_dialog_bytes, 0}, {overview_hundred_needed_bytes, 0}, {overview_hundred_needed_bytes, 0}, {-1, 939534848}, {overview_hundred_page_bytes, 0}, {{overview_hundred_territories, 0}, {overview_hundred_territories, 576}, {overview_hundred_territories, 1152}, {overview_hundred_territories, 1728}, {overview_hundred_territories, 2304}, {overview_hundred_territories, 2880}, {overview_hundred_territories, 3456}, {overview_hundred_territories, 4032}, {overview_hundred_territories, 4608}, {overview_hundred_territories, 5184}, {overview_hundred_territories, 5760}, {overview_hundred_territories, 6336}, {overview_hundred_territories, 6912}, {overview_hundred_territories, 7488}, {overview_hundred_territories, 8064}, {overview_hundred_territories, 8640}, {overview_hundred_territories, 9216}, {overview_hundred_territories, 9792}, {overview_hundred_territories, 10368}, {overview_hundred_territories, 10944}, {overview_hundred_territories, 11520}, {overview_hundred_territories, 12096}, {overview_hundred_territories, 12672}, {overview_hundred_territories, 13248}, {overview_hundred_territories, 13824}, {overview_hundred_territories, 14400}, {overview_hundred_territories, 14976}, {overview_hundred_territories, 15552}, {overview_hundred_territories, 16128}, {overview_hundred_territories, 16704}, {overview_hundred_territories, 17280}, {overview_hundred_territories, 17856}, {overview_hundred_territories, 18432}, {overview_hundred_territories, 19008}, {overview_hundred_territories, 19584}, {overview_hundred_territories, 20160}, {overview_hundred_territories, 20736}, {overview_hundred_territories, 21312}, {overview_hundred_territories, 21888}, {overview_hundred_territories, 22464}, {overview_hundred_territories, 23040}, {overview_hundred_territories, 23616}, {overview_hundred_territories, 24192}, {overview_hundred_territories, 24768}, {overview_hundred_territories, 25344}, {overview_hundred_territories, 25920}, {overview_hundred_territories, 26496}, {overview_hundred_territories, 27072}, {overview_hundred_territories, 27648}, {overview_hundred_territories, 28224}, {overview_hundred_territories, 28800}, {overview_hundred_territories, 29376}, {overview_hundred_territories, 29952}, {overview_hundred_territories, 30528}, {overview_hundred_territories, 31104}, {overview_hundred_territories, 31680}, {overview_hundred_territories, 32256}, {overview_hundred_territories, 32832}, {overview_hundred_territories, 33408}, {overview_hundred_territories, 33984}, {overview_hundred_territories, 34560}, {overview_hundred_territories, 35136}, {overview_hundred_territories, 35712}, {overview_hundred_territories, 36288}, {overview_hundred_territories, 36864}, {overview_hundred_territories, 37440}, {overview_hundred_territories, 38016}, {overview_hundred_territories, 38592}, {overview_hundred_territories, 39168}, {overview_hundred_territories, 39744}, {overview_hundred_territories, 40320}, {overview_hundred_territories, 40896}, {overview_hundred_territories, 41472}, {overview_hundred_territories, 42048}, {overview_hundred_territories, 42624}, {overview_hundred_territories, 43200}, {overview_hundred_territories, 43776}, {overview_hundred_territories, 44352}, {overview_hundred_territories, 44928}, {overview_hundred_territories, 45504}, {overview_hundred_territories, 46080}, {overview_hundred_territories, 46656}, {overview_hundred_territories, 47232}, {overview_hundred_territories, 47808}, {overview_hundred_territories, 48384}, {overview_hundred_territories, 48960}, {overview_hundred_territories, 49536}, {overview_hundred_territories, 50112}, {overview_hundred_territories, 50688}, {overview_hundred_territories, 51264}, {overview_hundred_territories, 51840}, {overview_hundred_territories, 52416}, {overview_hundred_territories, 52992}, {overview_hundred_territories, 53568}, {overview_hundred_territories, 54144}, {overview_hundred_territories, 54720}, {overview_hundred_territories, 55296}, {overview_hundred_territories, 55872}, {overview_hundred_territories, 56448}, {overview_hundred_territories, 57024}}, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {overview_hundred_console_bytes, 0}, {overview_hundred_list_bytes, 0}, {-1, 939536016}, 1u, false, 0, 15, 3, 48, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OverviewHundredChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OverviewHundredChange overview_hundred_changes[] = {
    {overview_hundred_heap_bytes, 1, 0x32},
    {overview_hundred_heap_bytes, 2, 0x38},
    {overview_hundred_heap_bytes, 129, 0x35},
    {overview_hundred_heap_bytes, 130, 0x36},
    {overview_hundred_heap_bytes, 1, 0x35},
    {overview_hundred_heap_bytes, 2, 0x37},
    {overview_hundred_heap_bytes, 129, 0x32},
    {overview_hundred_heap_bytes, 130, 0x38},
    {overview_hundred_heap_bytes, 1, 0x37},
    {overview_hundred_heap_bytes, 129, 0x31},
    {overview_hundred_heap_bytes, 130, 0x34},
    {overview_hundred_heap_bytes, 1, 0x35},
    {overview_hundred_heap_bytes, 2, 0x35},
    {overview_hundred_heap_bytes, 129, 0x33},
    {overview_hundred_heap_bytes, 130, 0x35},
    {overview_hundred_heap_bytes, 1, 0x35},
    {overview_hundred_heap_bytes, 2, 0x36},
    {overview_hundred_heap_bytes, 129, 0x31},
};
enum OverviewHundredCalled : uint8_t { overview_hundred_calls_read_number, overview_hundred_calls_read_text, overview_hundred_calls_set_field, overview_hundred_calls_first_field, overview_hundred_calls_next_field, overview_hundred_calls_field_type, overview_hundred_calls_field_key, overview_hundred_calls_field_int, overview_hundred_calls_field_uint, overview_hundred_calls_field_text, overview_hundred_calls_lay_out, overview_hundred_calls_free_memory, overview_hundred_calls_new_memory };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OverviewHundredCall {
    OverviewHundredCalled called{};
    uint8_t argument_count{};
    OverviewHundredRef arguments[3]{};
    OverviewHundredRef result{};
};
inline constexpr OverviewHundredCall overview_hundred_calls[] = {
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_new_memory, 1, {{-1, 33}}, {overview_hundred_heap_bytes, 0}},
    {overview_hundred_calls_set_field, 3, {{overview_hundred_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_heap_bytes, 0}}, {-1, 0}},
    {overview_hundred_calls_new_memory, 1, {{-1, 33}}, {overview_hundred_heap_bytes, 128}},
    {overview_hundred_calls_set_field, 3, {{overview_hundred_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_heap_bytes, 128}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_first_field, 1, {{overview_hundred_bag_bytes, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_sent, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_new_memory, 1, {{-1, 33}}, {overview_hundred_heap_bytes, 0}},
    {overview_hundred_calls_set_field, 3, {{overview_hundred_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_heap_bytes, 0}}, {-1, 0}},
    {overview_hundred_calls_new_memory, 1, {{-1, 33}}, {overview_hundred_heap_bytes, 128}},
    {overview_hundred_calls_set_field, 3, {{overview_hundred_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_heap_bytes, 128}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_first_field, 1, {{overview_hundred_bag_bytes, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_sent, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_new_memory, 1, {{-1, 33}}, {overview_hundred_heap_bytes, 0}},
    {overview_hundred_calls_set_field, 3, {{overview_hundred_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_heap_bytes, 0}}, {-1, 0}},
    {overview_hundred_calls_new_memory, 1, {{-1, 33}}, {overview_hundred_heap_bytes, 128}},
    {overview_hundred_calls_set_field, 3, {{overview_hundred_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_heap_bytes, 128}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_first_field, 1, {{overview_hundred_bag_bytes, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_sent, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_new_memory, 1, {{-1, 33}}, {overview_hundred_heap_bytes, 0}},
    {overview_hundred_calls_set_field, 3, {{overview_hundred_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_heap_bytes, 0}}, {-1, 0}},
    {overview_hundred_calls_new_memory, 1, {{-1, 33}}, {overview_hundred_heap_bytes, 128}},
    {overview_hundred_calls_set_field, 3, {{overview_hundred_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_heap_bytes, 128}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_first_field, 1, {{overview_hundred_bag_bytes, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_sent, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_new_memory, 1, {{-1, 33}}, {overview_hundred_heap_bytes, 0}},
    {overview_hundred_calls_set_field, 3, {{overview_hundred_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_heap_bytes, 0}}, {-1, 0}},
    {overview_hundred_calls_new_memory, 1, {{-1, 33}}, {overview_hundred_heap_bytes, 128}},
    {overview_hundred_calls_set_field, 3, {{overview_hundred_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_heap_bytes, 128}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_read_text, 3, {{overview_hundred_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {overview_hundred_calls_first_field, 1, {{overview_hundred_bag_bytes, 0}}, {-1, 0}},
    {overview_hundred_calls_free_memory, 1, {{overview_hundred_sent, 0}}, {-1, 0}},
};
// End of reference cases vgrxsszvmg.

// Reference cases, generated: set zxjxhrmrmk, 9 cases. Do not edit by hand.
enum SentFieldsBuffer : int8_t { sent_fields_console_bytes, sent_fields_needed_bytes, sent_fields_dialog_bytes, sent_fields_list_bytes, sent_fields_territories, sent_fields_names, sent_fields_sent, sent_fields_field_name, sent_fields_heap_bytes, sent_fields_page_bytes, sent_fields_bag_bytes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SentFieldsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SentFieldsCase {
    const char* name{};
    uint32_t command{};
    SentFieldsRef bag{};
    int32_t console_bytes_selected{};
    SentFieldsRef console_bytes_dialog{};
    SentFieldsRef console_bytes_needed{};
    SentFieldsRef console_bytes_needed_end{};
    SentFieldsRef console_bytes_needed_room{};
    SentFieldsRef dialog_bytes_fields{};
    SentFieldsRef list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    SentFieldsRef console{};
    SentFieldsRef list_first{};
    SentFieldsRef list_end{};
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
inline constexpr SentFieldsCase sent_fields_cases[] = {
    {"a number", 0u, {sent_fields_bag_bytes, 0}, 5, {sent_fields_dialog_bytes, 0}, {sent_fields_needed_bytes, 0}, {sent_fields_needed_bytes, 0}, {-1, 939534848}, {sent_fields_page_bytes, 0}, {sent_fields_territories, 0}, 1u, 0u, {sent_fields_console_bytes, 0}, {sent_fields_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 0, 1, 0, 18},
    {"a number below 0", 0u, {sent_fields_bag_bytes, 0}, 5, {sent_fields_dialog_bytes, 0}, {sent_fields_needed_bytes, 0}, {sent_fields_needed_bytes, 0}, {-1, 939534848}, {sent_fields_page_bytes, 0}, {sent_fields_territories, 0}, 1u, 0u, {sent_fields_console_bytes, 0}, {sent_fields_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 1, 2, 18, 18},
    {"the least number", 0u, {sent_fields_bag_bytes, 0}, 5, {sent_fields_dialog_bytes, 0}, {sent_fields_needed_bytes, 0}, {sent_fields_needed_bytes, 0}, {-1, 939534848}, {sent_fields_page_bytes, 0}, {sent_fields_territories, 0}, 1u, 0u, {sent_fields_console_bytes, 0}, {sent_fields_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 3, 11, 36, 18},
    {"a count", 0u, {sent_fields_bag_bytes, 0}, 5, {sent_fields_dialog_bytes, 0}, {sent_fields_needed_bytes, 0}, {sent_fields_needed_bytes, 0}, {-1, 939534848}, {sent_fields_page_bytes, 0}, {sent_fields_territories, 0}, 1u, 0u, {sent_fields_console_bytes, 0}, {sent_fields_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 14, 1, 54, 18},
    {"a large count", 0u, {sent_fields_bag_bytes, 0}, 5, {sent_fields_dialog_bytes, 0}, {sent_fields_needed_bytes, 0}, {sent_fields_needed_bytes, 0}, {-1, 939534848}, {sent_fields_page_bytes, 0}, {sent_fields_territories, 0}, 1u, 0u, {sent_fields_console_bytes, 0}, {sent_fields_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 15, 2, 72, 18},
    {"a text", 0u, {sent_fields_bag_bytes, 0}, 5, {sent_fields_dialog_bytes, 0}, {sent_fields_needed_bytes, 0}, {sent_fields_needed_bytes, 0}, {-1, 939534848}, {sent_fields_page_bytes, 0}, {sent_fields_territories, 0}, 1u, 0u, {sent_fields_console_bytes, 0}, {sent_fields_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 17, 17, 90, 19},
    {"an empty text", 0u, {sent_fields_bag_bytes, 0}, 5, {sent_fields_dialog_bytes, 0}, {sent_fields_needed_bytes, 0}, {sent_fields_needed_bytes, 0}, {-1, 939534848}, {sent_fields_page_bytes, 0}, {sent_fields_territories, 0}, 1u, 0u, {sent_fields_console_bytes, 0}, {sent_fields_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 34, 0, 109, 17},
    {"another type", 0u, {sent_fields_bag_bytes, 0}, 5, {sent_fields_dialog_bytes, 0}, {sent_fields_needed_bytes, 0}, {sent_fields_needed_bytes, 0}, {-1, 939534848}, {sent_fields_page_bytes, 0}, {sent_fields_territories, 0}, 1u, 0u, {sent_fields_console_bytes, 0}, {sent_fields_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 34, 0, 126, 14},
    {"no page open", 0u, {sent_fields_bag_bytes, 0}, 5, {-1, 0}, {sent_fields_needed_bytes, 0}, {sent_fields_needed_bytes, 0}, {-1, 939534848}, {sent_fields_page_bytes, 0}, {sent_fields_territories, 0}, 1u, 0u, {sent_fields_console_bytes, 0}, {sent_fields_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 34, 0, 140, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SentFieldsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SentFieldsChange sent_fields_changes[] = {
    {sent_fields_heap_bytes, 129, 0x37},
    {sent_fields_heap_bytes, 129, 0x2d},
    {sent_fields_heap_bytes, 130, 0x34},
    {sent_fields_heap_bytes, 129, 0x2d},
    {sent_fields_heap_bytes, 130, 0x32},
    {sent_fields_heap_bytes, 131, 0x31},
    {sent_fields_heap_bytes, 132, 0x34},
    {sent_fields_heap_bytes, 133, 0x37},
    {sent_fields_heap_bytes, 134, 0x34},
    {sent_fields_heap_bytes, 135, 0x38},
    {sent_fields_heap_bytes, 136, 0x33},
    {sent_fields_heap_bytes, 137, 0x36},
    {sent_fields_heap_bytes, 138, 0x34},
    {sent_fields_heap_bytes, 139, 0x38},
    {sent_fields_heap_bytes, 129, 0x39},
    {sent_fields_heap_bytes, 129, 0x2d},
    {sent_fields_heap_bytes, 130, 0x31},
    {sent_fields_heap_bytes, 129, 0x53},
    {sent_fields_heap_bytes, 130, 0x69},
    {sent_fields_heap_bytes, 131, 0x65},
    {sent_fields_heap_bytes, 132, 0x67},
    {sent_fields_heap_bytes, 133, 0x65},
    {sent_fields_heap_bytes, 134, 0x2c},
    {sent_fields_heap_bytes, 135, 0x20},
    {sent_fields_heap_bytes, 136, 0x6f},
    {sent_fields_heap_bytes, 137, 0x66},
    {sent_fields_heap_bytes, 138, 0x20},
    {sent_fields_heap_bytes, 139, 0x20},
    {sent_fields_heap_bytes, 140, 0x41},
    {sent_fields_heap_bytes, 141, 0x6c},
    {sent_fields_heap_bytes, 142, 0x74},
    {sent_fields_heap_bytes, 143, 0x75},
    {sent_fields_heap_bytes, 144, 0x73},
    {sent_fields_heap_bytes, 145, 0x20},
};
enum SentFieldsCalled : uint8_t { sent_fields_calls_read_number, sent_fields_calls_read_text, sent_fields_calls_set_field, sent_fields_calls_first_field, sent_fields_calls_next_field, sent_fields_calls_field_type, sent_fields_calls_field_key, sent_fields_calls_field_int, sent_fields_calls_field_uint, sent_fields_calls_field_text, sent_fields_calls_lay_out, sent_fields_calls_free_memory, sent_fields_calls_new_memory };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SentFieldsCall {
    SentFieldsCalled called{};
    uint8_t argument_count{};
    SentFieldsRef arguments[3]{};
    SentFieldsRef result{};
};
inline constexpr SentFieldsCall sent_fields_calls[] = {
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 467}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 483}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_first_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 0}},
    {sent_fields_calls_field_key, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_field_type, 1, {{-1, 1}}, {-1, 1}},
    {sent_fields_calls_field_int, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 128}},
    {sent_fields_calls_set_field, 3, {{sent_fields_page_bytes, 0}, {sent_fields_field_name, 1}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_heap_bytes, 128}}, {-1, 0}},
    {sent_fields_calls_next_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_field_name, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 467}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 483}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_first_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 0}},
    {sent_fields_calls_field_key, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_field_type, 1, {{-1, 1}}, {-1, 1}},
    {sent_fields_calls_field_int, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 128}},
    {sent_fields_calls_set_field, 3, {{sent_fields_page_bytes, 0}, {sent_fields_field_name, 1}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_heap_bytes, 128}}, {-1, 0}},
    {sent_fields_calls_next_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_field_name, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 467}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 483}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_first_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 0}},
    {sent_fields_calls_field_key, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_field_type, 1, {{-1, 1}}, {-1, 1}},
    {sent_fields_calls_field_int, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 128}},
    {sent_fields_calls_set_field, 3, {{sent_fields_page_bytes, 0}, {sent_fields_field_name, 1}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_heap_bytes, 128}}, {-1, 0}},
    {sent_fields_calls_next_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_field_name, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 467}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 483}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_first_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 0}},
    {sent_fields_calls_field_key, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_field_type, 1, {{-1, 1}}, {-1, 2}},
    {sent_fields_calls_field_uint, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 128}},
    {sent_fields_calls_set_field, 3, {{sent_fields_page_bytes, 0}, {sent_fields_field_name, 1}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_heap_bytes, 128}}, {-1, 0}},
    {sent_fields_calls_next_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_field_name, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 467}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 483}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_first_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 0}},
    {sent_fields_calls_field_key, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_field_type, 1, {{-1, 1}}, {-1, 2}},
    {sent_fields_calls_field_uint, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 128}},
    {sent_fields_calls_set_field, 3, {{sent_fields_page_bytes, 0}, {sent_fields_field_name, 1}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_heap_bytes, 128}}, {-1, 0}},
    {sent_fields_calls_next_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_field_name, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 467}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 483}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_first_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 0}},
    {sent_fields_calls_field_key, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_field_type, 1, {{-1, 1}}, {-1, 3}},
    {sent_fields_calls_field_text, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 128}},
    {sent_fields_calls_set_field, 3, {{sent_fields_page_bytes, 0}, {sent_fields_field_name, 1}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_heap_bytes, 128}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_sent, 0}}, {-1, 0}},
    {sent_fields_calls_next_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_field_name, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 467}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 483}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_first_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 0}},
    {sent_fields_calls_field_key, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_field_type, 1, {{-1, 1}}, {-1, 3}},
    {sent_fields_calls_field_text, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_set_field, 3, {{sent_fields_page_bytes, 0}, {sent_fields_field_name, 1}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_sent, 0}}, {-1, 0}},
    {sent_fields_calls_next_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_field_name, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 467}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 483}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_first_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 1}},
    {sent_fields_calls_new_memory, 1, {{-1, 33}}, {sent_fields_heap_bytes, 0}},
    {sent_fields_calls_field_key, 2, {{-1, 1}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_field_type, 1, {{-1, 1}}, {-1, 4}},
    {sent_fields_calls_next_field, 1, {{sent_fields_bag_bytes, 0}}, {-1, 0}},
    {sent_fields_calls_free_memory, 1, {{sent_fields_field_name, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_number, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 467}}, {-1, 0}},
    {sent_fields_calls_read_text, 3, {{sent_fields_bag_bytes, 0}, {-3, 0}, {sent_fields_territories, 483}}, {-1, 0}},
};
// End of reference cases zxjxhrmrmk.

// Reference cases, generated: set wptkmmnkkp, 5 cases. Do not edit by hand.
enum HistoryPageBuffer : int8_t { history_page_console_bytes, history_page_needed_bytes, history_page_dialog_bytes, history_page_list_bytes, history_page_territories, history_page_names, history_page_sent, history_page_field_name, history_page_heap_bytes, history_page_page_bytes, history_page_bag_bytes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HistoryPageRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HistoryPageCase {
    const char* name{};
    uint32_t command{};
    HistoryPageRef bag{};
    int32_t console_bytes_selected{};
    HistoryPageRef console_bytes_dialog{};
    HistoryPageRef console_bytes_needed{};
    HistoryPageRef console_bytes_needed_end{};
    HistoryPageRef console_bytes_needed_room{};
    HistoryPageRef dialog_bytes_fields{};
    HistoryPageRef list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    HistoryPageRef console{};
    HistoryPageRef list_first{};
    HistoryPageRef list_end{};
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
inline constexpr HistoryPageCase history_page_cases[] = {
    {"side 0", 0u, {history_page_bag_bytes, 0}, 5, {history_page_dialog_bytes, 0}, {history_page_needed_bytes, 0}, {history_page_needed_bytes, 0}, {-1, 939534848}, {history_page_page_bytes, 0}, {history_page_territories, 0}, 0u, 0u, {history_page_console_bytes, 0}, {history_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 0, 0, 0, 1},
    {"side 1", 0u, {history_page_bag_bytes, 0}, 5, {history_page_dialog_bytes, 0}, {history_page_needed_bytes, 0}, {history_page_needed_bytes, 0}, {-1, 939534848}, {history_page_page_bytes, 0}, {history_page_territories, 0}, 1u, 0u, {history_page_console_bytes, 0}, {history_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 0, 21, 1, 21},
    {"side 2", 0u, {history_page_bag_bytes, 0}, 5, {history_page_dialog_bytes, 0}, {history_page_needed_bytes, 0}, {history_page_needed_bytes, 0}, {-1, 939534848}, {history_page_page_bytes, 0}, {history_page_territories, 0}, 2u, 0u, {history_page_console_bytes, 0}, {history_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 21, 24, 22, 21},
    {"side 3", 0u, {history_page_bag_bytes, 0}, 5, {history_page_dialog_bytes, 0}, {history_page_needed_bytes, 0}, {history_page_needed_bytes, 0}, {-1, 939534848}, {history_page_page_bytes, 0}, {history_page_territories, 0}, 3u, 0u, {history_page_console_bytes, 0}, {history_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 45, 0, 43, 12},
    {"side -1", 0u, {history_page_bag_bytes, 0}, 5, {history_page_dialog_bytes, 0}, {history_page_needed_bytes, 0}, {history_page_needed_bytes, 0}, {-1, 939534848}, {history_page_page_bytes, 0}, {history_page_territories, 0}, 4294967295u, 0u, {history_page_console_bytes, 0}, {history_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 45, 0, 55, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HistoryPageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HistoryPageChange history_page_changes[] = {
    {history_page_heap_bytes, 1, 0x2c},
    {history_page_heap_bytes, 2, 0x20},
    {history_page_heap_bytes, 3, 0x48},
    {history_page_heap_bytes, 4, 0x6f},
    {history_page_heap_bytes, 5, 0x6e},
    {history_page_heap_bytes, 6, 0x6f},
    {history_page_heap_bytes, 7, 0x72},
    {history_page_heap_bytes, 129, 0x2c},
    {history_page_heap_bytes, 130, 0x20},
    {history_page_heap_bytes, 131, 0x48},
    {history_page_heap_bytes, 132, 0x6f},
    {history_page_heap_bytes, 133, 0x6e},
    {history_page_heap_bytes, 134, 0x6f},
    {history_page_heap_bytes, 135, 0x72},
    {history_page_heap_bytes, 257, 0x2c},
    {history_page_heap_bytes, 258, 0x20},
    {history_page_heap_bytes, 259, 0x48},
    {history_page_heap_bytes, 260, 0x6f},
    {history_page_heap_bytes, 261, 0x6e},
    {history_page_heap_bytes, 262, 0x6f},
    {history_page_heap_bytes, 263, 0x72},
    {history_page_heap_bytes, 1, 0x2c},
    {history_page_heap_bytes, 2, 0x20},
    {history_page_heap_bytes, 3, 0x54},
    {history_page_heap_bytes, 4, 0x65},
    {history_page_heap_bytes, 5, 0x72},
    {history_page_heap_bytes, 6, 0x72},
    {history_page_heap_bytes, 7, 0x6f},
    {history_page_heap_bytes, 8, 0x72},
    {history_page_heap_bytes, 129, 0x2c},
    {history_page_heap_bytes, 130, 0x20},
    {history_page_heap_bytes, 131, 0x54},
    {history_page_heap_bytes, 132, 0x65},
    {history_page_heap_bytes, 133, 0x72},
    {history_page_heap_bytes, 134, 0x72},
    {history_page_heap_bytes, 135, 0x6f},
    {history_page_heap_bytes, 136, 0x72},
    {history_page_heap_bytes, 257, 0x2c},
    {history_page_heap_bytes, 258, 0x20},
    {history_page_heap_bytes, 259, 0x54},
    {history_page_heap_bytes, 260, 0x65},
    {history_page_heap_bytes, 261, 0x72},
    {history_page_heap_bytes, 262, 0x72},
    {history_page_heap_bytes, 263, 0x6f},
    {history_page_heap_bytes, 264, 0x72},
};
enum HistoryPageCalled : uint8_t { history_page_calls_read_number, history_page_calls_read_text, history_page_calls_set_field, history_page_calls_first_field, history_page_calls_next_field, history_page_calls_field_type, history_page_calls_field_key, history_page_calls_field_int, history_page_calls_field_uint, history_page_calls_field_text, history_page_calls_lay_out, history_page_calls_free_memory, history_page_calls_new_memory };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HistoryPageCall {
    HistoryPageCalled called{};
    uint8_t argument_count{};
    HistoryPageRef arguments[3]{};
    HistoryPageRef result{};
};
inline constexpr HistoryPageCall history_page_calls[] = {
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 106}}, {-1, 0}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 122}}, {-1, 0}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 138}}, {-1, 0}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_new_memory, 1, {{-1, 33}}, {history_page_heap_bytes, 0}},
    {history_page_calls_set_field, 3, {{history_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {history_page_calls_free_memory, 1, {{history_page_heap_bytes, 0}}, {-1, 0}},
    {history_page_calls_new_memory, 1, {{-1, 33}}, {history_page_heap_bytes, 128}},
    {history_page_calls_set_field, 3, {{history_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {history_page_calls_free_memory, 1, {{history_page_heap_bytes, 128}}, {-1, 0}},
    {history_page_calls_new_memory, 1, {{-1, 33}}, {history_page_heap_bytes, 256}},
    {history_page_calls_set_field, 3, {{history_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {history_page_calls_free_memory, 1, {{history_page_heap_bytes, 256}}, {-1, 0}},
    {history_page_calls_first_field, 1, {{history_page_bag_bytes, 0}}, {-1, 0}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 106}}, {-1, 0}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 122}}, {-1, 0}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 138}}, {-1, 0}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_new_memory, 1, {{-1, 33}}, {history_page_heap_bytes, 0}},
    {history_page_calls_set_field, 3, {{history_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {history_page_calls_free_memory, 1, {{history_page_heap_bytes, 0}}, {-1, 0}},
    {history_page_calls_new_memory, 1, {{-1, 33}}, {history_page_heap_bytes, 128}},
    {history_page_calls_set_field, 3, {{history_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {history_page_calls_free_memory, 1, {{history_page_heap_bytes, 128}}, {-1, 0}},
    {history_page_calls_new_memory, 1, {{-1, 33}}, {history_page_heap_bytes, 256}},
    {history_page_calls_set_field, 3, {{history_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {history_page_calls_free_memory, 1, {{history_page_heap_bytes, 256}}, {-1, 0}},
    {history_page_calls_first_field, 1, {{history_page_bag_bytes, 0}}, {-1, 0}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 106}}, {-1, 0}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 122}}, {-1, 0}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 138}}, {-1, 0}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_first_field, 1, {{history_page_bag_bytes, 0}}, {-1, 0}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 106}}, {-1, 0}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 122}}, {-1, 0}},
    {history_page_calls_read_text, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {history_page_territories, 138}}, {-1, 0}},
    {history_page_calls_read_number, 3, {{history_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {history_page_calls_first_field, 1, {{history_page_bag_bytes, 0}}, {-1, 0}},
};
// End of reference cases wptkmmnkkp.

// Reference cases, generated: set kpszrqyqsq, 8 cases. Do not edit by hand.
enum MapPageBuffer : int8_t { map_page_console_bytes, map_page_needed_bytes, map_page_dialog_bytes, map_page_list_bytes, map_page_territories, map_page_names, map_page_sent, map_page_field_name, map_page_heap_bytes, map_page_page_bytes, map_page_bag_bytes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapPageRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapPageCase {
    const char* name{};
    uint32_t command{};
    MapPageRef bag{};
    int32_t console_bytes_selected{};
    MapPageRef console_bytes_dialog{};
    MapPageRef console_bytes_needed{};
    MapPageRef console_bytes_needed_end{};
    MapPageRef console_bytes_needed_room{};
    MapPageRef dialog_bytes_fields{};
    MapPageRef list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    MapPageRef territories_t0_map_text{};
    uint32_t territories_t0_map_length{};
    MapPageRef console{};
    MapPageRef list_first{};
    MapPageRef list_end{};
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
inline constexpr MapPageCase map_page_cases[] = {
    {"owner 0", 0u, {map_page_bag_bytes, 0}, 5, {map_page_dialog_bytes, 0}, {map_page_needed_bytes, 0}, {map_page_needed_bytes, 0}, {-1, 939534848}, {map_page_page_bytes, 0}, {map_page_territories, 0}, 1u, 0u, {-1, 0}, 0u, {map_page_console_bytes, 0}, {map_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 0, 9, 0, 13},
    {"owner 1", 0u, {map_page_bag_bytes, 0}, 5, {map_page_dialog_bytes, 0}, {map_page_needed_bytes, 0}, {map_page_needed_bytes, 0}, {-1, 939534848}, {map_page_page_bytes, 0}, {map_page_territories, 0}, 1u, 1u, {-1, 0}, 0u, {map_page_console_bytes, 0}, {map_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 9, 14, 13, 13},
    {"owner 2", 0u, {map_page_bag_bytes, 0}, 5, {map_page_dialog_bytes, 0}, {map_page_needed_bytes, 0}, {map_page_needed_bytes, 0}, {-1, 939534848}, {map_page_page_bytes, 0}, {map_page_territories, 0}, 1u, 2u, {-1, 0}, 0u, {map_page_console_bytes, 0}, {map_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 23, 0, 26, 13},
    {"owner 3", 0u, {map_page_bag_bytes, 0}, 5, {map_page_dialog_bytes, 0}, {map_page_needed_bytes, 0}, {map_page_needed_bytes, 0}, {-1, 939534848}, {map_page_page_bytes, 0}, {map_page_territories, 0}, 1u, 3u, {-1, 0}, 0u, {map_page_console_bytes, 0}, {map_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 23, 9, 39, 13},
    {"the rules on", 0u, {map_page_bag_bytes, 0}, 5, {map_page_dialog_bytes, 0}, {map_page_needed_bytes, 0}, {map_page_needed_bytes, 0}, {-1, 939534848}, {map_page_page_bytes, 0}, {map_page_territories, 0}, 1u, 0u, {-1, 0}, 0u, {map_page_console_bytes, 0}, {map_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 32, 15, 52, 22},
    {"the rules by another number", 0u, {map_page_bag_bytes, 0}, 5, {map_page_dialog_bytes, 0}, {map_page_needed_bytes, 0}, {map_page_needed_bytes, 0}, {-1, 939534848}, {map_page_page_bytes, 0}, {map_page_territories, 0}, 7u, 0u, {-1, 0}, 0u, {map_page_console_bytes, 0}, {map_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 47, 15, 74, 22},
    {"the map's name", 0u, {map_page_bag_bytes, 0}, 5, {map_page_dialog_bytes, 0}, {map_page_needed_bytes, 0}, {map_page_needed_bytes, 0}, {-1, 939534848}, {map_page_page_bytes, 0}, {map_page_territories, 0}, 1u, 1u, {-1, 0}, 0u, {map_page_console_bytes, 0}, {map_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 62, 28, 96, 17},
    {"an empty name", 0u, {map_page_bag_bytes, 0}, 5, {map_page_dialog_bytes, 0}, {map_page_needed_bytes, 0}, {map_page_needed_bytes, 0}, {-1, 939534848}, {map_page_page_bytes, 0}, {map_page_territories, 0}, 1u, 1u, {-1, 0}, 0u, {map_page_console_bytes, 0}, {map_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 90, 16, 113, 16},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapPageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MapPageChange map_page_changes[] = {
    {map_page_heap_bytes, 1, 0x43},
    {map_page_heap_bytes, 2, 0x6f},
    {map_page_heap_bytes, 3, 0x6e},
    {map_page_heap_bytes, 4, 0x74},
    {map_page_heap_bytes, 5, 0x65},
    {map_page_heap_bytes, 6, 0x73},
    {map_page_heap_bytes, 7, 0x74},
    {map_page_heap_bytes, 8, 0x65},
    {map_page_heap_bytes, 9, 0x64},
    {map_page_heap_bytes, 1, 0x4f},
    {map_page_heap_bytes, 2, 0x72},
    {map_page_heap_bytes, 3, 0x64},
    {map_page_heap_bytes, 4, 0x65},
    {map_page_heap_bytes, 5, 0x72},
    {map_page_heap_bytes, 6, 0x20},
    {map_page_heap_bytes, 7, 0x6f},
    {map_page_heap_bytes, 8, 0x66},
    {map_page_heap_bytes, 9, 0x20},
    {map_page_heap_bytes, 10, 0x48},
    {map_page_heap_bytes, 11, 0x6f},
    {map_page_heap_bytes, 12, 0x6e},
    {map_page_heap_bytes, 13, 0x6f},
    {map_page_heap_bytes, 14, 0x72},
    {map_page_heap_bytes, 1, 0x43},
    {map_page_heap_bytes, 2, 0x6f},
    {map_page_heap_bytes, 3, 0x6e},
    {map_page_heap_bytes, 4, 0x74},
    {map_page_heap_bytes, 5, 0x65},
    {map_page_heap_bytes, 6, 0x73},
    {map_page_heap_bytes, 7, 0x74},
    {map_page_heap_bytes, 8, 0x65},
    {map_page_heap_bytes, 9, 0x64},
    {map_page_heap_bytes, 1, 0x43},
    {map_page_heap_bytes, 2, 0x6f},
    {map_page_heap_bytes, 3, 0x6e},
    {map_page_heap_bytes, 4, 0x74},
    {map_page_heap_bytes, 5, 0x65},
    {map_page_heap_bytes, 6, 0x73},
    {map_page_heap_bytes, 7, 0x74},
    {map_page_heap_bytes, 8, 0x65},
    {map_page_heap_bytes, 9, 0x64},
    {map_page_heap_bytes, 129, 0x4f},
    {map_page_heap_bytes, 130, 0x6e},
    {map_page_heap_bytes, 257, 0x4f},
    {map_page_heap_bytes, 258, 0x6e},
    {map_page_heap_bytes, 385, 0x4f},
    {map_page_heap_bytes, 386, 0x6e},
    {map_page_heap_bytes, 1, 0x43},
    {map_page_heap_bytes, 2, 0x6f},
    {map_page_heap_bytes, 3, 0x6e},
    {map_page_heap_bytes, 4, 0x74},
    {map_page_heap_bytes, 5, 0x65},
    {map_page_heap_bytes, 6, 0x73},
    {map_page_heap_bytes, 7, 0x74},
    {map_page_heap_bytes, 8, 0x65},
    {map_page_heap_bytes, 9, 0x64},
    {map_page_heap_bytes, 129, 0x4f},
    {map_page_heap_bytes, 130, 0x6e},
    {map_page_heap_bytes, 257, 0x4f},
    {map_page_heap_bytes, 258, 0x6e},
    {map_page_heap_bytes, 385, 0x4f},
    {map_page_heap_bytes, 386, 0x6e},
    {map_page_heap_bytes, 1, 0x4f},
    {map_page_heap_bytes, 2, 0x72},
    {map_page_heap_bytes, 3, 0x64},
    {map_page_heap_bytes, 4, 0x65},
    {map_page_heap_bytes, 5, 0x72},
    {map_page_heap_bytes, 6, 0x20},
    {map_page_heap_bytes, 7, 0x6f},
    {map_page_heap_bytes, 8, 0x66},
    {map_page_heap_bytes, 9, 0x20},
    {map_page_heap_bytes, 10, 0x48},
    {map_page_heap_bytes, 11, 0x6f},
    {map_page_heap_bytes, 12, 0x6e},
    {map_page_heap_bytes, 13, 0x6f},
    {map_page_heap_bytes, 14, 0x72},
    {map_page_heap_bytes, 129, 0x22},
    {map_page_heap_bytes, 130, 0x53},
    {map_page_heap_bytes, 131, 0x75},
    {map_page_heap_bytes, 132, 0x74},
    {map_page_heap_bytes, 133, 0x65},
    {map_page_heap_bytes, 134, 0x6b},
    {map_page_heap_bytes, 135, 0x27},
    {map_page_heap_bytes, 136, 0x73},
    {map_page_heap_bytes, 137, 0x20},
    {map_page_heap_bytes, 138, 0x47},
    {map_page_heap_bytes, 139, 0x61},
    {map_page_heap_bytes, 140, 0x74},
    {map_page_heap_bytes, 141, 0x65},
    {map_page_heap_bytes, 142, 0x22},
    {map_page_heap_bytes, 1, 0x4f},
    {map_page_heap_bytes, 2, 0x72},
    {map_page_heap_bytes, 3, 0x64},
    {map_page_heap_bytes, 4, 0x65},
    {map_page_heap_bytes, 5, 0x72},
    {map_page_heap_bytes, 6, 0x20},
    {map_page_heap_bytes, 7, 0x6f},
    {map_page_heap_bytes, 8, 0x66},
    {map_page_heap_bytes, 9, 0x20},
    {map_page_heap_bytes, 10, 0x48},
    {map_page_heap_bytes, 11, 0x6f},
    {map_page_heap_bytes, 12, 0x6e},
    {map_page_heap_bytes, 13, 0x6f},
    {map_page_heap_bytes, 14, 0x72},
    {map_page_heap_bytes, 129, 0x22},
    {map_page_heap_bytes, 130, 0x22},
};
enum MapPageCalled : uint8_t { map_page_calls_read_number, map_page_calls_read_text, map_page_calls_set_field, map_page_calls_first_field, map_page_calls_next_field, map_page_calls_field_type, map_page_calls_field_key, map_page_calls_field_int, map_page_calls_field_uint, map_page_calls_field_text, map_page_calls_lay_out, map_page_calls_free_memory, map_page_calls_new_memory, map_page_calls_show_map };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MapPageCall {
    MapPageCalled called{};
    uint8_t argument_count{};
    MapPageRef arguments[3]{};
    MapPageRef result{};
};
inline constexpr MapPageCall map_page_calls[] = {
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 499}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 467}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 0}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_first_field, 1, {{map_page_bag_bytes, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_sent, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 499}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 467}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 0}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_first_field, 1, {{map_page_bag_bytes, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_sent, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 499}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 467}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 0}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_first_field, 1, {{map_page_bag_bytes, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_sent, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 499}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 467}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 0}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_first_field, 1, {{map_page_bag_bytes, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_sent, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 499}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 467}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 0}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 128}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 128}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 256}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 256}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 384}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 384}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_first_field, 1, {{map_page_bag_bytes, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_sent, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 499}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 467}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 0}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 128}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 128}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 256}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 256}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 384}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 384}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_first_field, 1, {{map_page_bag_bytes, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_sent, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 499}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 467}}, {-1, 1}},
    {map_page_calls_show_map, 2, {{map_page_sent, 1}, {map_page_bag_bytes, 0}}, {-1, 1}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 0}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 128}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 128}}, {-1, 0}},
    {map_page_calls_first_field, 1, {{map_page_bag_bytes, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_sent, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 499}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {map_page_territories, 467}}, {-1, 1}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 0}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_number, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_read_text, 3, {{map_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {map_page_calls_new_memory, 1, {{-1, 33}}, {map_page_heap_bytes, 128}},
    {map_page_calls_set_field, 3, {{map_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_heap_bytes, 128}}, {-1, 0}},
    {map_page_calls_first_field, 1, {{map_page_bag_bytes, 0}}, {-1, 0}},
    {map_page_calls_free_memory, 1, {{map_page_sent, 0}}, {-1, 0}},
};
// End of reference cases kpszrqyqsq.

// Reference cases, generated: set whjjsknhnr, 3 cases. Do not edit by hand.
enum ReconPageBuffer : int8_t { recon_page_console_bytes, recon_page_needed_bytes, recon_page_dialog_bytes, recon_page_list_bytes, recon_page_territories, recon_page_names, recon_page_sent, recon_page_field_name, recon_page_heap_bytes, recon_page_page_bytes, recon_page_bag_bytes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReconPageRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReconPageCase {
    const char* name{};
    uint32_t command{};
    ReconPageRef bag{};
    int32_t console_bytes_selected{};
    ReconPageRef console_bytes_dialog{};
    ReconPageRef console_bytes_needed{};
    ReconPageRef console_bytes_needed_end{};
    ReconPageRef console_bytes_needed_room{};
    ReconPageRef dialog_bytes_fields{};
    ReconPageRef list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    ReconPageRef console{};
    ReconPageRef list_first{};
    ReconPageRef list_end{};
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
inline constexpr ReconPageCase recon_page_cases[] = {
    {"a house", 0u, {recon_page_bag_bytes, 0}, 5, {recon_page_dialog_bytes, 0}, {recon_page_needed_bytes, 0}, {recon_page_needed_bytes, 0}, {-1, 939534848}, {recon_page_page_bytes, 0}, {recon_page_territories, 0}, 1u, 0u, {recon_page_console_bytes, 0}, {recon_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 0, 78, 0, 49},
    {"two words", 0u, {recon_page_bag_bytes, 0}, 5, {recon_page_dialog_bytes, 0}, {recon_page_needed_bytes, 0}, {recon_page_needed_bytes, 0}, {-1, 939534848}, {recon_page_page_bytes, 0}, {recon_page_territories, 0}, 1u, 0u, {recon_page_console_bytes, 0}, {recon_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 78, 190, 49, 49},
    {"no name", 0u, {recon_page_bag_bytes, 0}, 5, {recon_page_dialog_bytes, 0}, {recon_page_needed_bytes, 0}, {recon_page_needed_bytes, 0}, {-1, 939534848}, {recon_page_page_bytes, 0}, {recon_page_territories, 0}, 1u, 0u, {recon_page_console_bytes, 0}, {recon_page_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 268, 8, 98, 43},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReconPageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReconPageChange recon_page_changes[] = {
    {recon_page_heap_bytes, 1, 0x45},
    {recon_page_heap_bytes, 2, 0x6c},
    {recon_page_heap_bytes, 3, 0x73},
    {recon_page_heap_bytes, 4, 0x69},
    {recon_page_heap_bytes, 5, 0x6e},
    {recon_page_heap_bytes, 129, 0x45},
    {recon_page_heap_bytes, 130, 0x6c},
    {recon_page_heap_bytes, 131, 0x73},
    {recon_page_heap_bytes, 132, 0x69},
    {recon_page_heap_bytes, 133, 0x6e},
    {recon_page_heap_bytes, 257, 0x45},
    {recon_page_heap_bytes, 258, 0x6c},
    {recon_page_heap_bytes, 259, 0x73},
    {recon_page_heap_bytes, 260, 0x69},
    {recon_page_heap_bytes, 261, 0x6e},
    {recon_page_heap_bytes, 385, 0x45},
    {recon_page_heap_bytes, 386, 0x6c},
    {recon_page_heap_bytes, 387, 0x73},
    {recon_page_heap_bytes, 388, 0x69},
    {recon_page_heap_bytes, 389, 0x6e},
    {recon_page_heap_bytes, 513, 0x45},
    {recon_page_heap_bytes, 514, 0x6c},
    {recon_page_heap_bytes, 515, 0x73},
    {recon_page_heap_bytes, 516, 0x69},
    {recon_page_heap_bytes, 517, 0x6e},
    {recon_page_heap_bytes, 641, 0x45},
    {recon_page_heap_bytes, 642, 0x6c},
    {recon_page_heap_bytes, 643, 0x73},
    {recon_page_heap_bytes, 644, 0x69},
    {recon_page_heap_bytes, 645, 0x6e},
    {recon_page_heap_bytes, 769, 0x2c},
    {recon_page_heap_bytes, 770, 0x45},
    {recon_page_heap_bytes, 771, 0x6c},
    {recon_page_heap_bytes, 772, 0x73},
    {recon_page_heap_bytes, 773, 0x69},
    {recon_page_heap_bytes, 774, 0x6e},
    {recon_page_heap_bytes, 897, 0x2c},
    {recon_page_heap_bytes, 898, 0x45},
    {recon_page_heap_bytes, 899, 0x6c},
    {recon_page_heap_bytes, 900, 0x73},
    {recon_page_heap_bytes, 901, 0x69},
    {recon_page_heap_bytes, 902, 0x6e},
    {recon_page_heap_bytes, 1025, 0x2c},
    {recon_page_heap_bytes, 1026, 0x45},
    {recon_page_heap_bytes, 1027, 0x6c},
    {recon_page_heap_bytes, 1028, 0x73},
    {recon_page_heap_bytes, 1029, 0x69},
    {recon_page_heap_bytes, 1030, 0x6e},
    {recon_page_heap_bytes, 1153, 0x2c},
    {recon_page_heap_bytes, 1154, 0x45},
    {recon_page_heap_bytes, 1155, 0x6c},
    {recon_page_heap_bytes, 1156, 0x73},
    {recon_page_heap_bytes, 1157, 0x69},
    {recon_page_heap_bytes, 1158, 0x6e},
    {recon_page_heap_bytes, 1281, 0x2c},
    {recon_page_heap_bytes, 1282, 0x45},
    {recon_page_heap_bytes, 1283, 0x6c},
    {recon_page_heap_bytes, 1284, 0x73},
    {recon_page_heap_bytes, 1285, 0x69},
    {recon_page_heap_bytes, 1286, 0x6e},
    {recon_page_heap_bytes, 1409, 0x2c},
    {recon_page_heap_bytes, 1410, 0x45},
    {recon_page_heap_bytes, 1411, 0x6c},
    {recon_page_heap_bytes, 1412, 0x73},
    {recon_page_heap_bytes, 1413, 0x69},
    {recon_page_heap_bytes, 1414, 0x6e},
    {recon_page_heap_bytes, 1537, 0x2c},
    {recon_page_heap_bytes, 1538, 0x45},
    {recon_page_heap_bytes, 1539, 0x6c},
    {recon_page_heap_bytes, 1540, 0x73},
    {recon_page_heap_bytes, 1541, 0x69},
    {recon_page_heap_bytes, 1542, 0x6e},
    {recon_page_heap_bytes, 1665, 0x2c},
    {recon_page_heap_bytes, 1666, 0x45},
    {recon_page_heap_bytes, 1667, 0x6c},
    {recon_page_heap_bytes, 1668, 0x73},
    {recon_page_heap_bytes, 1669, 0x69},
    {recon_page_heap_bytes, 1670, 0x6e},
    {recon_page_heap_bytes, 1, 0x48},
    {recon_page_heap_bytes, 2, 0x6f},
    {recon_page_heap_bytes, 3, 0x75},
    {recon_page_heap_bytes, 4, 0x73},
    {recon_page_heap_bytes, 5, 0x65},
    {recon_page_heap_bytes, 6, 0x20},
    {recon_page_heap_bytes, 7, 0x6f},
    {recon_page_heap_bytes, 8, 0x66},
    {recon_page_heap_bytes, 9, 0x20},
    {recon_page_heap_bytes, 10, 0x4c},
    {recon_page_heap_bytes, 11, 0x69},
    {recon_page_heap_bytes, 12, 0x68},
    {recon_page_heap_bytes, 13, 0x72},
    {recon_page_heap_bytes, 129, 0x48},
    {recon_page_heap_bytes, 130, 0x6f},
    {recon_page_heap_bytes, 131, 0x75},
    {recon_page_heap_bytes, 132, 0x73},
    {recon_page_heap_bytes, 133, 0x65},
    {recon_page_heap_bytes, 134, 0x20},
    {recon_page_heap_bytes, 135, 0x6f},
    {recon_page_heap_bytes, 136, 0x66},
    {recon_page_heap_bytes, 137, 0x20},
    {recon_page_heap_bytes, 138, 0x4c},
    {recon_page_heap_bytes, 139, 0x69},
    {recon_page_heap_bytes, 140, 0x68},
    {recon_page_heap_bytes, 141, 0x72},
    {recon_page_heap_bytes, 257, 0x48},
    {recon_page_heap_bytes, 258, 0x6f},
    {recon_page_heap_bytes, 259, 0x75},
    {recon_page_heap_bytes, 260, 0x73},
    {recon_page_heap_bytes, 261, 0x65},
    {recon_page_heap_bytes, 262, 0x20},
    {recon_page_heap_bytes, 263, 0x6f},
    {recon_page_heap_bytes, 264, 0x66},
    {recon_page_heap_bytes, 265, 0x20},
    {recon_page_heap_bytes, 266, 0x4c},
    {recon_page_heap_bytes, 267, 0x69},
    {recon_page_heap_bytes, 268, 0x68},
    {recon_page_heap_bytes, 269, 0x72},
    {recon_page_heap_bytes, 385, 0x48},
    {recon_page_heap_bytes, 386, 0x6f},
    {recon_page_heap_bytes, 387, 0x75},
    {recon_page_heap_bytes, 388, 0x73},
    {recon_page_heap_bytes, 389, 0x65},
    {recon_page_heap_bytes, 390, 0x20},
    {recon_page_heap_bytes, 391, 0x6f},
    {recon_page_heap_bytes, 392, 0x66},
    {recon_page_heap_bytes, 393, 0x20},
    {recon_page_heap_bytes, 394, 0x4c},
    {recon_page_heap_bytes, 395, 0x69},
    {recon_page_heap_bytes, 396, 0x68},
    {recon_page_heap_bytes, 397, 0x72},
    {recon_page_heap_bytes, 513, 0x48},
    {recon_page_heap_bytes, 514, 0x6f},
    {recon_page_heap_bytes, 515, 0x75},
    {recon_page_heap_bytes, 516, 0x73},
    {recon_page_heap_bytes, 517, 0x65},
    {recon_page_heap_bytes, 518, 0x20},
    {recon_page_heap_bytes, 519, 0x6f},
    {recon_page_heap_bytes, 520, 0x66},
    {recon_page_heap_bytes, 521, 0x20},
    {recon_page_heap_bytes, 522, 0x4c},
    {recon_page_heap_bytes, 523, 0x69},
    {recon_page_heap_bytes, 524, 0x68},
    {recon_page_heap_bytes, 525, 0x72},
    {recon_page_heap_bytes, 641, 0x48},
    {recon_page_heap_bytes, 642, 0x6f},
    {recon_page_heap_bytes, 643, 0x75},
    {recon_page_heap_bytes, 644, 0x73},
    {recon_page_heap_bytes, 645, 0x65},
    {recon_page_heap_bytes, 646, 0x20},
    {recon_page_heap_bytes, 647, 0x6f},
    {recon_page_heap_bytes, 648, 0x66},
    {recon_page_heap_bytes, 649, 0x20},
    {recon_page_heap_bytes, 650, 0x4c},
    {recon_page_heap_bytes, 651, 0x69},
    {recon_page_heap_bytes, 652, 0x68},
    {recon_page_heap_bytes, 653, 0x72},
    {recon_page_heap_bytes, 769, 0x2c},
    {recon_page_heap_bytes, 770, 0x48},
    {recon_page_heap_bytes, 771, 0x6f},
    {recon_page_heap_bytes, 772, 0x75},
    {recon_page_heap_bytes, 773, 0x73},
    {recon_page_heap_bytes, 774, 0x65},
    {recon_page_heap_bytes, 775, 0x20},
    {recon_page_heap_bytes, 776, 0x6f},
    {recon_page_heap_bytes, 777, 0x66},
    {recon_page_heap_bytes, 778, 0x20},
    {recon_page_heap_bytes, 779, 0x4c},
    {recon_page_heap_bytes, 780, 0x69},
    {recon_page_heap_bytes, 781, 0x68},
    {recon_page_heap_bytes, 782, 0x72},
    {recon_page_heap_bytes, 897, 0x2c},
    {recon_page_heap_bytes, 898, 0x48},
    {recon_page_heap_bytes, 899, 0x6f},
    {recon_page_heap_bytes, 900, 0x75},
    {recon_page_heap_bytes, 901, 0x73},
    {recon_page_heap_bytes, 902, 0x65},
    {recon_page_heap_bytes, 903, 0x20},
    {recon_page_heap_bytes, 904, 0x6f},
    {recon_page_heap_bytes, 905, 0x66},
    {recon_page_heap_bytes, 906, 0x20},
    {recon_page_heap_bytes, 907, 0x4c},
    {recon_page_heap_bytes, 908, 0x69},
    {recon_page_heap_bytes, 909, 0x68},
    {recon_page_heap_bytes, 910, 0x72},
    {recon_page_heap_bytes, 1025, 0x2c},
    {recon_page_heap_bytes, 1026, 0x48},
    {recon_page_heap_bytes, 1027, 0x6f},
    {recon_page_heap_bytes, 1028, 0x75},
    {recon_page_heap_bytes, 1029, 0x73},
    {recon_page_heap_bytes, 1030, 0x65},
    {recon_page_heap_bytes, 1031, 0x20},
    {recon_page_heap_bytes, 1032, 0x6f},
    {recon_page_heap_bytes, 1033, 0x66},
    {recon_page_heap_bytes, 1034, 0x20},
    {recon_page_heap_bytes, 1035, 0x4c},
    {recon_page_heap_bytes, 1036, 0x69},
    {recon_page_heap_bytes, 1037, 0x68},
    {recon_page_heap_bytes, 1038, 0x72},
    {recon_page_heap_bytes, 1153, 0x2c},
    {recon_page_heap_bytes, 1154, 0x48},
    {recon_page_heap_bytes, 1155, 0x6f},
    {recon_page_heap_bytes, 1156, 0x75},
    {recon_page_heap_bytes, 1157, 0x73},
    {recon_page_heap_bytes, 1158, 0x65},
    {recon_page_heap_bytes, 1159, 0x20},
    {recon_page_heap_bytes, 1160, 0x6f},
    {recon_page_heap_bytes, 1161, 0x66},
    {recon_page_heap_bytes, 1162, 0x20},
    {recon_page_heap_bytes, 1163, 0x4c},
    {recon_page_heap_bytes, 1164, 0x69},
    {recon_page_heap_bytes, 1165, 0x68},
    {recon_page_heap_bytes, 1166, 0x72},
    {recon_page_heap_bytes, 1281, 0x2c},
    {recon_page_heap_bytes, 1282, 0x48},
    {recon_page_heap_bytes, 1283, 0x6f},
    {recon_page_heap_bytes, 1284, 0x75},
    {recon_page_heap_bytes, 1285, 0x73},
    {recon_page_heap_bytes, 1286, 0x65},
    {recon_page_heap_bytes, 1287, 0x20},
    {recon_page_heap_bytes, 1288, 0x6f},
    {recon_page_heap_bytes, 1289, 0x66},
    {recon_page_heap_bytes, 1290, 0x20},
    {recon_page_heap_bytes, 1291, 0x4c},
    {recon_page_heap_bytes, 1292, 0x69},
    {recon_page_heap_bytes, 1293, 0x68},
    {recon_page_heap_bytes, 1294, 0x72},
    {recon_page_heap_bytes, 1409, 0x2c},
    {recon_page_heap_bytes, 1410, 0x48},
    {recon_page_heap_bytes, 1411, 0x6f},
    {recon_page_heap_bytes, 1412, 0x75},
    {recon_page_heap_bytes, 1413, 0x73},
    {recon_page_heap_bytes, 1414, 0x65},
    {recon_page_heap_bytes, 1415, 0x20},
    {recon_page_heap_bytes, 1416, 0x6f},
    {recon_page_heap_bytes, 1417, 0x66},
    {recon_page_heap_bytes, 1418, 0x20},
    {recon_page_heap_bytes, 1419, 0x4c},
    {recon_page_heap_bytes, 1420, 0x69},
    {recon_page_heap_bytes, 1421, 0x68},
    {recon_page_heap_bytes, 1422, 0x72},
    {recon_page_heap_bytes, 1537, 0x2c},
    {recon_page_heap_bytes, 1538, 0x48},
    {recon_page_heap_bytes, 1539, 0x6f},
    {recon_page_heap_bytes, 1540, 0x75},
    {recon_page_heap_bytes, 1541, 0x73},
    {recon_page_heap_bytes, 1542, 0x65},
    {recon_page_heap_bytes, 1543, 0x20},
    {recon_page_heap_bytes, 1544, 0x6f},
    {recon_page_heap_bytes, 1545, 0x66},
    {recon_page_heap_bytes, 1546, 0x20},
    {recon_page_heap_bytes, 1547, 0x4c},
    {recon_page_heap_bytes, 1548, 0x69},
    {recon_page_heap_bytes, 1549, 0x68},
    {recon_page_heap_bytes, 1550, 0x72},
    {recon_page_heap_bytes, 1665, 0x2c},
    {recon_page_heap_bytes, 1666, 0x48},
    {recon_page_heap_bytes, 1667, 0x6f},
    {recon_page_heap_bytes, 1668, 0x75},
    {recon_page_heap_bytes, 1669, 0x73},
    {recon_page_heap_bytes, 1670, 0x65},
    {recon_page_heap_bytes, 1671, 0x20},
    {recon_page_heap_bytes, 1672, 0x6f},
    {recon_page_heap_bytes, 1673, 0x66},
    {recon_page_heap_bytes, 1674, 0x20},
    {recon_page_heap_bytes, 1675, 0x4c},
    {recon_page_heap_bytes, 1676, 0x69},
    {recon_page_heap_bytes, 1677, 0x68},
    {recon_page_heap_bytes, 1678, 0x72},
    {recon_page_heap_bytes, 1, 0x2c},
    {recon_page_heap_bytes, 129, 0x2c},
    {recon_page_heap_bytes, 257, 0x2c},
    {recon_page_heap_bytes, 385, 0x2c},
    {recon_page_heap_bytes, 513, 0x2c},
    {recon_page_heap_bytes, 641, 0x2c},
    {recon_page_heap_bytes, 769, 0x2c},
    {recon_page_heap_bytes, 897, 0x2c},
};
enum ReconPageCalled : uint8_t { recon_page_calls_read_number, recon_page_calls_read_text, recon_page_calls_set_field, recon_page_calls_first_field, recon_page_calls_next_field, recon_page_calls_field_type, recon_page_calls_field_key, recon_page_calls_field_int, recon_page_calls_field_uint, recon_page_calls_field_text, recon_page_calls_lay_out, recon_page_calls_free_memory, recon_page_calls_new_memory };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReconPageCall {
    ReconPageCalled called{};
    uint8_t argument_count{};
    ReconPageRef arguments[3]{};
    ReconPageRef result{};
};
inline constexpr ReconPageCall recon_page_calls[] = {
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 128}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 256}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 384}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 512}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 640}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 768}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 896}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 896}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 768}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1024}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1152}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1152}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1024}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1280}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1408}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1408}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1280}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1536}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1664}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1664}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1536}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_first_field, 1, {{recon_page_bag_bytes, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_sent, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 128}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 256}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 384}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 512}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 640}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 768}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 896}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 896}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 768}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1024}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1152}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1152}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1024}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1280}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1408}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1408}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1280}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1536}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 1664}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1664}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 1536}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_first_field, 1, {{recon_page_bag_bytes, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_sent, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_number, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 0}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 128}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 128}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 0}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 256}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 384}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 384}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 256}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 512}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 640}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 640}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 512}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 768}},
    {recon_page_calls_new_memory, 1, {{-1, 33}}, {recon_page_heap_bytes, 896}},
    {recon_page_calls_set_field, 3, {{recon_page_page_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 896}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_heap_bytes, 768}}, {-1, 0}},
    {recon_page_calls_read_text, 3, {{recon_page_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {recon_page_calls_first_field, 1, {{recon_page_bag_bytes, 0}}, {-1, 0}},
    {recon_page_calls_free_memory, 1, {{recon_page_sent, 0}}, {-1, 0}},
};
// End of reference cases whjjsknhnr.

// Reference cases, generated: set hvynzthtvx, 11 cases. Do not edit by hand.
enum MapBriefingBuffer : int8_t { map_briefing_console_bytes, map_briefing_needed_bytes, map_briefing_dialog_bytes, map_briefing_list_bytes, map_briefing_territories, map_briefing_names, map_briefing_sent, map_briefing_field_name, map_briefing_heap_bytes, map_briefing_page_bytes, map_briefing_bag_bytes, map_briefing_map_text, map_briefing_found, map_briefing_found_name, map_briefing_file_bytes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapBriefingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapBriefingCase {
    const char* name{};
    MapBriefingRef map{};
    MapBriefingRef bag{};
    int32_t console_bytes_selected{};
    MapBriefingRef console_bytes_dialog{};
    MapBriefingRef console_bytes_needed{};
    MapBriefingRef console_bytes_needed_end{};
    MapBriefingRef console_bytes_needed_room{};
    MapBriefingRef dialog_bytes_fields{};
    MapBriefingRef list_bytes_refs{};
    uint32_t territories_t0_id{};
    uint32_t territories_t0_owner{};
    MapBriefingRef found_first{};
    MapBriefingRef console{};
    MapBriefingRef list_first{};
    MapBriefingRef list_end{};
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
inline constexpr MapBriefingCase map_briefing_cases[] = {
    {"a loose map", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 0, 28, 0, 8},
    {"a package's first map", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 28, 28, 8, 12},
    {"a package without a map", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 56, 0, 20, 4},
    {"no file", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 56, 0, 24, 2},
    {"lines and spaces at its end", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 56, 10, 26, 8},
    {"spaces at its start", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 66, 14, 34, 8},
    {"a tab at its end", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 80, 12, 42, 8},
    {"only spaces", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 92, 2, 50, 8},
    {"only lines", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 94, 2, 58, 8},
    {"one letter", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 96, 2, 66, 8},
    {"lines inside", {map_briefing_map_text, 0}, {map_briefing_bag_bytes, 0}, 5, {map_briefing_dialog_bytes, 0}, {map_briefing_needed_bytes, 0}, {map_briefing_needed_bytes, 0}, {-1, 939534848}, {map_briefing_page_bytes, 0}, {map_briefing_territories, 0}, 0u, 0u, {map_briefing_found_name, 0}, {map_briefing_console_bytes, 0}, {map_briefing_list_bytes, 0}, {-1, 939535620}, 1u, false, 0, 98, 24, 74, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapBriefingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MapBriefingChange map_briefing_changes[] = {
    {map_briefing_heap_bytes, 1, 0x48},
    {map_briefing_heap_bytes, 2, 0x6f},
    {map_briefing_heap_bytes, 3, 0x6c},
    {map_briefing_heap_bytes, 4, 0x64},
    {map_briefing_heap_bytes, 5, 0x20},
    {map_briefing_heap_bytes, 6, 0x74},
    {map_briefing_heap_bytes, 7, 0x68},
    {map_briefing_heap_bytes, 8, 0x65},
    {map_briefing_heap_bytes, 9, 0x20},
    {map_briefing_heap_bytes, 10, 0x67},
    {map_briefing_heap_bytes, 11, 0x61},
    {map_briefing_heap_bytes, 12, 0x74},
    {map_briefing_heap_bytes, 13, 0x65},
    {map_briefing_heap_bytes, 14, 0x2e},
    {map_briefing_file_bytes, 0, 0x48},
    {map_briefing_file_bytes, 1, 0x6f},
    {map_briefing_file_bytes, 2, 0x6c},
    {map_briefing_file_bytes, 3, 0x64},
    {map_briefing_file_bytes, 4, 0x20},
    {map_briefing_file_bytes, 5, 0x74},
    {map_briefing_file_bytes, 6, 0x68},
    {map_briefing_file_bytes, 7, 0x65},
    {map_briefing_file_bytes, 8, 0x20},
    {map_briefing_file_bytes, 9, 0x67},
    {map_briefing_file_bytes, 10, 0x61},
    {map_briefing_file_bytes, 11, 0x74},
    {map_briefing_file_bytes, 12, 0x65},
    {map_briefing_file_bytes, 13, 0x2e},
    {map_briefing_heap_bytes, 1, 0x48},
    {map_briefing_heap_bytes, 2, 0x6f},
    {map_briefing_heap_bytes, 3, 0x6c},
    {map_briefing_heap_bytes, 4, 0x64},
    {map_briefing_heap_bytes, 5, 0x20},
    {map_briefing_heap_bytes, 6, 0x74},
    {map_briefing_heap_bytes, 7, 0x68},
    {map_briefing_heap_bytes, 8, 0x65},
    {map_briefing_heap_bytes, 9, 0x20},
    {map_briefing_heap_bytes, 10, 0x67},
    {map_briefing_heap_bytes, 11, 0x61},
    {map_briefing_heap_bytes, 12, 0x74},
    {map_briefing_heap_bytes, 13, 0x65},
    {map_briefing_heap_bytes, 14, 0x2e},
    {map_briefing_file_bytes, 0, 0x48},
    {map_briefing_file_bytes, 1, 0x6f},
    {map_briefing_file_bytes, 2, 0x6c},
    {map_briefing_file_bytes, 3, 0x64},
    {map_briefing_file_bytes, 4, 0x20},
    {map_briefing_file_bytes, 5, 0x74},
    {map_briefing_file_bytes, 6, 0x68},
    {map_briefing_file_bytes, 7, 0x65},
    {map_briefing_file_bytes, 8, 0x20},
    {map_briefing_file_bytes, 9, 0x67},
    {map_briefing_file_bytes, 10, 0x61},
    {map_briefing_file_bytes, 11, 0x74},
    {map_briefing_file_bytes, 12, 0x65},
    {map_briefing_file_bytes, 13, 0x2e},
    {map_briefing_heap_bytes, 1, 0x48},
    {map_briefing_heap_bytes, 2, 0x6f},
    {map_briefing_heap_bytes, 3, 0x6c},
    {map_briefing_heap_bytes, 4, 0x64},
    {map_briefing_heap_bytes, 5, 0x2e},
    {map_briefing_file_bytes, 0, 0x48},
    {map_briefing_file_bytes, 1, 0x6f},
    {map_briefing_file_bytes, 2, 0x6c},
    {map_briefing_file_bytes, 3, 0x64},
    {map_briefing_file_bytes, 4, 0x2e},
    {map_briefing_heap_bytes, 1, 0x20},
    {map_briefing_heap_bytes, 2, 0x20},
    {map_briefing_heap_bytes, 3, 0x48},
    {map_briefing_heap_bytes, 4, 0x6f},
    {map_briefing_heap_bytes, 5, 0x6c},
    {map_briefing_heap_bytes, 6, 0x64},
    {map_briefing_heap_bytes, 7, 0x2e},
    {map_briefing_file_bytes, 0, 0x20},
    {map_briefing_file_bytes, 1, 0x20},
    {map_briefing_file_bytes, 2, 0x48},
    {map_briefing_file_bytes, 3, 0x6f},
    {map_briefing_file_bytes, 4, 0x6c},
    {map_briefing_file_bytes, 5, 0x64},
    {map_briefing_file_bytes, 6, 0x2e},
    {map_briefing_heap_bytes, 1, 0x48},
    {map_briefing_heap_bytes, 2, 0x6f},
    {map_briefing_heap_bytes, 3, 0x6c},
    {map_briefing_heap_bytes, 4, 0x64},
    {map_briefing_heap_bytes, 5, 0x2e},
    {map_briefing_heap_bytes, 6, 0x09},
    {map_briefing_file_bytes, 0, 0x48},
    {map_briefing_file_bytes, 1, 0x6f},
    {map_briefing_file_bytes, 2, 0x6c},
    {map_briefing_file_bytes, 3, 0x64},
    {map_briefing_file_bytes, 4, 0x2e},
    {map_briefing_file_bytes, 5, 0x09},
    {map_briefing_heap_bytes, 1, 0x20},
    {map_briefing_file_bytes, 0, 0x20},
    {map_briefing_heap_bytes, 1, 0x0d},
    {map_briefing_file_bytes, 0, 0x0d},
    {map_briefing_heap_bytes, 1, 0x78},
    {map_briefing_file_bytes, 0, 0x78},
    {map_briefing_heap_bytes, 1, 0x4f},
    {map_briefing_heap_bytes, 2, 0x6e},
    {map_briefing_heap_bytes, 3, 0x65},
    {map_briefing_heap_bytes, 4, 0x2e},
    {map_briefing_heap_bytes, 5, 0x0d},
    {map_briefing_heap_bytes, 6, 0x0a},
    {map_briefing_heap_bytes, 7, 0x0d},
    {map_briefing_heap_bytes, 8, 0x0a},
    {map_briefing_heap_bytes, 9, 0x54},
    {map_briefing_heap_bytes, 10, 0x77},
    {map_briefing_heap_bytes, 11, 0x6f},
    {map_briefing_heap_bytes, 12, 0x2e},
    {map_briefing_file_bytes, 0, 0x4f},
    {map_briefing_file_bytes, 1, 0x6e},
    {map_briefing_file_bytes, 2, 0x65},
    {map_briefing_file_bytes, 3, 0x2e},
    {map_briefing_file_bytes, 4, 0x0d},
    {map_briefing_file_bytes, 5, 0x0a},
    {map_briefing_file_bytes, 6, 0x0d},
    {map_briefing_file_bytes, 7, 0x0a},
    {map_briefing_file_bytes, 8, 0x54},
    {map_briefing_file_bytes, 9, 0x77},
    {map_briefing_file_bytes, 10, 0x6f},
    {map_briefing_file_bytes, 11, 0x2e},
};
enum MapBriefingCalled : uint8_t { map_briefing_calls_read_number, map_briefing_calls_read_text, map_briefing_calls_set_field, map_briefing_calls_first_field, map_briefing_calls_next_field, map_briefing_calls_field_type, map_briefing_calls_field_key, map_briefing_calls_field_int, map_briefing_calls_field_uint, map_briefing_calls_field_text, map_briefing_calls_lay_out, map_briefing_calls_free_memory, map_briefing_calls_new_memory, map_briefing_calls_open_package, map_briefing_calls_close_package, map_briefing_calls_list_files, map_briefing_calls_free_name, map_briefing_calls_drop_name, map_briefing_calls_file_size, map_briefing_calls_read_file, map_briefing_calls_new_text, map_briefing_calls_free_text };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MapBriefingCall {
    MapBriefingCalled called{};
    uint8_t argument_count{};
    MapBriefingRef arguments[4]{};
    MapBriefingRef result{};
};
inline constexpr MapBriefingCall map_briefing_calls[] = {
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {map_briefing_calls_file_size, 1, {{-2, 0}}, {-1, 14}},
    {map_briefing_calls_new_text, 2, {{-3, 0}, {-1, 15}}, {map_briefing_file_bytes, 0}},
    {map_briefing_calls_read_file, 4, {{-2, 0}, {map_briefing_file_bytes, 0}, {-1, 0}, {-1, 14}}, {-1, 0}},
    {map_briefing_calls_new_memory, 1, {{-1, 33}}, {map_briefing_heap_bytes, 0}},
    {map_briefing_calls_set_field, 3, {{map_briefing_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_free_text, 1, {{map_briefing_file_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{map_briefing_heap_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {map_briefing_calls_list_files, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_drop_name, 1, {{map_briefing_found, 0}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{map_briefing_found, 0}}, {-1, 0}},
    {map_briefing_calls_file_size, 1, {{-2, 0}}, {-1, 14}},
    {map_briefing_calls_new_text, 2, {{-3, 0}, {-1, 15}}, {map_briefing_file_bytes, 0}},
    {map_briefing_calls_read_file, 4, {{-2, 0}, {map_briefing_file_bytes, 0}, {-1, 0}, {-1, 14}}, {-1, 0}},
    {map_briefing_calls_new_memory, 1, {{-1, 33}}, {map_briefing_heap_bytes, 0}},
    {map_briefing_calls_set_field, 3, {{map_briefing_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_free_text, 1, {{map_briefing_file_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{map_briefing_heap_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_close_package, 1, {{-1, 1}}, {-1, 0}},
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {map_briefing_calls_list_files, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_close_package, 1, {{-1, 1}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{-1, 0}}, {-1, 0}},
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {map_briefing_calls_file_size, 1, {{-2, 0}}, {-1, 0}},
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {map_briefing_calls_file_size, 1, {{-2, 0}}, {-1, 10}},
    {map_briefing_calls_new_text, 2, {{-3, 0}, {-1, 11}}, {map_briefing_file_bytes, 0}},
    {map_briefing_calls_read_file, 4, {{-2, 0}, {map_briefing_file_bytes, 0}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {map_briefing_calls_new_memory, 1, {{-1, 33}}, {map_briefing_heap_bytes, 0}},
    {map_briefing_calls_set_field, 3, {{map_briefing_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_free_text, 1, {{map_briefing_file_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{map_briefing_heap_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {map_briefing_calls_file_size, 1, {{-2, 0}}, {-1, 9}},
    {map_briefing_calls_new_text, 2, {{-3, 0}, {-1, 10}}, {map_briefing_file_bytes, 0}},
    {map_briefing_calls_read_file, 4, {{-2, 0}, {map_briefing_file_bytes, 0}, {-1, 0}, {-1, 9}}, {-1, 0}},
    {map_briefing_calls_new_memory, 1, {{-1, 33}}, {map_briefing_heap_bytes, 0}},
    {map_briefing_calls_set_field, 3, {{map_briefing_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_free_text, 1, {{map_briefing_file_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{map_briefing_heap_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {map_briefing_calls_file_size, 1, {{-2, 0}}, {-1, 6}},
    {map_briefing_calls_new_text, 2, {{-3, 0}, {-1, 7}}, {map_briefing_file_bytes, 0}},
    {map_briefing_calls_read_file, 4, {{-2, 0}, {map_briefing_file_bytes, 0}, {-1, 0}, {-1, 6}}, {-1, 0}},
    {map_briefing_calls_new_memory, 1, {{-1, 33}}, {map_briefing_heap_bytes, 0}},
    {map_briefing_calls_set_field, 3, {{map_briefing_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_free_text, 1, {{map_briefing_file_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{map_briefing_heap_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {map_briefing_calls_file_size, 1, {{-2, 0}}, {-1, 4}},
    {map_briefing_calls_new_text, 2, {{-3, 0}, {-1, 5}}, {map_briefing_file_bytes, 0}},
    {map_briefing_calls_read_file, 4, {{-2, 0}, {map_briefing_file_bytes, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {map_briefing_calls_new_memory, 1, {{-1, 33}}, {map_briefing_heap_bytes, 0}},
    {map_briefing_calls_set_field, 3, {{map_briefing_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_free_text, 1, {{map_briefing_file_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{map_briefing_heap_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {map_briefing_calls_file_size, 1, {{-2, 0}}, {-1, 4}},
    {map_briefing_calls_new_text, 2, {{-3, 0}, {-1, 5}}, {map_briefing_file_bytes, 0}},
    {map_briefing_calls_read_file, 4, {{-2, 0}, {map_briefing_file_bytes, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {map_briefing_calls_new_memory, 1, {{-1, 33}}, {map_briefing_heap_bytes, 0}},
    {map_briefing_calls_set_field, 3, {{map_briefing_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_free_text, 1, {{map_briefing_file_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{map_briefing_heap_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {map_briefing_calls_file_size, 1, {{-2, 0}}, {-1, 1}},
    {map_briefing_calls_new_text, 2, {{-3, 0}, {-1, 2}}, {map_briefing_file_bytes, 0}},
    {map_briefing_calls_read_file, 4, {{-2, 0}, {map_briefing_file_bytes, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {map_briefing_calls_new_memory, 1, {{-1, 33}}, {map_briefing_heap_bytes, 0}},
    {map_briefing_calls_set_field, 3, {{map_briefing_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_free_text, 1, {{map_briefing_file_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{map_briefing_heap_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_open_package, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {map_briefing_calls_file_size, 1, {{-2, 0}}, {-1, 14}},
    {map_briefing_calls_new_text, 2, {{-3, 0}, {-1, 15}}, {map_briefing_file_bytes, 0}},
    {map_briefing_calls_read_file, 4, {{-2, 0}, {map_briefing_file_bytes, 0}, {-1, 0}, {-1, 14}}, {-1, 0}},
    {map_briefing_calls_new_memory, 1, {{-1, 33}}, {map_briefing_heap_bytes, 0}},
    {map_briefing_calls_set_field, 3, {{map_briefing_bag_bytes, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {map_briefing_calls_free_text, 1, {{map_briefing_file_bytes, 0}}, {-1, 0}},
    {map_briefing_calls_free_memory, 1, {{map_briefing_heap_bytes, 0}}, {-1, 0}},
};
// End of reference cases hvynzthtvx.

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

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the original game does with a press on a category of the news and of
// the help: the rows it reads, whether the category opened, and the row it
// then selects.
#pragma once

#include <cstdint>

namespace oa::boneyards::kingdoms_ui_screens_by_nni::by_test {

// clang-format off
// Reference cases, generated: set mgtyspqrkm, 9 cases. Do not edit by hand.
enum CategoryPressBuffer : int8_t { category_press_dialogue, category_press_message, category_press_viewer, category_press_house, category_press_list, category_press_list_methods, category_press_row_methods, category_press_row };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CategoryPressRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CategoryPressCase {
    const char* name{};
    CategoryPressRef self{};
    CategoryPressRef event{};
    CategoryPressRef dialogue_list{};
    CategoryPressRef dialogue_viewer{};
    CategoryPressRef dialogue_house{};
    int32_t dialogue_tab{};
    int32_t message_kind{};
    CategoryPressRef message_control{};
    CategoryPressRef viewer_list{};
    CategoryPressRef list_methods{};
    int32_t list_count{};
    CategoryPressRef row_methods{};
    /// Index into category_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CategoryPressCase category_press_cases[] = {
    {"opens the first", {category_press_dialogue, 0}, {category_press_message, 0}, {category_press_list, 0}, {category_press_viewer, 0}, {category_press_house, 0}, 1, 2, {category_press_list, 0}, {category_press_list, 0}, {category_press_list_methods, 0}, 5, {category_press_row_methods, 0}, 0, 8},
    {"opens the second", {category_press_dialogue, 0}, {category_press_message, 0}, {category_press_list, 0}, {category_press_viewer, 0}, {category_press_house, 0}, 1, 2, {category_press_list, 0}, {category_press_list, 0}, {category_press_list_methods, 0}, 5, {category_press_row_methods, 0}, 8, 8},
    {"opens the last", {category_press_dialogue, 0}, {category_press_message, 0}, {category_press_list, 0}, {category_press_viewer, 0}, {category_press_house, 0}, 1, 2, {category_press_list, 0}, {category_press_list, 0}, {category_press_list_methods, 0}, 5, {category_press_row_methods, 0}, 16, 8},
    {"closes the first of two open", {category_press_dialogue, 0}, {category_press_message, 0}, {category_press_list, 0}, {category_press_viewer, 0}, {category_press_house, 0}, 1, 2, {category_press_list, 0}, {category_press_list, 0}, {category_press_list_methods, 0}, 5, {category_press_row_methods, 0}, 24, 14},
    {"closes the second of two open", {category_press_dialogue, 0}, {category_press_message, 0}, {category_press_list, 0}, {category_press_viewer, 0}, {category_press_house, 0}, 1, 2, {category_press_list, 0}, {category_press_list, 0}, {category_press_list_methods, 0}, 5, {category_press_row_methods, 0}, 38, 12},
    {"closes the first, the only one open", {category_press_dialogue, 0}, {category_press_message, 0}, {category_press_list, 0}, {category_press_viewer, 0}, {category_press_house, 0}, 1, 2, {category_press_list, 0}, {category_press_list, 0}, {category_press_list_methods, 0}, 3, {category_press_row_methods, 0}, 50, 13},
    {"closes the second, the only one open", {category_press_dialogue, 0}, {category_press_message, 0}, {category_press_list, 0}, {category_press_viewer, 0}, {category_press_house, 0}, 1, 2, {category_press_list, 0}, {category_press_list, 0}, {category_press_list_methods, 0}, 3, {category_press_row_methods, 0}, 63, 13},
    {"closes the third, the only one open", {category_press_dialogue, 0}, {category_press_message, 0}, {category_press_list, 0}, {category_press_viewer, 0}, {category_press_house, 0}, 1, 2, {category_press_list, 0}, {category_press_list, 0}, {category_press_list_methods, 0}, 3, {category_press_row_methods, 0}, 76, 17},
    {"closes the fourth, the only one open", {category_press_dialogue, 0}, {category_press_message, 0}, {category_press_list, 0}, {category_press_viewer, 0}, {category_press_house, 0}, 1, 2, {category_press_list, 0}, {category_press_list, 0}, {category_press_list_methods, 0}, 4, {category_press_row_methods, 0}, 93, 19},
};
enum CategoryPressCalled : uint8_t { category_press_calls_chosen_row, category_press_calls_row_at, category_press_calls_mark_rows, category_press_calls_is_category, category_press_calls_toggle, category_press_calls_select_row, category_press_calls_make_rows, category_press_calls_open_page };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CategoryPressCall {
    CategoryPressCalled called{};
    uint8_t argument_count{};
    CategoryPressRef arguments[2]{};
    CategoryPressRef result{};
};
inline constexpr CategoryPressCall category_press_calls[] = {
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 0}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_mark_rows, 2, {{category_press_dialogue, 0}, {category_press_list, 0}}, {-1, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 1}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 0}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_select_row, 2, {{category_press_list, 0}, {-1, 1}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 1}}, {category_press_row, 0}},
    {category_press_calls_mark_rows, 2, {{category_press_dialogue, 0}, {category_press_list, 0}}, {-1, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 1}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 1}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_select_row, 2, {{category_press_list, 0}, {-1, 2}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 2}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 2}}, {category_press_row, 0}},
    {category_press_calls_mark_rows, 2, {{category_press_dialogue, 0}, {category_press_list, 0}}, {-1, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 1}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 2}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_select_row, 2, {{category_press_list, 0}, {-1, 3}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 0}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_mark_rows, 2, {{category_press_dialogue, 0}, {category_press_list, 0}}, {-1, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 0}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 1}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 2}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 0}},
    {category_press_calls_select_row, 2, {{category_press_list, 0}, {-1, 2}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 3}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 3}}, {category_press_row, 0}},
    {category_press_calls_mark_rows, 2, {{category_press_dialogue, 0}, {category_press_list, 0}}, {-1, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 3}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 1}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 0}},
    {category_press_calls_select_row, 2, {{category_press_list, 0}, {-1, 1}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 0}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_mark_rows, 2, {{category_press_dialogue, 0}, {category_press_list, 0}}, {-1, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 0}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 1}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 2}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 1}}, {category_press_row, 0}},
    {category_press_calls_mark_rows, 2, {{category_press_dialogue, 0}, {category_press_list, 0}}, {-1, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 1}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 1}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 2}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 2}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 2}}, {category_press_row, 0}},
    {category_press_calls_mark_rows, 2, {{category_press_dialogue, 0}, {category_press_list, 0}}, {-1, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 2}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 1}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 2}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 0}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_select_row, 2, {{category_press_list, 0}, {-1, 1}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 3}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 3}}, {category_press_row, 0}},
    {category_press_calls_mark_rows, 2, {{category_press_dialogue, 0}, {category_press_list, 0}}, {-1, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 0}},
    {category_press_calls_chosen_row, 1, {{category_press_list, 0}}, {-1, 3}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 1}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 2}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 3}}, {category_press_row, 0}},
    {category_press_calls_is_category, 2, {{category_press_row, 0}, {-3, 0}}, {-1, 1}},
    {category_press_calls_row_at, 2, {{category_press_list, 0}, {-1, 0}}, {category_press_row, 0}},
    {category_press_calls_toggle, 1, {{category_press_row, 0}}, {-1, 0}},
    {category_press_calls_make_rows, 2, {{category_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {category_press_calls_select_row, 2, {{category_press_list, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases mgtyspqrkm.

// Reference cases, generated: set jtvxrwkjqs, 9 cases. Do not edit by hand.
enum HelpPressBuffer : int8_t { help_press_dialogue, help_press_message, help_press_viewer, help_press_house, help_press_list, help_press_list_methods, help_press_row_methods, help_press_row };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HelpPressRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HelpPressCase {
    const char* name{};
    HelpPressRef self{};
    HelpPressRef event{};
    HelpPressRef dialogue_list{};
    HelpPressRef dialogue_viewer{};
    HelpPressRef dialogue_house{};
    int32_t dialogue_tab{};
    int32_t message_kind{};
    HelpPressRef message_control{};
    HelpPressRef viewer_list{};
    HelpPressRef list_methods{};
    int32_t list_count{};
    HelpPressRef row_methods{};
    /// Index into help_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr HelpPressCase help_press_cases[] = {
    {"opens the first", {help_press_dialogue, 0}, {help_press_message, 0}, {help_press_list, 0}, {help_press_viewer, 0}, {help_press_house, 0}, 1, 2, {help_press_list, 0}, {help_press_list, 0}, {help_press_list_methods, 0}, 5, {help_press_row_methods, 0}, 0, 9},
    {"opens the second", {help_press_dialogue, 0}, {help_press_message, 0}, {help_press_list, 0}, {help_press_viewer, 0}, {help_press_house, 0}, 1, 2, {help_press_list, 0}, {help_press_list, 0}, {help_press_list_methods, 0}, 5, {help_press_row_methods, 0}, 9, 9},
    {"opens the last", {help_press_dialogue, 0}, {help_press_message, 0}, {help_press_list, 0}, {help_press_viewer, 0}, {help_press_house, 0}, 1, 2, {help_press_list, 0}, {help_press_list, 0}, {help_press_list_methods, 0}, 5, {help_press_row_methods, 0}, 18, 9},
    {"closes the first of two open", {help_press_dialogue, 0}, {help_press_message, 0}, {help_press_list, 0}, {help_press_viewer, 0}, {help_press_house, 0}, 1, 2, {help_press_list, 0}, {help_press_list, 0}, {help_press_list_methods, 0}, 5, {help_press_row_methods, 0}, 27, 15},
    {"closes the second of two open", {help_press_dialogue, 0}, {help_press_message, 0}, {help_press_list, 0}, {help_press_viewer, 0}, {help_press_house, 0}, 1, 2, {help_press_list, 0}, {help_press_list, 0}, {help_press_list_methods, 0}, 5, {help_press_row_methods, 0}, 42, 13},
    {"closes the first, the only one open", {help_press_dialogue, 0}, {help_press_message, 0}, {help_press_list, 0}, {help_press_viewer, 0}, {help_press_house, 0}, 1, 2, {help_press_list, 0}, {help_press_list, 0}, {help_press_list_methods, 0}, 3, {help_press_row_methods, 0}, 55, 18},
    {"closes the second, the only one open", {help_press_dialogue, 0}, {help_press_message, 0}, {help_press_list, 0}, {help_press_viewer, 0}, {help_press_house, 0}, 1, 2, {help_press_list, 0}, {help_press_list, 0}, {help_press_list_methods, 0}, 3, {help_press_row_methods, 0}, 73, 18},
    {"closes the third, the only one open", {help_press_dialogue, 0}, {help_press_message, 0}, {help_press_list, 0}, {help_press_viewer, 0}, {help_press_house, 0}, 1, 2, {help_press_list, 0}, {help_press_list, 0}, {help_press_list_methods, 0}, 3, {help_press_row_methods, 0}, 91, 18},
    {"closes the fourth, the only one open", {help_press_dialogue, 0}, {help_press_message, 0}, {help_press_list, 0}, {help_press_viewer, 0}, {help_press_house, 0}, 1, 2, {help_press_list, 0}, {help_press_list, 0}, {help_press_list_methods, 0}, 4, {help_press_row_methods, 0}, 109, 20},
};
enum HelpPressCalled : uint8_t { help_press_calls_pressed_control, help_press_calls_chosen_row, help_press_calls_row_at, help_press_calls_mark_rows, help_press_calls_is_category, help_press_calls_toggle, help_press_calls_select_row, help_press_calls_make_rows, help_press_calls_open_page };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HelpPressCall {
    HelpPressCalled called{};
    uint8_t argument_count{};
    HelpPressRef arguments[2]{};
    HelpPressRef result{};
};
inline constexpr HelpPressCall help_press_calls[] = {
    {help_press_calls_pressed_control, 2, {{help_press_list, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 0}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_mark_rows, 2, {{help_press_dialogue, 0}, {help_press_list, 0}}, {-1, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 1}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 0}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_select_row, 2, {{help_press_list, 0}, {-1, 1}}, {-1, 0}},
    {help_press_calls_pressed_control, 2, {{help_press_list, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 1}}, {help_press_row, 0}},
    {help_press_calls_mark_rows, 2, {{help_press_dialogue, 0}, {help_press_list, 0}}, {-1, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 1}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 1}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_select_row, 2, {{help_press_list, 0}, {-1, 2}}, {-1, 0}},
    {help_press_calls_pressed_control, 2, {{help_press_list, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 2}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 2}}, {help_press_row, 0}},
    {help_press_calls_mark_rows, 2, {{help_press_dialogue, 0}, {help_press_list, 0}}, {-1, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 1}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 2}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_select_row, 2, {{help_press_list, 0}, {-1, 3}}, {-1, 0}},
    {help_press_calls_pressed_control, 2, {{help_press_list, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 0}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_mark_rows, 2, {{help_press_dialogue, 0}, {help_press_list, 0}}, {-1, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 0}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 1}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 2}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_select_row, 2, {{help_press_list, 0}, {-1, 2}}, {-1, 0}},
    {help_press_calls_pressed_control, 2, {{help_press_list, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 3}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 3}}, {help_press_row, 0}},
    {help_press_calls_mark_rows, 2, {{help_press_dialogue, 0}, {help_press_list, 0}}, {-1, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 3}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 1}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_select_row, 2, {{help_press_list, 0}, {-1, 1}}, {-1, 0}},
    {help_press_calls_pressed_control, 2, {{help_press_list, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 0}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_mark_rows, 2, {{help_press_dialogue, 0}, {help_press_list, 0}}, {-1, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 0}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 1}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 2}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 0}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_select_row, 2, {{help_press_list, 0}, {-1, 1}}, {-1, 0}},
    {help_press_calls_pressed_control, 2, {{help_press_list, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 1}}, {help_press_row, 0}},
    {help_press_calls_mark_rows, 2, {{help_press_dialogue, 0}, {help_press_list, 0}}, {-1, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 1}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 1}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 2}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 0}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_select_row, 2, {{help_press_list, 0}, {-1, 1}}, {-1, 0}},
    {help_press_calls_pressed_control, 2, {{help_press_list, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 2}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 2}}, {help_press_row, 0}},
    {help_press_calls_mark_rows, 2, {{help_press_dialogue, 0}, {help_press_list, 0}}, {-1, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 2}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 1}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 2}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 0}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_select_row, 2, {{help_press_list, 0}, {-1, 1}}, {-1, 0}},
    {help_press_calls_pressed_control, 2, {{help_press_list, 0}, {-3, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 3}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 3}}, {help_press_row, 0}},
    {help_press_calls_mark_rows, 2, {{help_press_dialogue, 0}, {help_press_list, 0}}, {-1, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 0}},
    {help_press_calls_chosen_row, 1, {{help_press_list, 0}}, {-1, 3}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 1}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 2}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 3}}, {help_press_row, 0}},
    {help_press_calls_is_category, 2, {{help_press_row, 0}, {-3, 0}}, {-1, 1}},
    {help_press_calls_row_at, 2, {{help_press_list, 0}, {-1, 0}}, {help_press_row, 0}},
    {help_press_calls_toggle, 1, {{help_press_row, 0}}, {-1, 0}},
    {help_press_calls_make_rows, 2, {{help_press_viewer, 0}, {-1, 0}}, {-1, 0}},
    {help_press_calls_select_row, 2, {{help_press_list, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases jtvxrwkjqs.
// clang-format on

} // namespace oa::boneyards::kingdoms_ui_screens_by_nni::by_test

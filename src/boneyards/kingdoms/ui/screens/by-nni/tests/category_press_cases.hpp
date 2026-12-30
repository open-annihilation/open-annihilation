// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the game does with a press on a category of the news and of
// the help: the rows it reads, whether the category opened, and the row it
// then selects.
#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace oa::boneyards::kingdoms_ui_screens_by_nni::by_test {

// clang-format off
inline constexpr oa::test::ReferenceCases category_press_cases_file{"src/boneyards/kingdoms/ui/screens/by-nni/tests/cases/category_press_cases.txt"};

enum CategoryPressBuffer : int8_t { category_press_dialogue, category_press_message, category_press_viewer, category_press_house, category_press_list, category_press_list_methods, category_press_row_methods, category_press_row };

struct CategoryPressCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref dialogue_list{};
    oa::test::Ref dialogue_viewer{};
    oa::test::Ref dialogue_house{};
    int32_t dialogue_tab{};
    int32_t message_kind{};
    oa::test::Ref message_control{};
    oa::test::Ref viewer_list{};
    oa::test::Ref list_methods{};
    int32_t list_count{};
    oa::test::Ref row_methods{};
    /// Index into category_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CategoryPressCalled : uint8_t { category_press_calls_chosen_row, category_press_calls_row_at, category_press_calls_mark_rows, category_press_calls_is_category, category_press_calls_toggle, category_press_calls_select_row, category_press_calls_make_rows, category_press_calls_open_page };

inline const auto& category_press_cases = category_press_cases_file.cases<CategoryPressCase, 9>("category_press");
inline const auto& category_press_calls = category_press_cases_file.calls<CategoryPressCalled, 2, 112>("category_press");


enum HelpPressBuffer : int8_t { help_press_dialogue, help_press_message, help_press_viewer, help_press_house, help_press_list, help_press_list_methods, help_press_row_methods, help_press_row };

struct HelpPressCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref dialogue_list{};
    oa::test::Ref dialogue_viewer{};
    oa::test::Ref dialogue_house{};
    int32_t dialogue_tab{};
    int32_t message_kind{};
    oa::test::Ref message_control{};
    oa::test::Ref viewer_list{};
    oa::test::Ref list_methods{};
    int32_t list_count{};
    oa::test::Ref row_methods{};
    /// Index into help_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HelpPressCalled : uint8_t { help_press_calls_pressed_control, help_press_calls_chosen_row, help_press_calls_row_at, help_press_calls_mark_rows, help_press_calls_is_category, help_press_calls_toggle, help_press_calls_select_row, help_press_calls_make_rows, help_press_calls_open_page };

inline const auto& help_press_cases = category_press_cases_file.cases<HelpPressCase, 9>("help_press");
inline const auto& help_press_calls = category_press_cases_file.calls<HelpPressCalled, 2, 129>("help_press");

// clang-format on

} // namespace oa::boneyards::kingdoms_ui_screens_by_nni::by_test

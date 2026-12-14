// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the mission entry and movement for the starting view.
#include "oa/kingdoms/present/view/start_and_cursor.hpp"

#include "oa/test/check.hpp"

#include <cstdint>

namespace {
// Reference cases, generated: set vjhjtngymv, 3 cases. Do not edit by hand.
enum StartingViewBuffer : int8_t {
    starting_view_game,
    starting_view_mission,
    starting_view_entries
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartingViewRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartingViewCase {
    const char* name{};
    int32_t entries_kind{};
    int32_t entries_index{};
    StartingViewRef match{};
    /// Index into starting_view_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartingViewCase starting_view_cases[] = {
    {"start", 1, 0, {starting_view_game, 0}, 0, 1},
    {"other kind", 0, 0, {starting_view_game, 0}, 1, 0},
    {"other index", 1, 1, {starting_view_game, 0}, 1, 0},
};

enum StartingViewCalled : uint8_t { starting_view_calls_place };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartingViewCall {
    StartingViewCalled called{};
    uint8_t argument_count{};
    StartingViewRef arguments[3]{};
    StartingViewRef result{};
};

inline constexpr StartingViewCall starting_view_calls[] = {
    {starting_view_calls_place, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases vjhjtngymv.
} // namespace

int main() {
    namespace view = oa::kingdoms::present::view;
    OA_CHECK(view::start_and_cursor_not_implemented().empty());
    for (const auto& sample : starting_view_cases) {
        const bool selected = sample.entries_kind == view::start_entry_kind &&
                              sample.entries_index == view::start_entry_index;
        OA_CHECK(sample.call_count == (selected ? 1u : 0u));
        if (sample.call_count != 0) {
            const auto& call = starting_view_calls[sample.first_call];
            OA_CHECK(call.called == starting_view_calls_place && call.argument_count == 3);
            OA_CHECK(view::start_view_glide == call.arguments[2].offset);
        }
    }
    return oa::test::check_exit_status();
}

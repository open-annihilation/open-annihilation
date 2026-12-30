// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Cursor service calls and cursor drawing.
#include "oa/kingdoms/present/view/start_and_cursor.hpp"

#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/core/ui.h"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstdint>

namespace {
namespace kit = oa::boneyards;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/view/tests/cases/start_and_cursor_test.txt"
};

enum StartingViewBuffer : int8_t {
    starting_view_game,
    starting_view_mission,
    starting_view_entries
};

struct StartingViewCase {
    const char* name{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t mission_count{};
    int32_t entries_kind0{};
    int32_t entries_index0{};
    int16_t entries_x0{};
    int16_t entries_y0{};
    int32_t entries_kind1{};
    int32_t entries_index1{};
    int16_t entries_x1{};
    int16_t entries_y1{};
    int32_t entries_kind2{};
    int32_t entries_index2{};
    int16_t entries_x2{};
    int16_t entries_y2{};
    oa::test::Ref match{};
    /// Index into starting_view_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StartingViewCalled : uint8_t { starting_view_calls_place };

inline const auto& starting_view_cases = reference_file.cases<StartingViewCase, 9>("starting_view");
inline const auto& starting_view_calls =
    reference_file.calls<StartingViewCalled, 3, 4>("starting_view");

enum CursorShowBuffer : int8_t { cursor_show_handler };

struct CursorShowCase {
    const char* name{};
    oa::test::Ref service{};
    /// Index into cursor_show_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CursorShowCalled : uint8_t { cursor_show_calls_show, cursor_show_calls_hide };

inline const auto& cursor_show_cases = reference_file.cases<CursorShowCase, 2>("cursor_show");
inline const auto& cursor_show_calls = reference_file.calls<CursorShowCalled, 1, 1>("cursor_show");

enum CursorHideBuffer : int8_t { cursor_hide_handler };

struct CursorHideCase {
    const char* name{};
    oa::test::Ref service{};
    /// Index into cursor_hide_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CursorHideCalled : uint8_t { cursor_hide_calls_show, cursor_hide_calls_hide };

inline const auto& cursor_hide_cases = reference_file.cases<CursorHideCase, 2>("cursor_hide");
inline const auto& cursor_hide_calls = reference_file.calls<CursorHideCalled, 1, 1>("cursor_hide");

enum CursorShowVisibilityBuffer : int8_t { cursor_show_visibility_handler };

struct CursorShowVisibilityCase {
    const char* name{};
    uint8_t handler_visible{};
    oa::test::Ref service{};
    /// Index into cursor_show_visibility_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& cursor_show_visibility_cases =
    reference_file.cases<CursorShowVisibilityCase, 4>("cursor_show_visibility");
inline const auto& cursor_show_visibility_changes =
    reference_file.changes<1>("cursor_show_visibility");

enum CursorHideVisibilityBuffer : int8_t { cursor_hide_visibility_handler };

struct CursorHideVisibilityCase {
    const char* name{};
    uint8_t handler_visible{};
    oa::test::Ref service{};
    /// Index into cursor_hide_visibility_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& cursor_hide_visibility_cases =
    reference_file.cases<CursorHideVisibilityCase, 4>("cursor_hide_visibility");
inline const auto& cursor_hide_visibility_changes =
    reference_file.changes<1>("cursor_hide_visibility");

/// Checks that the requested operation reaches the installed handler exactly once.
void check_dispatch(const auto& cases, const auto& calls, auto show, void (*request)()) {
    static oa::kingdoms::KingdomsCursorHandler handler{};
    static uint32_t shows{};
    static uint32_t hides{};
    kit::CursorService cursor{};
    cursor.self = &handler;
    cursor.show = [](void* self) {
        OA_CHECK(self == &handler);
        ++shows;
    };
    cursor.hide = [](void* self) {
        OA_CHECK(self == &handler);
        ++hides;
    };

    for (const auto& sample : cases) {
        shows = hides = 0;
        kit::Services services{};
        if (sample.service.buffer >= 0)
            services.cursors = &cursor;
        const auto previous = kit::services_install(services);
        request();
        kit::services_install(previous);

        OA_CHECK(shows + hides == sample.call_count);
        if (sample.call_count != 0) {
            const auto& call = calls[sample.first_call];
            OA_CHECK(call.argument_count == 1);
            OA_CHECK(call.arguments[0].buffer == sample.service.buffer);
            OA_CHECK(call.arguments[0].offset == 0);
            OA_CHECK((shows != 0) == (call.called == show));
        }
    }
}

/// Checks visibility by counting draws of a single cursor frame.
void check_visibility(const auto& cases, const auto& changes, void (*request)()) {
    kit::ToolkitConfig config{};
    config.defer_tables = true;
    auto* toolkit = kit::toolkit_create(&config);
    const auto services = kit::toolkit_services(toolkit);
    const auto previous = kit::services_install(services);

    // Loading without an image service gives the cursor one empty frame.
    kit::toolkit_set_cursor_images(toolkit, nullptr);
    kit::cursor_set(kit::cursor_load("cursors.gaf", "normal"));
    uint32_t draws{};
    kit::ImageService images{};
    images.self = &draws;
    images.draw = [](void* self, int32_t, int32_t, int32_t, int32_t, kit::Handle) {
        ++*static_cast<uint32_t*>(self);
    };
    kit::toolkit_set_cursor_images(toolkit, &images);

    for (const auto& sample : cases) {
        auto& cursor = *services.cursors;
        if (sample.handler_visible != 0)
            cursor.show(cursor.self);
        else
            cursor.hide(cursor.self);
        kit::services_install(sample.service.buffer < 0 ? kit::Services{} : services);
        request();

        draws = 0;
        kit::toolkit_draw_cursor(toolkit, 0, 0);
        const auto expected =
            sample.change_count == 0 ? sample.handler_visible : changes[sample.first_change].value;
        OA_CHECK(draws == expected);
    }
    kit::services_install(previous);
    kit::toolkit_destroy(toolkit);
}

} // namespace

int main() {
    namespace view = oa::kingdoms::present::view;
    namespace scenario = oa::kingdoms::sim::scenario;
    for (const auto& sample : starting_view_cases) {
        oa::kingdoms::KingdomsGame game{};
        game.map_x = std::bit_cast<float>(sample.game_width);
        game.map_y = std::bit_cast<float>(sample.game_height);
        const scenario::ScenarioMarker markers[]{
            {sample.entries_kind0, sample.entries_index0, sample.entries_x0, sample.entries_y0},
            {sample.entries_kind1, sample.entries_index1, sample.entries_x1, sample.entries_y1},
            {sample.entries_kind2, sample.entries_index2, sample.entries_x2, sample.entries_y2}
        };

        struct Placement {
            int32_t x{}, y{}, glide{};
            uint32_t calls{};
        } seen;

        scenario::map_script::MapScriptHooks hooks{};
        hooks.context = &seen;
        hooks.set_view = [](void* context,
                            int32_t x,
                            int32_t y,
                            int32_t glide,
                            scenario::map_script::ViewOrigin origin) {
            OA_CHECK(origin == scenario::map_script::ViewOrigin::start);
            auto& result = *static_cast<Placement*>(context);
            result = {x, y, glide, result.calls + 1};
        };
        view::render_set_camera_to_start_entry(game, markers, sample.mission_count, hooks);
        OA_CHECK(seen.calls == sample.call_count);
        if (sample.call_count != 0) {
            const auto& call = starting_view_calls[sample.first_call];
            OA_CHECK(call.called == starting_view_calls_place && call.argument_count == 3);
            OA_CHECK(static_cast<uint32_t>(seen.x) == call.arguments[0].offset);
            OA_CHECK(static_cast<uint32_t>(seen.y) == call.arguments[1].offset);
            OA_CHECK(seen.glide == call.arguments[2].offset);
        }
    }

    check_dispatch(cursor_show_cases, cursor_show_calls, cursor_show_calls_show, kit::cursor_show);
    check_dispatch(cursor_hide_cases, cursor_hide_calls, cursor_hide_calls_show, kit::cursor_hide);
    check_visibility(
        cursor_show_visibility_cases, cursor_show_visibility_changes, kit::cursor_show
    );
    check_visibility(
        cursor_hide_visibility_cases, cursor_hide_visibility_changes, kit::cursor_hide
    );
    return oa::test::check_exit_status();
}

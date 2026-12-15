// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the starting view parameters, cursor service calls and cursor drawing.
#include "oa/kingdoms/present/view/start_and_cursor.hpp"

#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/core/ui.h"
#include "oa/test/check.hpp"

#include <cstdint>

namespace {
namespace kit = oa::boneyards;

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

// Reference cases, generated: set zhpmvhknvx, 2 cases. Do not edit by hand.
enum CursorShowBuffer : int8_t { cursor_show_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CursorShowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CursorShowCase {
    const char* name{};
    CursorShowRef service{};
    /// Index into cursor_show_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CursorShowCase cursor_show_cases[] = {
    {"absent", {-1, 0}, 0, 0},
    {"installed", {cursor_show_handler, 0}, 0, 1},
};

enum CursorShowCalled : uint8_t { cursor_show_calls_show, cursor_show_calls_hide };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CursorShowCall {
    CursorShowCalled called{};
    uint8_t argument_count{};
    CursorShowRef arguments[1]{};
    CursorShowRef result{};
};

inline constexpr CursorShowCall cursor_show_calls[] = {
    {cursor_show_calls_show, 1, {{cursor_show_handler, 0}}, {-1, 0}},
};
// End of reference cases zhpmvhknvx.

// Reference cases, generated: set qqtyhkzpvp, 2 cases. Do not edit by hand.
enum CursorHideBuffer : int8_t { cursor_hide_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CursorHideRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CursorHideCase {
    const char* name{};
    CursorHideRef service{};
    /// Index into cursor_hide_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CursorHideCase cursor_hide_cases[] = {
    {"absent", {-1, 0}, 0, 0},
    {"installed", {cursor_hide_handler, 0}, 0, 1},
};

enum CursorHideCalled : uint8_t { cursor_hide_calls_show, cursor_hide_calls_hide };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CursorHideCall {
    CursorHideCalled called{};
    uint8_t argument_count{};
    CursorHideRef arguments[1]{};
    CursorHideRef result{};
};

inline constexpr CursorHideCall cursor_hide_calls[] = {
    {cursor_hide_calls_hide, 1, {{cursor_hide_handler, 0}}, {-1, 0}},
};
// End of reference cases qqtyhkzpvp.

// Reference cases, generated: set rzqqxyzvgm, 4 cases. Do not edit by hand.
enum CursorShowVisibilityBuffer : int8_t { cursor_show_visibility_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CursorShowVisibilityRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CursorShowVisibilityCase {
    const char* name{};
    uint8_t handler_visible{};
    CursorShowVisibilityRef service{};
    /// Index into cursor_show_visibility_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CursorShowVisibilityCase cursor_show_visibility_cases[] = {
    {"absent hidden", 0u, {-1, 0}, 0, 0},
    {"absent visible", 1u, {-1, 0}, 0, 0},
    {"installed hidden", 0u, {cursor_show_visibility_handler, 0}, 0, 1},
    {"installed visible", 1u, {cursor_show_visibility_handler, 0}, 1, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CursorShowVisibilityChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CursorShowVisibilityChange cursor_show_visibility_changes[] = {
    {cursor_show_visibility_handler, 1032, 0x01},
};
// End of reference cases rzqqxyzvgm.

// Reference cases, generated: set rwjjxjypyr, 4 cases. Do not edit by hand.
enum CursorHideVisibilityBuffer : int8_t { cursor_hide_visibility_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CursorHideVisibilityRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CursorHideVisibilityCase {
    const char* name{};
    uint8_t handler_visible{};
    CursorHideVisibilityRef service{};
    /// Index into cursor_hide_visibility_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CursorHideVisibilityCase cursor_hide_visibility_cases[] = {
    {"absent hidden", 0u, {-1, 0}, 0, 0},
    {"absent visible", 1u, {-1, 0}, 0, 0},
    {"installed hidden", 0u, {cursor_hide_visibility_handler, 0}, 0, 0},
    {"installed visible", 1u, {cursor_hide_visibility_handler, 0}, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CursorHideVisibilityChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CursorHideVisibilityChange cursor_hide_visibility_changes[] = {
    {cursor_hide_visibility_handler, 1032, 0x00},
};
// End of reference cases rwjjxjypyr.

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

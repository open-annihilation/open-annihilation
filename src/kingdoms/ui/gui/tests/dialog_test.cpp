// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog clicks, visibility and the desktop's pulse.

#include "oa/kingdoms/ui/gui/dialog.hpp"

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/dialog_test.txt"
};

enum CloseWindowBuffer : int8_t { close_window_window };

struct CloseWindowCase {
    const char* name{};
    oa::test::Ref window_ref{};
    uint8_t window_shown{};
    uint8_t window_backdrop{};
    int32_t shown_count{};
    int32_t cover_count{};
    bool shown_count_written{};
    int32_t shown_count_after{};
    bool cover_count_written{};
    int32_t cover_count_after{};
    /// Index into close_window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CloseWindowCalled : uint8_t { close_window_calls_is_shown };

inline const auto& close_window_cases = reference_file.cases<CloseWindowCase, 9>("close_window");
inline const auto& close_window_changes = reference_file.changes<9>("close_window");
inline const auto& close_window_calls =
    reference_file.calls<CloseWindowCalled, 1, 16>("close_window");

enum CloseFrameBuffer : int8_t { close_frame_window, close_frame_parent };

struct CloseFrameCase {
    const char* name{};
    oa::test::Ref window_ref{};
    uint8_t window_shown{};
    oa::test::Ref window_parent{};
    uint8_t window_filled{};
    uint8_t parent_shown{};
    int32_t shown_count{};
    int32_t cover_count{};
    bool shown_count_written{};
    int32_t shown_count_after{};
    bool cover_count_written{};
    int32_t cover_count_after{};
    /// Index into close_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& close_frame_cases = reference_file.cases<CloseFrameCase, 5>("close_frame");
inline const auto& close_frame_changes = reference_file.changes<4>("close_frame");

enum DialogLeftBuffer : int8_t { dialog_left_window, dialog_left_table, dialog_left_message };

struct DialogLeftCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref window_calls{};
    uint32_t table_contains{};
    int32_t message_code{};
    int32_t message_key{};
    int32_t message_x{};
    int32_t message_y{};
    uint32_t message_buttons{};
    uint32_t result{};
    /// Index into dialog_left_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DialogLeftCalled : uint8_t { dialog_left_calls_contains, dialog_left_calls_beep };

inline const auto& dialog_left_cases = reference_file.cases<DialogLeftCase, 5>("dialog_left");
inline const auto& dialog_left_calls = reference_file.calls<DialogLeftCalled, 3, 7>("dialog_left");

enum DialogRightBuffer : int8_t { dialog_right_window, dialog_right_table, dialog_right_message };

struct DialogRightCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref window_calls{};
    uint32_t table_contains{};
    int32_t message_code{};
    int32_t message_key{};
    int32_t message_x{};
    int32_t message_y{};
    uint32_t message_buttons{};
    uint32_t result{};
    /// Index into dialog_right_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DialogRightCalled : uint8_t { dialog_right_calls_contains, dialog_right_calls_beep };

inline const auto& dialog_right_cases = reference_file.cases<DialogRightCase, 5>("dialog_right");
inline const auto& dialog_right_calls =
    reference_file.calls<DialogRightCalled, 3, 7>("dialog_right");

enum DialogMiddleBuffer : int8_t {
    dialog_middle_window,
    dialog_middle_table,
    dialog_middle_message
};

struct DialogMiddleCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref window_calls{};
    uint32_t table_contains{};
    int32_t message_code{};
    int32_t message_key{};
    int32_t message_x{};
    int32_t message_y{};
    uint32_t message_buttons{};
    uint32_t result{};
    /// Index into dialog_middle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DialogMiddleCalled : uint8_t { dialog_middle_calls_contains, dialog_middle_calls_beep };

inline const auto& dialog_middle_cases = reference_file.cases<DialogMiddleCase, 5>("dialog_middle");
inline const auto& dialog_middle_calls =
    reference_file.calls<DialogMiddleCalled, 3, 7>("dialog_middle");

template <typename Record, typename Change>
void apply_changes(
    Record& record, uint32_t first, uint32_t count, const Change* changes, int8_t buffer
) {
    auto* bytes = reinterpret_cast<uint8_t*>(&record);
    for (uint32_t i = 0; i < count; ++i) {
        const auto& change = changes[first + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < sizeof(Record));
        bytes[change.offset] = change.value;
    }
}

/// The scripted cases can change visibility between the two tests. Supply
/// that visibility on the parent. Each walk resolves it for the null check
/// and again for the recursive call.
struct CloseState {
    const CloseWindowCase& test;
    KingdomsWindow parent{};
    uint32_t reads{};
};

void check_close() {
    for (const auto& test : close_window_cases) {
        KingdomsIWindow window{};
        std::memset(&window, 0xa5, sizeof window);
        window.window.enabled = test.window_shown;
        window.window.parent = 1;
        window.filled = test.window_backdrop;
        KingdomsIWindow expected = window;
        apply_changes(
            expected,
            test.first_change,
            test.change_count,
            close_window_changes,
            close_window_window
        );
        OpenWindowCounts counts{test.shown_count, test.cover_count};
        CloseState state{test};
        ToolkitStore store{&state};
        store.bytes = [](void* context, oa_ref32 reference) {
            auto& current = *static_cast<CloseState*>(context);
            OA_CHECK(reference == 1);
            const uint32_t index = current.reads++ / 2;
            OA_CHECK(index < current.test.call_count);
            if (index < current.test.call_count) {
                const auto& call = close_window_calls[current.test.first_call + index];
                OA_CHECK(call.called == close_window_calls_is_shown);
                OA_CHECK(call.argument_count == 1);
                OA_CHECK(call.arguments[0].buffer == close_window_window);
                OA_CHECK(call.arguments[0].offset == 0);
                OA_CHECK(call.result.buffer == -1);
                current.parent.enabled = static_cast<uint8_t>(call.result.offset);
            }
            return reinterpret_cast<uint8_t*>(&current.parent);
        };
        gui_close_window(window, counts, store);
        OA_CHECK(state.reads == 2 * test.call_count);
        OA_CHECK(std::memcmp(&window, &expected, sizeof window) == 0);
        OA_CHECK(
            counts.shown == (test.shown_count_written ? test.shown_count_after : test.shown_count)
        );
        OA_CHECK(
            counts.covering ==
            (test.cover_count_written ? test.cover_count_after : test.cover_count)
        );
    }
}

/// Exercise the complete ancestor test with fixed records, including a disabled frame.
void check_frame() {
    for (const auto& test : close_frame_cases) {
        KingdomsIWindow window{};
        KingdomsWindow parent{};
        parent.enabled = test.parent_shown;
        window.window.enabled = test.window_shown;
        window.window.parent = test.window_parent.buffer == close_frame_parent ? 1 : 0;
        window.filled = test.window_filled;
        KingdomsIWindow expected = window;
        const KingdomsWindow before = parent;
        apply_changes(
            expected, test.first_change, test.change_count, close_frame_changes, close_frame_window
        );
        OpenWindowCounts counts{test.shown_count, test.cover_count};
        ToolkitStore store{&parent};
        store.bytes = [](void* context, oa_ref32 reference) {
            OA_CHECK(reference == 1);
            return static_cast<uint8_t*>(context);
        };
        gui_close_window(window, counts, store);
        OA_CHECK(std::memcmp(&window, &expected, sizeof window) == 0);
        OA_CHECK(std::memcmp(&parent, &before, sizeof parent) == 0);
        OA_CHECK(
            counts.shown == (test.shown_count_written ? test.shown_count_after : test.shown_count)
        );
        OA_CHECK(
            counts.covering ==
            (test.cover_count_written ? test.cover_count_after : test.cover_count)
        );
    }
}

enum DesktopClockBuffer : int8_t {
    desktop_clock_ui,
    desktop_clock_block,
    desktop_clock_pointer,
    desktop_clock_output
};

struct DesktopClockCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref ui_desktop{};
    oa::test::Ref ui_cursor{};
    oa::test::Ref ui_graphics{};
    uint32_t ui_previous{};
    /// Place in a list that these checks do not read.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_clock_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DesktopClockCalled : uint8_t {
    desktop_clock_calls_clock,
    desktop_clock_calls_messages,
    desktop_clock_calls_pulse,
    desktop_clock_calls_cursor,
    desktop_clock_calls_release
};

inline const auto& desktop_clock_cases = reference_file.cases<DesktopClockCase, 7>("desktop_clock");
inline const auto& desktop_clock_calls =
    reference_file.calls<DesktopClockCalled, 1, 65>("desktop_clock");

/// A closed child stays in the pulse walk until the desktop releases it.
struct FrameState {
    KingdomsUi ui{};
    KingdomsUiBlock desktop{};
    KingdomsWindow panel{};
    KingdomsWindow child{};
    oa_ref32 root_entry{20};
    oa_ref32 child_entry{21};
    DesktopRecords records{};
    uint32_t next{};
    uint32_t end{};
    uint32_t visited{};

    /// The clock and the messages are read before the pulse and are not its calls.
    void skip(DesktopClockCalled kind) {
        OA_CHECK(next < end && desktop_clock_calls[next].called == kind);
        ++next;
    }

    void observe(DesktopClockCalled kind, int8_t object) {
        OA_CHECK(next < end);
        if (next >= end)
            return;
        const auto& call = desktop_clock_calls[next++];
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == object);
        OA_CHECK(call.arguments[0].offset == 0);
    }
};

void check_desktop_clock() {
    for (const auto& test : desktop_clock_cases) {
        FrameState state{};
        state.next = test.first_call;
        state.end = test.first_call + test.call_count;
        const auto stamp = static_cast<uint32_t>(desktop_clock_calls[state.next].result.offset);
        state.skip(desktop_clock_calls_clock);
        state.skip(desktop_clock_calls_messages);
        auto& ui = state.ui;
        ui.block = static_cast<oa_ref32>(test.ui_desktop.buffer);
        ui.cursor_handler = static_cast<oa_ref32>(test.ui_cursor.buffer);
        ui.graphics_handler = static_cast<oa_ref32>(test.ui_graphics.buffer);
        state.desktop.begin = 40;
        state.desktop.end = 44;
        state.panel.children_begin = 48;
        state.panel.children_end = 52;
        state.child.close = 1;
        auto& records = state.records;
        records.desktop = ui.block;
        records.store.context = &state;
        records.store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& s = *static_cast<FrameState*>(context);
            if (ref == s.ui.block)
                return reinterpret_cast<uint8_t*>(&s.desktop);
            if (ref == 40)
                return reinterpret_cast<uint8_t*>(&s.root_entry);
            if (ref == 48)
                return reinterpret_cast<uint8_t*>(&s.child_entry);
            if (ref == s.root_entry)
                return reinterpret_cast<uint8_t*>(&s.panel);
            OA_CHECK(ref == s.child_entry);
            return reinterpret_cast<uint8_t*>(&s.child);
        };
        records.store.reference_of = [](void* context, const void* ptr) -> oa_ref32 {
            auto& s = *static_cast<FrameState*>(context);
            if (ptr == &s.panel)
                return s.root_entry;
            OA_CHECK(ptr == &s.child);
            return s.child_entry;
        };
        records.hooks.context = &state;
        records.hooks.pulse_tree = [](void* context, oa_ref32 window) {
            auto& s = *static_cast<FrameState*>(context);
            OA_CHECK(window == s.root_entry);
            s.observe(desktop_clock_calls_pulse, desktop_clock_block);
            const ToolkitAccess access(s.records.store, s.records.hooks, s.ui.block);
            toolkit_ops::window_pulse_tree(&s.panel, access);
        };
        records.hooks.pulse = [](void* context, oa_ref32 window) {
            auto& s = *static_cast<FrameState*>(context);
            OA_CHECK(window == (s.visited == 0 ? s.root_entry : s.child_entry));
            ++s.visited;
        };
        records.hooks.destroy_window = [](void* context, oa_ref32 window) {
            auto& s = *static_cast<FrameState*>(context);
            OA_CHECK(window == s.child_entry);
            s.observe(desktop_clock_calls_release, desktop_clock_block);
            const ToolkitAccess access(s.records.store, s.records.hooks, s.ui.block);
            access.remove_child_at(&s.panel, 0);
        };
        FrameCursor cursor{};
        cursor.context = &state;
        cursor.step = [](void* context, oa_ref32 handler) {
            auto& s = *static_cast<FrameState*>(context);
            OA_CHECK(handler == desktop_clock_pointer);
            OA_CHECK(s.visited == 2);
            s.visited = 0;
            s.observe(desktop_clock_calls_cursor, desktop_clock_pointer);
        };
        gui_pulse_desktop(ui, stamp - test.ui_previous, records, cursor);
        OA_CHECK(state.next == state.end);
        OA_CHECK(state.visited == 0);
        OA_CHECK(state.panel.children_end == state.panel.children_begin);
    }
}

template <class Case, std::size_t N, class Call, class Called, class Press>
void check_presses(
    const Case (&cases)[N], const Call* calls, Called contains, Called beep, Press press
) {
    struct PressState {
        KingdomsWindow window{};
        const Call* next{};
        const Call* end{};
        Called contains{};
        Called beep{};
    };

    for (const auto& test : cases) {
        const Call* first = calls + test.first_call;
        PressState state{{}, first, first + test.call_count, contains, beep};
        const KingdomsWindow before = state.window;
        WindowMessage message{
            test.message_code,
            test.message_key,
            test.message_x,
            test.message_y,
            test.message_buttons
        };
        const WindowMessage original = message;
        DesktopRecords records{};
        records.store.context = &state;
        records.store.reference_of = [](void* context, const void* record) -> oa_ref32 {
            auto& current = *static_cast<PressState*>(context);
            OA_CHECK(record == &current.window);
            return 1;
        };
        records.hooks.context = &state;
        records.hooks.contains = [](void* context, oa_ref32 window, int32_t x, int32_t y) {
            auto& current = *static_cast<PressState*>(context);
            if (current.next == current.end) {
                OA_CHECK(false);
                return false;
            }
            const auto& call = *current.next++;
            OA_CHECK(call.called == current.contains);
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(window == 1);
            OA_CHECK(call.arguments[0].buffer == 0);
            OA_CHECK(call.arguments[0].offset == 0);
            OA_CHECK(call.arguments[1].buffer == -1);
            OA_CHECK(call.arguments[1].offset == static_cast<uint32_t>(x));
            OA_CHECK(call.arguments[2].buffer == -1);
            OA_CHECK(call.arguments[2].offset == static_cast<uint32_t>(y));
            OA_CHECK(call.result.buffer == -1);
            return static_cast<uint8_t>(call.result.offset) != 0;
        };
        records.hooks.beep = [](void* context) {
            auto& current = *static_cast<PressState*>(context);
            if (current.next == current.end) {
                OA_CHECK(false);
                return;
            }
            const auto& call = *current.next++;
            OA_CHECK(call.called == current.beep);
            OA_CHECK(call.argument_count == 0);
        };
        // Only the result byte describes whether the press was handled.
        OA_CHECK(
            static_cast<uint32_t>(press(state.window, message, records)) == (test.result & 0xffU)
        );
        OA_CHECK(state.next == state.end);
        OA_CHECK(std::memcmp(&before, &state.window, sizeof before) == 0);
        OA_CHECK(std::memcmp(&original, &message, sizeof original) == 0);
    }
}

} // namespace

void check_dialog() {
    check_close();
    check_frame();
    check_presses(
        dialog_left_cases,
        dialog_left_calls,
        dialog_left_calls_contains,
        dialog_left_calls_beep,
        Dialog::left_down
    );
    check_presses(
        dialog_right_cases,
        dialog_right_calls,
        dialog_right_calls_contains,
        dialog_right_calls_beep,
        Dialog::right_down
    );
    check_presses(
        dialog_middle_cases,
        dialog_middle_calls,
        dialog_middle_calls_contains,
        dialog_middle_calls_beep,
        Dialog::middle_down
    );
    check_desktop_clock();
}

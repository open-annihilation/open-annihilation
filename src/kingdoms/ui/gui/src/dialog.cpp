// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog focus, button presses, window counts, event delivery and
// child hit testing.

#include "oa/kingdoms/ui/gui/dialog.hpp"

#include "oa/kingdoms/ui/gui/desktop_buttons.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

namespace oa::kingdoms::ui::gui {
namespace ops = oa::boneyards::ops;

namespace {

/// Ends the program when `function` is unset.
template <typename Function>
Function require_call(Function function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

} // namespace

void gui_close_window(
    KingdomsIWindow& window, OpenWindowCounts& counts, const ToolkitStore& store
) {
    const ToolkitAccess access(store, {});
    if (ops::window_is_shown(&window.window, access)) {
        counts.shown = static_cast<int32_t>(static_cast<uint32_t>(counts.shown) - 1U);
    }
    if (window.filled != 0 && ops::window_is_shown(&window.window, access)) {
        counts.covering = static_cast<int32_t>(static_cast<uint32_t>(counts.covering) - 1U);
    }
    window.window.enabled = 0;
}

void gui_pump_mouse_messages(KingdomsUi& ui, const DesktopRecords& records, TextHooks& input) {
    WindowMessage message{};
    const auto handler = [&]() -> KingdomsInputHandler& {
        const ToolkitAccess access(records.store, records.hooks);
        return *require_call(
            access.resolve<KingdomsInputHandler>(ui.input_handler), "input handler"
        );
    };
    while (static_cast<uint8_t>(gui_peek_display_message(handler(), &message, input)) != 0) {
        const oa_ref32 block = ui.block;
        const ToolkitAccess access(records.store, records.hooks, block);
        auto* desktop = require_call(access.resolve<KingdomsUiBlock>(block), "desktop");
        if (!gui_dispatch_mouse(*desktop, &message, access)) {
            return;
        }
        (void)gui_pop_display_message(handler(), &message, input);
    }
}

void gui_pulse_desktop(
    const KingdomsUi& ui, uint32_t elapsed, const DesktopRecords& records, const FrameCursor& cursor
) {
    constexpr uint32_t max_pulses = 5;
    if (elapsed > max_pulses)
        elapsed = max_pulses;
    for (uint32_t i = 0; i < elapsed; ++i) {
        const ToolkitAccess access(records.store, records.hooks, ui.block);
        auto* desktop = require_call(access.resolve<KingdomsUiBlock>(ui.block), "desktop");
        ops::desktop_pulse(desktop, access);
        require_call(cursor.step, "toolkit_step_cursor")(cursor.context, ui.cursor_handler);
    }
    const ToolkitAccess access(records.store, records.hooks, ui.block);
    auto* desktop = require_call(access.resolve<KingdomsUiBlock>(ui.block), "desktop");
    ops::desktop_destroy_owned(desktop, access);
}

void gui_pump_frame(
    KingdomsUi& ui,
    uint32_t clock,
    const DesktopRecords& records,
    TextHooks& input,
    const FrameCursor& cursor
) {
    const uint32_t elapsed = clock - ui.closing_object;
    ui.closing_object = clock;
    gui_pump_mouse_messages(ui, records, input);
    gui_pulse_desktop(ui, elapsed, records, cursor);
}

void gui_send_left_click(const char* name, const LeftClickHooks& hooks) {
    KingdomsWindow* window =
        require_call(hooks.find_named, "find named window")(hooks.context, name, 0);
    if (window == nullptr) {
        return;
    }
    WindowMessage message{};
    message.code = toolkit_rules::dispatch_codes().left_down;
    message.x = window->left;
    message.y = window->top;
    require_call(hooks.left_down, "left button down")(hooks.context, *window, message);
    message.code = toolkit_rules::dispatch_codes().left_up;
    require_call(hooks.left_up, "left button up")(hooks.context, *window, message);
}

KingdomsWindow* gui_cycle_child_control(
    KingdomsWindow& dialog, KingdomsWindow* from, bool backwards, const DesktopRecords& records
) {
    const ToolkitAccess access(records.store, records.hooks);
    return ops::dialog_focus_target(
        &dialog, from, backwards, toolkit_rules::focus_parent_ask, access
    );
}

KingdomsWindow*
gui_hit_test_children(KingdomsWindow& window, int32_t x, int32_t y, const HitTestHooks& hooks) {
    const ToolkitAccess access(hooks.records, {});
    if (!ops::window_is_shown(&window, access)) {
        return nullptr;
    }
    const uint32_t inside =
        require_call(hooks.contains, "window contains point")(hooks.context, window, x, y);
    KingdomsWindow* hit = &window;
    if ((inside & 0xffU) == 0) {
        return hit;
    }
    const uint32_t begin = window.children_begin;
    if (begin == 0) {
        return hit;
    }
    const uint32_t span = window.children_end - begin;
    if ((span & ~0x3U) == 0) {
        return hit;
    }
    uint32_t cursor = begin;
    uint32_t end = window.children_end;
    if (cursor == end) {
        return hit;
    }
    do {
        const uint32_t child =
            require_call(hooks.load_child, "load child window")(hooks.context, cursor);
        if (child != 0) {
            KingdomsWindow* found =
                require_call(hooks.child_at, "child at point")(hooks.context, child, x, y);
            if (found != nullptr) {
                hit = found;
            }
        }
        end = window.children_end;
        cursor += 4;
    } while (cursor != end);
    return hit;
}

bool Dialog::left_down(
    KingdomsWindow& dialog, const WindowMessage& message, const DesktopRecords& records
) {
    return ops::dialog_click(&dialog, &message, ToolkitAccess(records.store, records.hooks));
}

bool Dialog::right_down(
    KingdomsWindow& dialog, const WindowMessage& message, const DesktopRecords& records
) {
    return ops::dialog_click(&dialog, &message, ToolkitAccess(records.store, records.hooks));
}

bool Dialog::middle_down(
    KingdomsWindow& dialog, const WindowMessage& message, const DesktopRecords& records
) {
    return ops::dialog_click(&dialog, &message, ToolkitAccess(records.store, records.hooks));
}

std::span<const std::string_view> not_implemented_dialog() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::gui

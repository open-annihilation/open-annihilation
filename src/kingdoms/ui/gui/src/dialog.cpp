// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog button presses, window counts and the desktop's pulse.

#include "oa/kingdoms/ui/gui/dialog.hpp"

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

namespace oa::kingdoms::ui::gui {
namespace ops = oa::ui::toolkit::ops;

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

} // namespace oa::kingdoms::ui::gui

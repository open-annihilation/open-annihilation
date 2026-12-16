// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui.hpp"

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

/// Reports the missing operation only when a window needs it.
template <class Function>
Function required(Function operation, const char* name) {
    if (!operation) {
        not_implemented(name);
    }
    return operation;
}

} // namespace

void gui_copy_image_info(
    const KingdomsUi& ui,
    int32_t index,
    oa_ref32& file,
    oa_ref32& label,
    uint32_t& tag,
    uint32_t& kind,
    const ImageInfoHooks& hooks
) {
    required(hooks.copy_indexed_strings, "gui_copy_indexed_strings")(
        hooks.context, ui.image_handler, index, file, label, tag, kind
    );
}

KingdomsWindow&
Window::construct(KingdomsWindow& window, oa_ref32 calls, const DesktopRecords& records) {
    const CallTable table{calls};
    toolkit_ops::window_init<toolkit_rules::window_serial>(
        &window,
        &table,
        OA_KINGDOMS_WINDOW_STATES,
        toolkit_rules::window_initial_state,
        ToolkitAccess(records.store, records.hooks, records.desktop)
    );
    return window;
}

void Window::destroy(
    KingdomsWindow& window,
    oa_ref32 window_calls,
    oa_ref32 object_calls,
    const DesktopRecords& records
) {
    window.calls = window_calls;
    toolkit_ops::window_release<toolkit_rules::window_disposal>(
        &window, ToolkitAccess(records.store, records.hooks, records.desktop)
    );
    window.calls = object_calls;
}

void util_destroy_node(KingdomsWindow& window, const DesktopRecords& records) {
    toolkit_ops::window_destroy<toolkit_rules::window_disposal>(
        &window, ToolkitAccess(records.store, records.hooks, records.desktop)
    );
}

KingdomsDialog& Dialog::construct(
    KingdomsDialog& dialog, oa_ref32 calls, oa_ref32 window_calls, const DesktopRecords& records
) {
    Window::construct(dialog, window_calls, records);
    dialog.calls = calls;
    return dialog;
}

bool gui_has_descendant(const KingdomsWindow& window, oa_ref32 target, const WindowHooks& hooks) {
    if (!target) {
        return false;
    }
    for (oa_ref32 slot = window.children_begin; slot != window.children_end;
         slot += sizeof(oa_ref32)) {
        const oa_ref32 child = required(hooks.child_at, "child_at")(hooks.context, slot);
        if (!child) {
            continue;
        }
        if (child == target) {
            return true;
        }
        const auto& subtree = required(hooks.window, "window")(hooks.context, child);
        if (gui_has_descendant(subtree, target, hooks)) {
            return true;
        }
    }
    return false;
}

bool gui_is_hit_or_manager(
    KingdomsWindow& window, const WindowMessage* message, const WindowHooks& hooks
) {
    if (!message) {
        return false;
    }
    if (required(hooks.captured, "gui_desktop_captured_window")(hooks.context) == &window ||
        required(hooks.hit, "hit")(hooks.context, window, message->x, message->y)) {
        required(hooks.set_cursor, "set_cursor")(hooks.context, window.cursor_id);
    }
    return true;
}

void gui_set_slot_string(
    KingdomsWindow& window,
    int32_t state,
    const char* name,
    int32_t option,
    const WindowHooks& hooks
) {
    constexpr int32_t no_frame = -1;
    if (state < 0 || state >= window.state_count) {
        return;
    }
    const auto frames = required(hooks.frames, "frames");
    const int32_t old = frames(hooks.context, window.frame_begin)[state];
    if (old >= 0) {
        required(hooks.release_frame, "gui_release_frame_id")(hooks.context, old);
    }
    int32_t* slots = frames(hooks.context, window.frame_begin);
    if (name && *name) {
        slots[state] = required(hooks.load_frame, "load_frame")(hooks.context, name, option);
        return;
    }
    slots[state] = no_frame;
}

} // namespace oa::kingdoms::ui::gui

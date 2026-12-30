// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/chat_popup.hpp"

#include "oa/kingdoms/ui/gui.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr int32_t requested_state = 2;

/// Reports the first missing service at the point where the screen needs it.
template <class T>
T required(T service, const char* name) {
    if (!service) {
        not_implemented(name);
    }
    return service;
}

/// Gets the control currently assigned to a line's mode.
KingdomsWindow& control(const PopupHooks& hooks, oa_ref32 id) {
    return required(hooks.window, "window")(hooks.context, id);
}

} // namespace

void gui_disable_pane_whisper_icon(const PaneControls& pane, const PopupHooks& hooks) {
    required(hooks.set_value, "set value")(
        hooks.context, control(hooks, pane.control), requested_state
    );
}

} // namespace oa::kingdoms::ui::gui

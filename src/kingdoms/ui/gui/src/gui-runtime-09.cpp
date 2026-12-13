// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui.hpp"

namespace oa::kingdoms::ui::gui {

bool gui_is_checked_up(const KingdomsCheckBox& box) noexcept {
    constexpr int32_t checked_up = 4;
    return box.window.state_index == checked_up;
}

void gui_update_desktop(DesktopFrameHooks hooks) {
    if (!hooks.destroy_owned) {
        not_implemented("desktop_destroy_owned");
    }
    hooks.destroy_owned(hooks.context);
    if (!hooks.pulse) {
        not_implemented("desktop_pulse");
    }
    hooks.pulse(hooks.context);
    if (!hooks.draw) {
        not_implemented("desktop_draw");
    }
    hooks.draw(hooks.context);
}

} // namespace oa::kingdoms::ui::gui

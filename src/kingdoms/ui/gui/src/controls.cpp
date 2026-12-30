// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The check box's state.

#include "oa/kingdoms/ui/gui/controls.hpp"

namespace oa::kingdoms::ui::gui {

bool gui_is_checked_up(const KingdomsCheckBox& box) noexcept {
    constexpr int32_t checked_up = 4;
    return box.window.state_index == checked_up;
}

} // namespace oa::kingdoms::ui::gui

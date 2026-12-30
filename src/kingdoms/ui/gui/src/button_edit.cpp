// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The scroll button's release and drag.

#include "oa/kingdoms/ui/gui/button_edit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <cstdint>
#include <cstring>

namespace oa::kingdoms::ui::gui {

namespace ops = oa::ui::toolkit::ops;

namespace {

constexpr int32_t k_pressed = 1;
constexpr int32_t k_unpressed = 2;
constexpr int32_t k_released = 200;
constexpr int32_t k_disabled = 0;
constexpr int32_t k_dragged = 3;
constexpr uint32_t k_button_mask = 0x13;

} // namespace

bool sbutton_handle_release(
    KingdomsSButton* self, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::scroll_button_left_up(self, message, k_pressed, k_unpressed, k_released, access);
}

bool sbutton_track_pointer(
    KingdomsSButton* self, const WindowMessage* message, const ToolkitAccess& access
) {
    if (message == nullptr) {
        return false;
    }
    if ((access.message_buttons(message) & k_button_mask) == 0 || access.captured() != self) {
        return true;
    }
    if (access.state(*self) == k_disabled) {
        access.release_capture();
        return access.mouse_move(self, message);
    }
    const bool inside = access.contains(self, access.message_x(message), access.message_y(message));
    ops::window_set_state(self, inside ? k_pressed : k_unpressed, access);
    if (auto* parent = access.parent(self)) {
        const auto event = static_cast<int32_t>(access.reference(message));
        access.deliver_notify(parent, self, k_dragged, event, message);
    }
    return true;
}

} // namespace oa::kingdoms::ui::gui

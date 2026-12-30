// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The scroll button's release and drag.
#pragma once

#include "oa/kingdoms/ui/gui/window.hpp"

namespace oa::kingdoms::ui::gui {

class ToolkitAccess;

/// Releases capture, tells the parent the scroll was released, and lifts a pressed button.
///
/// @param self the button
/// @param message the pointer message; null returns false
/// @param access the screen's toolkit access
/// @return false when the message is null, otherwise true
[[nodiscard]] bool sbutton_handle_release(
    KingdomsSButton* self, const WindowMessage* message, const ToolkitAccess& access
);

/// Tracks a captured pointer and sends the message reference to the parent on each drag.
/// A disabled button drops capture and calls the window handler even on a miss.
///
/// @param self the button
/// @param message the pointer message; null returns false
/// @param access the screen's toolkit access
/// @return false when the message is null, otherwise true
[[nodiscard]] bool sbutton_track_pointer(
    KingdomsSButton* self, const WindowMessage* message, const ToolkitAccess& access
);

} // namespace oa::kingdoms::ui::gui

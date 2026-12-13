// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check box state and desktop updates.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Tests whether a check box is checked and released.
///
/// @param box check box whose current state is read
/// @return true only for Checked Up, false even for Checked Down
[[nodiscard]] bool gui_is_checked_up(const KingdomsCheckBox& box) noexcept;

/// Operations on the same desktop during one frame. Each operation is required.
struct DesktopFrameHooks {
    /// The desktop passed unchanged to all three operations.
    void* context{};
    /// Removes closed windows and their closed children. A null hook ends the program.
    void (*destroy_owned)(void* context){};
    /// Pulses the surviving window trees. A null hook ends the program.
    void (*pulse)(void* context){};
    /// Sends a draw message to each remaining window. A null hook ends the program.
    void (*draw)(void* context){};
};

/// Removes closed windows, pulses the remaining trees and draws the desktop in that order.
///
/// @param hooks desktop and its three operations, each required when reached
void gui_update_desktop(DesktopFrameHooks hooks);

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_controls() noexcept;

} // namespace oa::kingdoms::ui::gui

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The check box's state.
#pragma once

#include "oa/kingdoms/core/ui.h"

namespace oa::kingdoms::ui::gui {

/// Tests whether a check box is checked and released.
///
/// @param box check box whose current state is read
/// @return true only for Checked Up, false even for Checked Down
[[nodiscard]] bool gui_is_checked_up(const KingdomsCheckBox& box) noexcept;

} // namespace oa::kingdoms::ui::gui

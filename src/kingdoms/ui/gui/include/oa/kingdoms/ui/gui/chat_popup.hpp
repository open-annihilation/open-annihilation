// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/ui.h"

#include <cstdint>

namespace oa::kingdoms::ui::gui {

#pragma pack(push, 1)

/// The pane through the control that is asked for a state.
struct PaneControls {
    KingdomsDialog window{};
    uint8_t block_before_control[44]{};
    oa_ref32 control{};
};

OA_ASSERT_SIZE(PaneControls, 0xa9);
OA_ASSERT_OFFSET(PaneControls, window, 0x0);
OA_ASSERT_OFFSET(PaneControls, block_before_control, 0x79);
OA_ASSERT_OFFSET(PaneControls, control, 0xa5);

#pragma pack(pop)

/// Finds the pane's control and changes its state.
/// Calling a missing operation prints its name and ends the program.
struct PopupHooks {
    void* context{};
    /// Resolves a control slot.
    KingdomsWindow& (*window)(void*, oa_ref32){};
    /// Writes this control's state index only in range.
    void (*set_value)(void*, KingdomsWindow&, int32_t){};
};

/// Asks the pane's control for state 2. The control ignores it when it has two states or fewer.
///
/// @param pane owner of the control
/// @param hooks control lookup and state setter
void gui_disable_pane_whisper_icon(const PaneControls& pane, const PopupHooks& hooks);

} // namespace oa::kingdoms::ui::gui

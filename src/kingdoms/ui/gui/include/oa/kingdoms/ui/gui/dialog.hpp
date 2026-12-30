// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog button presses, window counts and the desktop's pulse.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::gui {

/// Open windows, and how many of them cover the view.
///
/// The caller owns the pair so every open and close can share it. Either count
/// may pass below zero.
struct OpenWindowCounts {
    int32_t shown{};
    int32_t covering{};
};

/// Drops a shown window from the open count, checks filled windows again for
/// the covering count and then clears the enabled byte.
///
/// @param[in,out] window window being closed
/// @param[in,out] counts open and covering counts
/// @param store resolves the window's ancestors
/// @quirk Both counters can pass zero and wrap as 32-bit words.
void gui_close_window(KingdomsIWindow& window, OpenWindowCounts& counts, const ToolkitStore& store);

/// The owner advances the active cursor for the current handler once per pulse.
struct FrameCursor {
    void* context{};
    void (*step)(void* context, oa_ref32 cursor_handler){};
};

/// Runs at most five pulses, visiting all window trees before the cursor on
/// each pulse. Always removes closed windows, including on a stationary clock.
/// The owner may dispatch device events separately before this step.
void gui_pulse_desktop(
    const KingdomsUi& ui, uint32_t elapsed, const DesktopRecords& records, const FrameCursor& cursor
);

} // namespace oa::kingdoms::ui::gui

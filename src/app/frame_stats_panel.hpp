// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The colours of Total Annihilation's GUI palette the "+stats" overlay's
// grades show in. The panel itself is the shell's, shared by every game
// (oa/app/shell/frame_stats_panel.hpp).
#pragma once

#include "oa/app/shell/frame_stats_panel.hpp"

#include <cstdint>

namespace oa::app::frame_stats_panel {

/// GUI palette slot of a time within the frame's allowance: a mid green,
/// darker than the health bar's, so that it stands apart from the yellow.
inline constexpr uint8_t kWithinFrameSlot = 240;

/// Returns the GUI palette slot a graded time shows in.
///
/// @param severity the time's grade
/// @param ungraded the slot for frame_pacing::TimeSeverity::none
/// @return kWithinFrameSlot within the frame's allowance; the health bar's
///     yellow (oa::ui::hud::kHealthMidColor) within a tick; its red
///     (oa::ui::hud::kHealthLowColor) over a tick; `ungraded` otherwise
[[nodiscard]] uint8_t severity_slot(frame_pacing::TimeSeverity severity, uint8_t ungraded) noexcept;

} // namespace oa::app::frame_stats_panel

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "frame_stats_panel.hpp"

#include "oa/ui/hud/health_bar.hpp"

namespace oa::app::frame_stats_panel {

using frame_pacing::TimeSeverity;

uint8_t severity_slot(TimeSeverity severity, uint8_t ungraded) noexcept {
    switch (severity) {
    case TimeSeverity::within_frame:
        return kWithinFrameSlot;
    case TimeSeverity::within_tick:
        return static_cast<uint8_t>(oa::ui::hud::kHealthMidColor);
    case TimeSeverity::over_tick:
        return static_cast<uint8_t>(oa::ui::hud::kHealthLowColor);
    case TimeSeverity::none:
        break;
    }
    return ungraded;
}

} // namespace oa::app::frame_stats_panel

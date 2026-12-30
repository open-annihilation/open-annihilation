// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a game's window tells the performance statistics: how it shows the
// screen, the display it is on and the memory of the adapter behind it.
#pragma once

#include "oa/app/shell/frame_pacing.hpp"
#include "oa/platform/render_probe.hpp"

struct SDL_Window;

namespace oa::app {

/// Fills how a window shows the screen, and the mode, refresh rate and scale
/// of the display it is on. The frame's and the draw target's sizes are the
/// game's to fill.
///
/// @param window the window; null leaves the display as it is
/// @param[in,out] display the statistics' display row
void read_window_display(SDL_Window* window, frame_pacing::FrameStatsDisplay& display);

/// Returns an adapter's memory as the statistics show it.
///
/// @param read what the adapter's interface gave
/// @return the memory row; not shown where nothing was read
[[nodiscard]] frame_pacing::FrameStatsMemory
stats_memory(const oa::platform::render_probe::VideoMemory& read) noexcept;

} // namespace oa::app

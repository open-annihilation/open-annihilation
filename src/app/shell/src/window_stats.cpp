// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/window_stats.hpp"

#include <SDL3/SDL.h>

namespace oa::app {

void read_window_display(SDL_Window* window, frame_pacing::FrameStatsDisplay& display) {
    if (window == nullptr)
        return;
    const SDL_WindowFlags flags = SDL_GetWindowFlags(window);
    display.screen = (flags & SDL_WINDOW_FULLSCREEN) == 0 ? frame_pacing::FrameStatsScreen::window
                     : SDL_GetWindowFullscreenMode(window) != nullptr
                         ? frame_pacing::FrameStatsScreen::exclusive
                         : frame_pacing::FrameStatsScreen::full_screen;
    if (const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
        mode != nullptr) {
        display.mode_width = mode->w;
        display.mode_height = mode->h;
        display.refresh_rate = mode->refresh_rate;
    }
    display.display_scale = SDL_GetWindowDisplayScale(window);
}

frame_pacing::FrameStatsMemory
stats_memory(const oa::platform::render_probe::VideoMemory& read) noexcept {
    return {read.read, read.used, read.available, read.unified};
}

} // namespace oa::app

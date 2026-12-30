// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The quiet frame of a window that has nothing to show yet (launch_window.hpp).
#include "oa/app/startup/launch_window.hpp"

#include "oa/app/shell/game_window.hpp"
#include "oa/platform/log_files.hpp"

namespace oa::app {

namespace {

/// The window's first frame is in the log.
bool frame_noted = false;

} // namespace

void draw_launch_frame(SDL_Renderer* renderer, const GameWindow& game) {
    frame_noted = false;
    if (renderer == nullptr)
        return;
    if (game.took_over()) {
        note_launch_frame();
        return;
    }
    if (!SDL_SetRenderDrawColor(renderer, 0x1b, 0x1e, 0x19, 255) || !SDL_RenderClear(renderer))
        return;
    if (!SDL_RenderPresent(renderer))
        return;
    note_launch_frame();
}

void note_launch_frame() {
    if (frame_noted)
        return;
    frame_noted = true;
    oa::platform::log_files::note_timing("window first frame");
}

void forget_launch_frame() {
    frame_noted = false;
}

} // namespace oa::app

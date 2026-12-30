// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The quiet frame a window shows from the moment its renderer exists until the
// set-up or a menu draws it, and the line the log gets for a first frame.
#pragma once

#include <SDL3/SDL.h>

namespace oa::app {

class GameWindow;

/// Clears the window to the quiet launch colour and records its first frame.
///
/// A window the part before left open keeps its picture, the wait's or that
/// part's last.
///
/// @param renderer the window's renderer; null draws nothing
/// @param game the game window it belongs to
void draw_launch_frame(SDL_Renderer* renderer, const GameWindow& game);

/// Records the window's first frame once.
///
/// The quiet frame records it. A later present does not write that line
/// again until draw_launch_frame or forget_launch_frame starts afresh.
void note_launch_frame();

/// Has the next frame count as a first one again, as the window closes.
void forget_launch_frame();

} // namespace oa::app

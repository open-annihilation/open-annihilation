// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A bench with no window on the screen (--bench-offscreen): the game's window
// is made and drawn in as always, and never shown.
#pragma once

struct SDL_Renderer;

namespace oa::app {

/// Keeps every window the process opens from now on off the screen, and the
/// process itself out of the system's list of programs where it has one.
/// Call it before SDL's video starts.
void keep_windows_offscreen();

/// Returns whether the process's windows stay off the screen.
///
/// @return true after keep_windows_offscreen
[[nodiscard]] bool windows_offscreen() noexcept;

/// Ends a drawn frame. On the screen it is presented (SDL_RenderPresent). Off
/// the screen the system would hold the frames back to a pace of its own, so
/// one pixel is read back instead: that sends the frame to the card and
/// returns once the card has drawn it, so that the frame's time holds all of
/// the card's work and no wait for a display. What the frame used is then
/// freed.
///
/// @param renderer the window's renderer, drawing to the window
/// @return false when SDL refused, with its reason in SDL_GetError
[[nodiscard]] bool finish_window_frame(SDL_Renderer* renderer);

} // namespace oa::app

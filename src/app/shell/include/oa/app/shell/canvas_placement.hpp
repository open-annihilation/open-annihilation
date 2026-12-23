// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where a game's window shows the canvas, and a canvas point placed in that
// window. The focus ring and the automation endpoint's input are placed by
// it.
#pragma once

#include <SDL3/SDL.h>

namespace oa::app::automation {

/// Where the game's window shows the canvas: what places a canvas point in
/// the window.
struct WindowPlacement {
    SDL_Window* window{};     ///< the game's window; null without one
    SDL_Renderer* renderer{}; ///< its renderer; null without one
    SDL_WindowID window_id{}; ///< the window's id; 0 without one
    float density{1.0F};      ///< the window's pixels to a window coordinate
};

/// Returns where a window shows its canvas.
///
/// @param window the window; null for none
/// @return the window, its renderer, its id and its density
[[nodiscard]] WindowPlacement placement_of(SDL_Window* window);

/// Places a canvas point in the window, in window coordinates, as the
/// game's own mapping of the pointer takes it back.
///
/// @param placement where the window shows the canvas
/// @param x canvas column
/// @param y canvas row
/// @param[out] window_x the window's column, in window coordinates
/// @param[out] window_y the window's row, in window coordinates
/// @return false when the renderer cannot place it
[[nodiscard]] bool canvas_to_window(
    const WindowPlacement& placement, float x, float y, float& window_x, float& window_y
);

} // namespace oa::app::automation

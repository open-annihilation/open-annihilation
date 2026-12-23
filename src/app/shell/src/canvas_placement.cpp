// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A canvas point placed in a game's window (canvas_placement.hpp).
#include "oa/app/shell/canvas_placement.hpp"

#include "oa/app/shell/frame_coordinates.hpp"

namespace oa::app::automation {

WindowPlacement placement_of(SDL_Window* window) {
    WindowPlacement placement;
    if (window == nullptr)
        return placement;
    placement.window = window;
    placement.window_id = SDL_GetWindowID(window);
    placement.renderer = SDL_GetRenderer(window);
    if (const float density = SDL_GetWindowPixelDensity(window); density > 0.0F)
        placement.density = density;
    return placement;
}

bool canvas_to_window(
    const WindowPlacement& placement, float x, float y, float& window_x, float& window_y
) {
    if (placement.renderer == nullptr) {
        window_x = x;
        window_y = y;
        return true;
    }
    return oa::app::frame_to_window(placement.renderer, x, y, &window_x, &window_y);
}

} // namespace oa::app::automation

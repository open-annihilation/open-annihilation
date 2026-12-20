// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A canvas point placed in a game's window (canvas_placement.hpp).
#include "oa/app/shell/canvas_placement.hpp"

#include "oa/app/shell/frame_coordinates.hpp"

namespace oa::app::automation {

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

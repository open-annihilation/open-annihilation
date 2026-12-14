// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A canvas point placed in a game's window (device_events.hpp).
#include "device_events.hpp"

#include "oa/app/shell/frame_coordinates.hpp"

#include <string_view>

namespace oa::app::automation {

SDL_TouchID virtual_touch_screen() noexcept {
    const char* driver = SDL_GetCurrentVideoDriver();
    if (!driver)
        return 0;
    return std::string_view(driver) == "dummy" ? 1 : 0;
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

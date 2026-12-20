// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The touch screen scripted fingers come from (device_events.hpp).
#include "device_events.hpp"

#include <string_view>

namespace oa::app::automation {

SDL_TouchID virtual_touch_screen() noexcept {
    const char* driver = SDL_GetCurrentVideoDriver();
    if (!driver)
        return 0;
    return std::string_view(driver) == "dummy" ? 1 : 0;
}

} // namespace oa::app::automation

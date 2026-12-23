// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The touch screen scripted fingers come from, and the devices a file of
// input steps drives (device_events.hpp).
#include "device_events.hpp"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::automation {

SDL_TouchID virtual_touch_screen() noexcept {
    const char* driver = SDL_GetCurrentVideoDriver();
    if (!driver)
        return 0;
    return std::string_view(driver) == "dummy" ? 1 : 0;
}

std::string ScriptedDevices::push(
    SDL_Window* window, SDL_Renderer* renderer, const std::vector<InputEvent>& events
) {
    WindowPlacement placement;
    placement.window = window;
    placement.renderer = renderer;
    placement.window_id = window != nullptr ? SDL_GetWindowID(window) : 0;
    const float density = window != nullptr ? SDL_GetWindowPixelDensity(window) : 0.0F;
    if (density > 0.0F)
        placement.density = density;
    StepMaker maker(placement, held_, 0, 0);
    for (const auto& event : events)
        if (!maker.make(event, 0, SDL_TextInputActive(window)))
            return std::string("A point of the input file cannot be placed in the window: ") +
                   SDL_GetError();
    typed_.clear();
    for (Step& step : maker.steps()) {
        if (!step.pushed)
            continue;
        if (step.event.type == SDL_EVENT_TEXT_INPUT)
            step.event.text.text = typed_.emplace_back(std::move(step.text)).c_str();
        if (!SDL_PushEvent(&step.event))
            return std::string("SDL's event queue refused an event: ") + SDL_GetError();
    }
    held_ = maker.held();
    return {};
}

} // namespace oa::app::automation

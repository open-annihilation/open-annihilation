// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Device events pushed for a running game (device_push.hpp).
#include "device_push.hpp"

#include <array>
#include <optional>
#include <utility>

namespace oa::app::automation {

WindowPlacement placement_in(SDL_WindowID window) {
    auto placement = placement_of(window != 0 ? SDL_GetWindowFromID(window) : nullptr);
    placement.window_id = window;
    return placement;
}

SDL_TouchID touch_screen() {
    int count = 0;
    SDL_TouchID* devices = SDL_GetTouchDevices(&count);
    SDL_TouchID found = 0;
    for (int index = 0; devices != nullptr && index < count && found == 0; ++index)
        if (SDL_GetTouchDeviceType(devices[index]) == SDL_TOUCH_DEVICE_DIRECT)
            found = devices[index];
    SDL_free(devices);
    return found == 0 ? virtual_touch_screen() : found;
}

size_t push_steps(
    const DeviceHolds& holds,
    uint64_t frame,
    std::deque<std::string>& texts,
    uint64_t& texts_frame,
    HeldDevices& held_now,
    std::vector<Step>& steps,
    const HeldDevices& held_after
) {
    if (!texts.empty() && texts_frame != frame)
        texts.clear();
    texts_frame = frame;
    size_t taken = 0;
    for (Step& step : steps) {
        if (step.holds_key && holds.key != nullptr)
            holds.key(
                holds.context,
                static_cast<uint32_t>(step.event.key.scancode),
                step.event.type == SDL_EVENT_KEY_DOWN
            );
        if (step.holds_buttons) {
            const SDL_MouseButtonFlags mask = SDL_BUTTON_MASK(step.event.button.button);
            const bool down = step.event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            held_now.buttons = down ? held_now.buttons | mask : held_now.buttons & ~mask;
            if (holds.buttons != nullptr)
                holds.buttons(holds.context, held_now.buttons);
        }
        if (!step.pushed) {
            ++taken;
            continue;
        }
        if (step.event.type == SDL_EVENT_TEXT_INPUT)
            step.event.text.text = texts.emplace_back(std::move(step.text)).c_str();
        if (SDL_PushEvent(&step.event))
            ++taken;
    }
    held_now = held_after;
    return taken;
}

void let_go(const DeviceHolds& holds, SDL_WindowID window, HeldDevices& held) {
    if (!held.any())
        return;
    const uint64_t now = SDL_GetTicksNS();
    for (size_t scancode = 0; scancode < held.keys.size(); ++scancode) {
        if (!held.keys[scancode])
            continue;
        held.keys[scancode] = false;
        if (holds.key != nullptr)
            holds.key(holds.context, static_cast<uint32_t>(scancode), false);
        SDL_Event up{};
        up.type = SDL_EVENT_KEY_UP;
        up.key.timestamp = now;
        up.key.windowID = window;
        up.key.scancode = static_cast<SDL_Scancode>(scancode);
        up.key.key = SDL_GetKeyFromScancode(up.key.scancode, SDL_KMOD_NONE, false);
        up.key.mod = held.modifiers();
        (void)SDL_PushEvent(&up);
    }
    for (const uint8_t button :
         std::array<uint8_t, 3>{SDL_BUTTON_LEFT, SDL_BUTTON_MIDDLE, SDL_BUTTON_RIGHT}) {
        if ((held.buttons & SDL_BUTTON_MASK(button)) == 0)
            continue;
        held.buttons &= ~SDL_BUTTON_MASK(button);
        if (holds.buttons != nullptr)
            holds.buttons(holds.context, held.buttons);
        SDL_Event up{};
        up.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.timestamp = now;
        up.button.windowID = window;
        up.button.button = button;
        up.button.clicks = 1;
        up.button.x = held.pointer_x;
        up.button.y = held.pointer_y;
        (void)SDL_PushEvent(&up);
    }
    for (bool& down : held.pad) {
        if (!std::exchange(down, false))
            continue;
        const auto button = &down - held.pad.data();
        SDL_Event up{};
        up.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
        up.gbutton.timestamp = now;
        up.gbutton.which = 0;
        up.gbutton.down = false;
        up.gbutton.button = static_cast<uint8_t>(button);
        (void)SDL_PushEvent(&up);
    }
    std::optional<SDL_TouchID> touch;
    for (size_t finger = 0; finger < held.fingers.size(); ++finger) {
        if (!held.fingers[finger])
            continue;
        held.fingers[finger] = false;
        if (!touch)
            touch = touch_screen();
        if (*touch == 0)
            continue;
        SDL_Event up{};
        up.type = SDL_EVENT_FINGER_UP;
        up.tfinger.timestamp = now;
        up.tfinger.touchID = *touch;
        up.tfinger.fingerID = static_cast<SDL_FingerID>(finger) + 1;
        up.tfinger.x = held.finger_x[finger];
        up.tfinger.y = held.finger_y[finger];
        up.tfinger.windowID = window;
        (void)SDL_PushEvent(&up);
    }
}

} // namespace oa::app::automation

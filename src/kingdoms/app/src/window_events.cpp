// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms window's events: SDL's events taken into the menu's, the
// pads that come and go, and the device events an input file pushes.

#include "window_parts.hpp"

#include "device_events.hpp"

#include "oa/app/shell/frame_coordinates.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

bool Window::pump(uint32_t wait_ms) {
    std::vector<MenuEvent> ignored;
    return pump(wait_ms, ignored);
}

namespace {

/// The menu's event for an SDL event already in the frame's coordinates;
/// false for an event the menu does not take.
[[nodiscard]] bool menu_event(const SDL_Event& event, MenuEvent& made) {
    made.finger = false;
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        made.kind = MenuEvent::Kind::pad;
        made.released = event.type == SDL_EVENT_GAMEPAD_BUTTON_UP;
        made.key = event.gbutton.button;
        return true;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
        made.finger = true;
        made.kind = event.type == SDL_EVENT_FINGER_DOWN ? MenuEvent::Kind::press
                    : event.type == SDL_EVENT_FINGER_UP ? MenuEvent::Kind::release
                                                        : MenuEvent::Kind::move;
        made.x = static_cast<int32_t>(event.tfinger.x);
        made.y = static_cast<int32_t>(event.tfinger.y);
        return true;
    case SDL_EVENT_MOUSE_WHEEL:
        if (event.wheel.which == SDL_TOUCH_MOUSEID)
            return false;
        made.kind = MenuEvent::Kind::wheel;
        made.x = static_cast<int32_t>(event.wheel.mouse_x);
        made.y = static_cast<int32_t>(event.wheel.mouse_y);
        made.notches =
            event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.y : event.wheel.y;
        return true;
    case SDL_EVENT_MOUSE_MOTION:
        if (event.motion.which == SDL_TOUCH_MOUSEID)
            return false;
        made.kind = MenuEvent::Kind::move;
        made.x = static_cast<int32_t>(event.motion.x);
        made.y = static_cast<int32_t>(event.motion.y);
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        made.right = event.button.button == SDL_BUTTON_RIGHT;
        if ((!made.right && event.button.button != SDL_BUTTON_LEFT) ||
            event.button.which == SDL_TOUCH_MOUSEID)
            return false;
        made.kind = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? MenuEvent::Kind::press
                                                              : MenuEvent::Kind::release;
        made.double_click = event.button.clicks == 2;
        made.x = static_cast<int32_t>(event.button.x);
        made.y = static_cast<int32_t>(event.button.y);
        return true;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        made.system = (event.key.mod & SDL_KMOD_ALT) != 0;
        made.shift = (event.key.mod & SDL_KMOD_SHIFT) != 0;
        made.key = static_cast<int32_t>(event.key.key);
        made.settings_shortcut =
            event.key.key == SDLK_COMMA && (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI));
        made.primary = (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
        made.repeat = event.type == SDL_EVENT_KEY_DOWN && event.key.repeat;
        made.kind =
            event.type == SDL_EVENT_KEY_DOWN ? MenuEvent::Kind::key : MenuEvent::Kind::key_up;
        return made.system || made.key != 0;
    case SDL_EVENT_TEXT_INPUT:
        made.kind = MenuEvent::Kind::text;
        made.text = event.text.text;
        return !made.text.empty();
    default:
        return false;
    }
}

} // namespace

bool Window::pump(uint32_t wait_ms, std::vector<MenuEvent>& events) {
    if (parts_->reader_press) {
        const auto point = *parts_->reader_press;
        parts_->reader_press.reset();
        events.push_back({MenuEvent::Kind::move, point.x, point.y});
        events.push_back({MenuEvent::Kind::press, point.x, point.y});
        events.push_back({MenuEvent::Kind::release, point.x, point.y});
    }
    bool open = true;
    SDL_Event event{};
    // Waiting for vertical sync has already spent part or all of this
    // interval. Still drain input when the next frame is due.
    if (parts_->last_present) {
        const auto spent = SDL_NS_TO_MS(SDL_GetTicksNS() - parts_->last_present);
        wait_ms = spent >= wait_ms ? 0 : wait_ms - static_cast<uint32_t>(spent);
    }
    bool waiting = SDL_WaitEventTimeout(&event, static_cast<Sint32>(wait_ms));
    while (waiting) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
            open = false;
        } else if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
            const SDL_JoystickID id = event.gdevice.which;
            if (auto* pad = SDL_OpenGamepad(id))
                parts_->pads.emplace(
                    id,
                    std::unique_ptr<SDL_Gamepad, decltype(&SDL_CloseGamepad)>(pad, SDL_CloseGamepad)
                );
        } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            parts_->pads.erase(event.gdevice.which);
        } else if (parts_->host.take_event(event)) {
            parts_->remake();
        } else {
            MenuEvent made;
            made.focused = SDL_GetKeyboardFocus() == parts_->window;
            if (oa::app::convert_event_to_frame(parts_->host.renderer(), event) &&
                menu_event(event, made))
                events.push_back(made);
        }
        waiting = SDL_PollEvent(&event);
    }
    return open;
}

std::string Window::push(const std::vector<oa::app::automation::InputEvent>& events) {
    Parts& parts = *parts_;
    oa::app::automation::WindowPlacement placement;
    placement.window = parts.window;
    placement.renderer = parts.host.renderer();
    placement.window_id = parts.window != nullptr ? SDL_GetWindowID(parts.window) : 0;
    const float density = parts.window != nullptr ? SDL_GetWindowPixelDensity(parts.window) : 0.0F;
    if (density > 0.0F)
        placement.density = density;
    oa::app::automation::StepMaker maker(placement, parts.held, 0, 0);
    for (const auto& event : events)
        if (!maker.make(event, 0, SDL_TextInputActive(parts.window)))
            return std::string("A point of the input file cannot be placed in the window: ") +
                   SDL_GetError();
    parts.typed.clear();
    for (oa::app::automation::Step& step : maker.steps()) {
        if (!step.pushed)
            continue;
        if (step.event.type == SDL_EVENT_TEXT_INPUT)
            step.event.text.text = parts.typed.emplace_back(std::move(step.text)).c_str();
        if (!SDL_PushEvent(&step.event))
            return std::string("SDL's event queue refused an event: ") + SDL_GetError();
    }
    parts.held = maker.held();
    return {};
}

} // namespace oa::kingdoms::app

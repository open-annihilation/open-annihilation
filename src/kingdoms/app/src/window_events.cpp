// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms window's events: SDL's events taken into the menu's, the
// pads that come and go, and the device events an input file pushes.

#include "window_parts.hpp"

#include "device_events.hpp"

#include "oa/app/shell/frame_coordinates.hpp"
#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/window_surface.hpp"

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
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
        made.middle = event.button.button == SDL_BUTTON_MIDDLE;
        if ((!made.right && !made.middle && event.button.button != SDL_BUTTON_LEFT) ||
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
        made.scancode = static_cast<uint16_t>(event.key.scancode);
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

/// Where a pointer event lies in the window's own pixels, before it is placed
/// in the frame; none for an event without a point.
[[nodiscard]] std::optional<oa::ui::kit::Point>
window_point(const SDL_Event& event, const oa::app::WindowSurface& surface) noexcept {
    // A finger's place is a share of the window; the mouse's is in SDL's units.
    SDL_FPoint at{};
    SDL_FPoint range{static_cast<float>(surface.sdl_width), static_cast<float>(surface.sdl_height)};
    switch (event.type) {
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
        at = {event.tfinger.x, event.tfinger.y};
        range = {1.0F, 1.0F};
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        at = {event.wheel.mouse_x, event.wheel.mouse_y};
        break;
    case SDL_EVENT_MOUSE_MOTION:
        at = {event.motion.x, event.motion.y};
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        at = {event.button.x, event.button.y};
        break;
    default:
        return std::nullopt;
    }
    if (!(range.x > 0.0F) || !(range.y > 0.0F))
        return std::nullopt;
    return oa::ui::kit::Point{
        static_cast<int32_t>(std::floor(at.x * static_cast<float>(surface.pixel_width) / range.x)),
        static_cast<int32_t>(std::floor(at.y * static_cast<float>(surface.pixel_height) / range.y))
    };
}

} // namespace

bool Window::pump(uint32_t wait_ms, std::vector<MenuEvent>& events) {
    if (parts_->reader_press) {
        const auto point = *parts_->reader_press;
        parts_->reader_press.reset();
        for (const auto kind :
             {MenuEvent::Kind::move, MenuEvent::Kind::press, MenuEvent::Kind::release})
            events.push_back({.kind = kind, .x = point.x, .y = point.y});
    }
    oa::app::start_first_place(parts_->window);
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
        if (oa::app::take_full_screen_event(parts_->window, parts_->full_screen, event)) {
            // Alt+Enter goes no further: neither a menu nor a battle sees it.
        } else if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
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
            const auto at = window_point(
                event, oa::app::window_surface(parts_->window, parts_->host.renderer())
            );
            if (oa::app::convert_event_to_frame(parts_->host.renderer(), event) &&
                menu_event(event, made)) {
                if (at) {
                    made.window_x = at->x;
                    made.window_y = at->y;
                    parts_->pointer_at = at;
                }
                events.push_back(made);
            }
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

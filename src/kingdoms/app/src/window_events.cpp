// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms window's events: SDL's events taken into the menu's, the
// pads that come and go, and the device events an input file pushes.

#include "window_parts.hpp"

#include "device_events.hpp"

#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/game_window.hpp"

#include "input_events.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/input.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

bool Window::pump(uint32_t wait_ms) {
    std::vector<MenuEvent> ignored;
    return pump(wait_ms, ignored);
}

bool menu_from_input(const oa::app::InputEvent& input, MenuEvent& made) {
    namespace automation = oa::app::automation;
    namespace keys = oa::ui::key_bindings;
    if (!input.kind)
        return false;
    // The pointer stays where it was for an event without a point, and the
    // caller's keyboard focus stays as the caller set it.
    MenuEvent fresh;
    fresh.x = made.x;
    fresh.y = made.y;
    fresh.focused = made.focused;
    made = fresh;
    made.finger = input.finger;
    if (input.frame) {
        made.x = input.frame->x;
        made.y = input.frame->y;
    }
    if (input.window) {
        made.window_x = input.window->x;
        made.window_y = input.window->y;
    }
    switch (*input.kind) {
    case automation::InputKind::pad_down:
    case automation::InputKind::pad_up:
        made.kind = MenuEvent::Kind::pad;
        made.released = *input.kind == automation::InputKind::pad_up;
        made.key = input.pad_button;
        return true;
    case automation::InputKind::finger_down:
        made.kind = MenuEvent::Kind::press;
        made.finger = true;
        return true;
    case automation::InputKind::finger_up:
        made.kind = MenuEvent::Kind::release;
        made.finger = true;
        return true;
    case automation::InputKind::finger_move:
        made.kind = MenuEvent::Kind::move;
        made.finger = true;
        return true;
    case automation::InputKind::wheel:
        if (input.from_touch_pointer)
            return false;
        made.kind = MenuEvent::Kind::wheel;
        made.notches = input.wheel_turn;
        return true;
    case automation::InputKind::pointer_move:
        if (input.from_touch_pointer)
            return false;
        made.kind = MenuEvent::Kind::move;
        return true;
    case automation::InputKind::button_down:
    case automation::InputKind::button_up:
        made.right = input.chord.button == SDL_BUTTON_RIGHT;
        made.middle = input.chord.button == SDL_BUTTON_MIDDLE;
        if ((!made.right && !made.middle && input.chord.button != SDL_BUTTON_LEFT) ||
            input.from_touch_pointer)
            return false;
        made.kind = *input.kind == automation::InputKind::button_down ? MenuEvent::Kind::press
                                                                      : MenuEvent::Kind::release;
        made.double_click = input.chord.clicks == 2;
        return true;
    case automation::InputKind::key_down:
    case automation::InputKind::key_up:
        made.system = (input.chord.modifiers & keys::alt) != 0;
        made.shift = (input.chord.modifiers & keys::shift) != 0;
        made.key = static_cast<int32_t>(input.chord.key_code);
        made.scancode = input.chord.scancode;
        made.primary = (input.chord.modifiers & (keys::ctrl | keys::meta)) != 0;
        made.settings_shortcut =
            input.chord.key_code == static_cast<uint32_t>(SDLK_COMMA) && made.primary;
        made.repeat = *input.kind == automation::InputKind::key_down && input.chord.repeat;
        made.kind = *input.kind == automation::InputKind::key_down ? MenuEvent::Kind::key
                                                                   : MenuEvent::Kind::key_up;
        return made.system || made.key != 0;
    case automation::InputKind::text:
        made.kind = MenuEvent::Kind::text;
        made.text = input.text;
        return !made.text.empty();
    }
    return false;
}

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
    oa::app::InputEvent input;
    // Waiting for vertical sync has already spent part or all of this
    // interval. Still drain input when the next frame is due.
    if (parts_->last_present) {
        const auto spent = SDL_NS_TO_MS(SDL_GetTicksNS() - parts_->last_present);
        wait_ms = spent >= wait_ms ? 0 : wait_ms - static_cast<uint32_t>(spent);
    }
    bool waiting = parts_->game.poll(event, input, static_cast<int>(wait_ms));
    while (waiting) {
        if (oa::app::take_full_screen_event(parts_->window, parts_->full_screen, event)) {
            // Alt+Enter goes no further: neither a menu nor a battle sees it.
        } else if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
            open = false;
        } else if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
            parts_->game.open_pad(event.gdevice.which);
        } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            parts_->game.close_pad(event.gdevice.which);
        } else if (parts_->game.take_render(event)) {
            parts_->remake();
        } else {
            MenuEvent made;
            made.focused = SDL_GetKeyboardFocus() == parts_->window;
            if (parts_->game.place_points(input, event) && menu_from_input(input, made)) {
                if (input.window)
                    parts_->pointer_at = *input.window;
                events.push_back(made);
            }
        }
        waiting = parts_->game.poll(event, input, 0);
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

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Device events as SDL events: what the events of an input request
// (input_events.hpp) become in a game's window, with the keys, buttons,
// fingers and pointer they hold, ready to be pushed onto SDL's event queue.
// Any game with an SDL window can use it; it reads no game.
#pragma once

#include "input_events.hpp"

#include "oa/app/shell/canvas_placement.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace oa::app::automation {

/// SDL's dummy display has no touch hardware. This is the one screen ID
/// shared by the scripted event producer and the game's touch dispatcher.
/// Returns zero for every driver which must supply a real screen.
[[nodiscard]] SDL_TouchID virtual_touch_screen() noexcept;

/// A modifier key and the modifier bit an event carries while it is down.
struct ModifierKey {
    SDL_Scancode scancode{}; ///< the key
    SDL_Keymod modifier{};   ///< its bit
};

/// The modifier keys, each with its bit.
inline constexpr ModifierKey kModifierKeys[] = {
    {SDL_SCANCODE_LSHIFT, SDL_KMOD_LSHIFT},
    {SDL_SCANCODE_RSHIFT, SDL_KMOD_RSHIFT},
    {SDL_SCANCODE_LCTRL, SDL_KMOD_LCTRL},
    {SDL_SCANCODE_RCTRL, SDL_KMOD_RCTRL},
    {SDL_SCANCODE_LALT, SDL_KMOD_LALT},
    {SDL_SCANCODE_RALT, SDL_KMOD_RALT},
    {SDL_SCANCODE_LGUI, SDL_KMOD_LGUI},
    {SDL_SCANCODE_RGUI, SDL_KMOD_RGUI},
};

/// A finger's pressure while it touches the screen.
inline constexpr float kFingerPressure = 1.0F;

/// What the endpoint holds down and where its pointer is: the devices the
/// client drives, kept between its requests.
struct HeldDevices {
    std::array<bool, scancode_limit> keys{};          ///< by scancode
    std::array<bool, SDL_GAMEPAD_BUTTON_COUNT> pad{}; ///< by gamepad button
    SDL_MouseButtonFlags buttons{};                   ///< SDL_BUTTON_MASK bits
    bool pointer_known{};                             ///< an event has placed the pointer
    float pointer_x{};                          ///< the pointer's column, in window coordinates
    float pointer_y{};                          ///< the pointer's row, in window coordinates
    std::array<bool, max_finger + 1> fingers{}; ///< the fingers on the screen
    std::array<float, max_finger + 1>
        finger_x{}; ///< each finger's column, 0 to 1 across the window
    std::array<float, max_finger + 1> finger_y{}; ///< each finger's row, 0 to 1 down the window

    /// Returns the modifier bits of the modifier keys held.
    ///
    /// @return SDL_Keymod bits
    [[nodiscard]] SDL_Keymod modifiers() const noexcept {
        uint32_t bits = 0;
        for (const ModifierKey& key : kModifierKeys)
            if (keys[key.scancode])
                bits |= key.modifier;
        return static_cast<SDL_Keymod>(bits);
    }

    /// Tells whether anything is held down: a key, a button or a finger.
    ///
    /// @return true when something is
    [[nodiscard]] bool any() const noexcept {
        const auto down = [](bool held) { return held; };
        return buttons != 0 || std::any_of(keys.begin(), keys.end(), down) ||
               std::any_of(fingers.begin(), fingers.end(), down) ||
               std::any_of(pad.begin(), pad.end(), down);
    }
};

/// One SDL event an input request's event becomes, and what it holds down.
struct Step {
    SDL_Event event{};
    std::string text;     ///< a text event's characters, which the event points at once pushed
    bool pushed{true};    ///< false for text while the game takes none: it goes nowhere
    bool holds_key{};     ///< the step holds a key down or lets it go
    bool holds_buttons{}; ///< the step changes the buttons held
};

/// Returns SDL's number for a pointer button.
///
/// @param button the button
/// @return SDL_BUTTON_LEFT, SDL_BUTTON_MIDDLE or SDL_BUTTON_RIGHT
inline uint8_t sdl_button(PointerButton button) noexcept {
    switch (button) {
    case PointerButton::left:
        return SDL_BUTTON_LEFT;
    case PointerButton::middle:
        return SDL_BUTTON_MIDDLE;
    case PointerButton::right:
        return SDL_BUTTON_RIGHT;
    }
    return SDL_BUTTON_LEFT;
}

/// Makes the SDL events of an input request's events, without pushing them.
class StepMaker {
  public:

    /// Starts from what the endpoint holds now.
    ///
    /// @param placement where the window shows the canvas
    /// @param held what the endpoint holds now
    /// @param cursor_x the game's pointer, canvas column, for a pointer not yet placed
    /// @param cursor_y the game's pointer, canvas row
    StepMaker(
        const WindowPlacement& placement,
        const HeldDevices& held,
        int32_t cursor_x,
        int32_t cursor_y
    )
        : placement_(placement), held_(held) {
        if (!held_.pointer_known && canvas_to_window(
                                        placement_,
                                        static_cast<float>(cursor_x),
                                        static_cast<float>(cursor_y),
                                        held_.pointer_x,
                                        held_.pointer_y
                                    ))
            held_.pointer_known = true;
    }

    /// Makes one event's SDL event.
    ///
    /// @param event the request's event
    /// @param touch the touch screen the fingers are on
    /// @param text_taken the game takes typed text now
    /// @return false when its point cannot be placed in the window
    bool make(const InputEvent& event, SDL_TouchID touch, bool text_taken) {
        Step step;
        SDL_Event& made = step.event;
        // Clear the whole union. A stray SDL_TOUCH_MOUSEID makes the game
        // discard a scripted click as a duplicate of a finger press.
        SDL_zero(made);
        const uint64_t now = SDL_GetTicksNS();
        switch (event.kind) {
        case InputKind::key_down:
        case InputKind::key_up: {
            const bool down = event.kind == InputKind::key_down;
            const auto scancode = static_cast<SDL_Scancode>(event.scancode);
            const bool repeat = down && held_.keys[event.scancode];
            held_.keys[event.scancode] = down;
            made.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            made.key.timestamp = now;
            made.key.windowID = placement_.window_id;
            made.key.scancode = scancode;
            made.key.key = event.keycode != 0
                               ? static_cast<SDL_Keycode>(event.keycode)
                               : SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
            // A modifier key's own event carries its bit, as the keyboard's do.
            made.key.mod = held_.modifiers();
            made.key.down = down;
            made.key.repeat = repeat;
            step.holds_key = true;
            break;
        }
        case InputKind::pad_down:
        case InputKind::pad_up: {
            static_assert(static_cast<int>(PadButton::a) == SDL_GAMEPAD_BUTTON_SOUTH);
            static_assert(static_cast<int>(PadButton::b) == SDL_GAMEPAD_BUTTON_EAST);
            static_assert(static_cast<int>(PadButton::start) == SDL_GAMEPAD_BUTTON_START);
            static_assert(static_cast<int>(PadButton::lb) == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
            static_assert(static_cast<int>(PadButton::rb) == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
            static_assert(static_cast<int>(PadButton::up) == SDL_GAMEPAD_BUTTON_DPAD_UP);
            static_assert(static_cast<int>(PadButton::down) == SDL_GAMEPAD_BUTTON_DPAD_DOWN);
            static_assert(static_cast<int>(PadButton::left) == SDL_GAMEPAD_BUTTON_DPAD_LEFT);
            static_assert(static_cast<int>(PadButton::right) == SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
            const bool down = event.kind == InputKind::pad_down;
            made.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
            made.gbutton.timestamp = now;
            // Virtual pad events have no physical controller instance.
            made.gbutton.which = 0;
            made.gbutton.button = static_cast<uint8_t>(event.pad);
            made.gbutton.down = down;
            held_.pad[made.gbutton.button] = down;
            break;
        }
        case InputKind::text:
            made.type = SDL_EVENT_TEXT_INPUT;
            made.text.timestamp = now;
            made.text.windowID = placement_.window_id;
            step.text = event.text;
            // SDL types text only while a field takes it; a key pressed on
            // a menu types nothing.
            step.pushed = text_taken;
            break;
        case InputKind::pointer_move: {
            const float before_x = held_.pointer_x;
            const float before_y = held_.pointer_y;
            if (!place_pointer(event))
                return false;
            made.type = SDL_EVENT_MOUSE_MOTION;
            made.motion.timestamp = now;
            made.motion.windowID = placement_.window_id;
            made.motion.state = held_.buttons;
            made.motion.x = held_.pointer_x;
            made.motion.y = held_.pointer_y;
            made.motion.xrel = held_.pointer_x - before_x;
            made.motion.yrel = held_.pointer_y - before_y;
            break;
        }
        case InputKind::button_down:
        case InputKind::button_up: {
            if (event.has_point && !place_pointer(event))
                return false;
            const bool down = event.kind == InputKind::button_down;
            const uint8_t button = sdl_button(event.button);
            if (down)
                held_.buttons |= SDL_BUTTON_MASK(button);
            else
                held_.buttons &= ~SDL_BUTTON_MASK(button);
            made.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            made.button.timestamp = now;
            made.button.windowID = placement_.window_id;
            made.button.button = button;
            made.button.down = down;
            made.button.clicks = event.clicks;
            made.button.x = held_.pointer_x;
            made.button.y = held_.pointer_y;
            step.holds_buttons = true;
            break;
        }
        case InputKind::wheel:
            if (event.has_point && !place_pointer(event))
                return false;
            made.type = SDL_EVENT_MOUSE_WHEEL;
            made.wheel.timestamp = now;
            made.wheel.windowID = placement_.window_id;
            made.wheel.x = static_cast<float>(event.wheel_x);
            made.wheel.y = static_cast<float>(event.wheel_y);
            made.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
            made.wheel.mouse_x = held_.pointer_x;
            made.wheel.mouse_y = held_.pointer_y;
            break;
        case InputKind::finger_down:
        case InputKind::finger_move:
        case InputKind::finger_up: {
            float x = 0.0F;
            float y = 0.0F;
            int width = 0;
            int height = 0;
            if (!window_point(event, x, y) || placement_.window == nullptr ||
                !SDL_GetWindowSize(placement_.window, &width, &height) || width <= 0 || height <= 0)
                return false;
            const float across = x / static_cast<float>(width);
            const float down = y / static_cast<float>(height);
            const bool touching = event.kind != InputKind::finger_up;
            made.type = event.kind == InputKind::finger_down ? SDL_EVENT_FINGER_DOWN
                        : event.kind == InputKind::finger_up ? SDL_EVENT_FINGER_UP
                                                             : SDL_EVENT_FINGER_MOTION;
            made.tfinger.timestamp = now;
            made.tfinger.touchID = touch;
            // SDL's finger ids are never 0.
            made.tfinger.fingerID = static_cast<SDL_FingerID>(event.finger) + 1;
            made.tfinger.x = across;
            made.tfinger.y = down;
            if (held_.fingers[event.finger]) {
                made.tfinger.dx = across - held_.finger_x[event.finger];
                made.tfinger.dy = down - held_.finger_y[event.finger];
            }
            made.tfinger.pressure = touching ? kFingerPressure : 0.0F;
            made.tfinger.windowID = placement_.window_id;
            held_.fingers[event.finger] = touching;
            held_.finger_x[event.finger] = across;
            held_.finger_y[event.finger] = down;
            break;
        }
        case InputKind::pad_stick:
            // Not an SDL event. A headless Kingdoms run reads the sticks
            // itself. A window, and Total Annihilation, leave them unread.
            return true;
        }
        steps_.push_back(std::move(step));
        return true;
    }

    /// Returns the events made.
    ///
    /// @return the steps, in order
    [[nodiscard]] std::vector<Step>& steps() noexcept { return steps_; }

    /// Returns what the endpoint holds once the events have been taken.
    ///
    /// @return the devices
    [[nodiscard]] const HeldDevices& held() const noexcept { return held_; }

  private:

    /// Finds an event's point in window coordinates.
    ///
    /// @param event the event, with its point
    /// @param[out] x the column
    /// @param[out] y the row
    /// @return false when the point cannot be placed
    bool window_point(const InputEvent& event, float& x, float& y) const {
        if (event.space == PointSpace::window) {
            // The window's own pixels, as hello gives its size.
            x = static_cast<float>(event.x) / placement_.density;
            y = static_cast<float>(event.y) / placement_.density;
            return true;
        }
        return canvas_to_window(
            placement_, static_cast<float>(event.x), static_cast<float>(event.y), x, y
        );
    }

    /// Moves the endpoint's pointer to an event's point.
    ///
    /// @param event the event, with its point
    /// @return false when the point cannot be placed
    bool place_pointer(const InputEvent& event) {
        float x = 0.0F;
        float y = 0.0F;
        if (!window_point(event, x, y))
            return false;
        held_.pointer_x = x;
        held_.pointer_y = y;
        held_.pointer_known = true;
        return true;
    }

    const WindowPlacement& placement_;
    HeldDevices held_;
    std::vector<Step> steps_;
};

/// The devices a file of input steps drives in a game's window: each step's
/// events go onto SDL's queue, so they take the way a device's do.
class ScriptedDevices {
  public:

    /// Pushes a step's events.
    ///
    /// @param window the game's window
    /// @param renderer its renderer, whose presentation places the points
    /// @param events the events, in order
    /// @return empty when all were pushed; otherwise why one was not
    [[nodiscard]] std::string
    push(SDL_Window* window, SDL_Renderer* renderer, const std::vector<InputEvent>& events);

  private:

    HeldDevices held_{};
    /// The characters of the step's text events, which SDL's queue points at
    /// until the game has taken them.
    std::deque<std::string> typed_{};
};

} // namespace oa::app::automation

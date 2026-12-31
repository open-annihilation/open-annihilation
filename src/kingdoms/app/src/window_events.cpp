// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms window's events: SDL's events taken into the menu's, the
// pads that come and go, and the device events an input file pushes.

#include "window_parts.hpp"

#include "device_events.hpp"
#include "game_sound.hpp"

#include "oa/app/package_install/inbox.hpp"
#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/game_window.hpp"
#include "oa/platform/files.hpp"

#include "input_events.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/input.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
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
    made.finger_id = input.finger_id;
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
        made.clicks = input.chord.clicks;
        made.double_click = made.clicks == 2;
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
    case automation::InputKind::pad_stick:
        return false;
    }
    return false;
}

/// The mouse move a pad's placement of the system pointer makes, in the window's pixels.
bool placed_pointer_motion(bool& drop, float warp_x, float warp_y, const SDL_Event& event) {
    if (!drop || event.type != SDL_EVENT_MOUSE_MOTION || event.motion.timestamp != 0)
        return false;
    const float dx = event.motion.x - warp_x;
    const float dy = event.motion.y - warp_y;
    if (!(dx > -0.5f && dx < 0.5f && dy > -0.5f && dy < 0.5f))
        return false;
    drop = false;
    return true;
}

bool Window::pump(uint32_t wait_ms, std::vector<MenuEvent>& events, bool* close) {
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
    const auto take_full_screen = [&] {
        auto& full_screen = parts_->full_screen;
        if (!switches_full_screen)
            return oa::app::take_full_screen_event(parts_->window, full_screen, event);
        const bool chord = event.type == SDL_EVENT_KEY_DOWN && switches_full_screen(input.chord);
        const bool taken = oa::app::take_full_screen_event(
            parts_->window, full_screen, event, chord && !event.key.repeat
        );
        // A chord held since before the window heard keys repeats without a first press.
        return taken || chord;
    };
    bool waiting = parts_->game.poll(event, input, static_cast<int>(wait_ms));
    while (waiting) {
        if (take_full_screen()) {
            // The switch's chord goes no further: neither a menu nor a battle sees it.
        } else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED || event.type == SDL_EVENT_QUIT) {
            // A system quit also ends unattended runs, where nobody can answer.
            if (event.type == SDL_EVENT_QUIT) {
                const auto* driver = SDL_GetCurrentVideoDriver();
                if (!parts_->window || (SDL_GetWindowFlags(parts_->window) & SDL_WINDOW_HIDDEN) ||
                    (driver && std::string_view(driver) == "dummy")) {
                    open = false;
                    break;
                }
            }
            if (close)
                *close = true;
            else
                open = false;
        } else if (event.type == SDL_EVENT_TERMINATING) {
            open = false;
        } else if (event.type == SDL_EVENT_FINGER_CANCELED) {
            parts_->taps.reset();
        } else if (
            event.type == SDL_EVENT_WINDOW_FOCUS_LOST || event.type == SDL_EVENT_WINDOW_FOCUS_GAINED
        ) {
            const bool focused = event.type == SDL_EVENT_WINDOW_FOCUS_GAINED;
            if (!focused)
                parts_->taps.reset();
            parts_->focus_note = focused;
            if (sound)
                sound->focus(focused);
        } else if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
            parts_->game.open_pad(event.gdevice.which);
        } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            parts_->game.close_pad(event.gdevice.which);
        } else if (event.type == SDL_EVENT_KEYMAP_CHANGED) {
            parts_->keyboard_changed = true;
        } else if (event.type == SDL_EVENT_DROP_FILE && event.drop.data != nullptr) {
            const auto file = oa::platform::path_from_utf8(event.drop.data);
            namespace install = oa::app::package_install;
            if (install::opens_file(file) || install::opens_replay(file))
                install::post_opened_file(file);
        } else if (
            placed_pointer_motion(parts_->drop_warp, parts_->warp_x, parts_->warp_y, event)
        ) {
            // The pad moved the system pointer. That report is not the player's.
        } else if (parts_->game.take_render(event)) {
            parts_->remake();
        } else {
            MenuEvent made;
            made.focused = SDL_GetKeyboardFocus() == parts_->window;
            if (parts_->game.place_points(input, event) && menu_from_input(input, made)) {
                made.num_lock =
                    event.type == SDL_EVENT_KEY_DOWN && (event.key.mod & SDL_KMOD_NUM) != 0;
                if (made.finger) {
                    namespace gestures = oa::ui::touch_gestures;
                    using Phase = gestures::FingerPhase;
                    const auto phase = made.kind == MenuEvent::Kind::press     ? Phase::down
                                       : made.kind == MenuEvent::Kind::release ? Phase::up
                                                                               : Phase::move;
                    if (phase == Phase::down)
                        parts_->taps.set_thresholds({.px_per_point = canvas().density});
                    const gestures::FingerSample sample{
                        {event.tfinger.touchID, made.finger_id},
                        static_cast<float>(made.window_x),
                        static_cast<float>(made.window_y),
                        event.tfinger.timestamp
                    };
                    const auto batch = parts_->taps.finger(phase, sample);
                    if (batch.count && batch.items[0].taps)
                        made.clicks = batch.items[0].taps;
                }
                if (input.window)
                    parts_->pointer_at = *input.window;
                events.push_back(made);
            }
        }
        waiting = parts_->game.poll(event, input, 0);
    }
    return open;
}

bool Window::take_keyboard_change() {
    return std::exchange(parts_->keyboard_changed, false);
}

bool Window::take_focus_change(bool& focused) {
    if (!parts_->focus_note)
        return false;
    focused = *parts_->focus_note;
    parts_->focus_note.reset();
    return true;
}

void Window::hold_pointer(bool hold) {
    SDL_Window* window = parts_->window;
    if (window == nullptr)
        return;
    if (!hold) {
        std::ignore = SDL_SetWindowMouseRect(window, nullptr);
        std::ignore = SDL_SetWindowMouseGrab(window, false);
        return;
    }
    int width = 0;
    int height = 0;
    if (!SDL_GetWindowSize(window, &width, &height) || width < 2 || height < 2) {
        std::ignore = SDL_SetWindowMouseRect(window, nullptr);
        std::ignore = SDL_SetWindowMouseGrab(window, false);
        return;
    }
    // Asked every frame: a change of the window's state clears a grab.
    const SDL_Rect bounds{0, 0, width, height};
    std::ignore = SDL_SetWindowMouseRect(window, &bounds);
    std::ignore = SDL_SetWindowMouseGrab(window, true);
}

Window::PointerPlace Window::pointer_place() const {
    PointerPlace place;
    SDL_Window* window = parts_->window;
    if (window == nullptr)
        return place;
    int width = 0;
    int height = 0;
    if (!SDL_GetWindowSize(window, &width, &height) || width < 2 || height < 2)
        return place;
    float x = 0.0F;
    float y = 0.0F;
    std::ignore = SDL_GetMouseState(&x, &y);
    float global_x = 0.0F;
    float global_y = 0.0F;
    std::ignore = SDL_GetGlobalMouseState(&global_x, &global_y);
    int origin_x = 0;
    int origin_y = 0;
    std::ignore = SDL_GetWindowPosition(window, &origin_x, &origin_y);
    const float desktop_x = global_x - static_cast<float>(origin_x);
    const float desktop_y = global_y - static_cast<float>(origin_y);
    const float right = static_cast<float>(width - 1);
    const float bottom = static_cast<float>(height - 1);
    place.valid = true;
    place.x = x;
    place.y = y;
    place.width = static_cast<float>(width);
    place.height = static_cast<float>(height);
    if (desktop_x < 0.0F)
        place.past_x = desktop_x;
    else if (desktop_x > right)
        place.past_x = desktop_x - right;
    if (desktop_y < 0.0F)
        place.past_y = desktop_y;
    else if (desktop_y > bottom)
        place.past_y = desktop_y - bottom;
    return place;
}

bool Window::input_focus() const {
    return parts_->window != nullptr &&
           (SDL_GetWindowFlags(parts_->window) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

std::string Window::push(const std::vector<oa::app::automation::InputEvent>& events) {
    Parts& parts = *parts_;
    return parts.scripted.push(parts.window, parts.host.renderer(), events);
}

} // namespace oa::kingdoms::app

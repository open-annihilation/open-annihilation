// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The numpad pointer's synthetic mouse. It never warps the system's cursor:
// the events carry pointer_keys_mouse_id, as the pad's carry pad_mouse_id.

#include "oa/app/runtime.hpp"

#include "pad_state.hpp"

#include "oa/ui/key_bindings/pointer_events.hpp"

#include <SDL3/SDL.h>

namespace oa::app {

void Runtime::emit_pointer_keys_step(
    oa::ui::key_bindings::PointerStep step, float& x, float& y, bool& known, uint32_t& buttons
) {
    const auto size = PadAccess::canvas(*this);
    const auto send = [&](SDL_Event& event) {
        bool running = true;
        dispatch_event(event, running);
        if (!running)
            exit_requested_ = true;
    };
    const auto send_motion = [&](const oa::ui::key_bindings::PointerKeysMotion& motion) {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.timestamp = motion.time_ns;
        event.motion.windowID = motion.window_id;
        event.motion.which = motion.which;
        event.motion.state = motion.buttons;
        event.motion.x = motion.x;
        event.motion.y = motion.y;
        send(event);
    };
    const auto send_click = [&](const oa::ui::key_bindings::PointerKeysClick& click) {
        SDL_Event event{};
        event.type = click.down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.timestamp = click.time_ns;
        event.button.windowID = click.window_id;
        event.button.which = click.which;
        event.button.button = click.button;
        event.button.down = click.down;
        event.button.clicks = click.clicks;
        event.button.x = click.x;
        event.button.y = click.y;
        send(event);
    };
    oa::ui::key_bindings::emit_pointer_keys_step(
        step,
        x,
        y,
        known,
        buttons,
        pointer_x_,
        pointer_y_,
        size.x,
        size.y,
        0,
        pointer_keys_mouse_id,
        SDL_GetTicksNS(),
        options_.trace_input,
        send_motion,
        send_click
    );
}

} // namespace oa::app

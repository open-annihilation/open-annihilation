// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GameWindow's event translation: one key, one text, left, middle and right
// buttons, one wheel, one finger and one pad through SDL_PushEvent and poll;
// a fractional wheel keeps the float and notch_sign still a whole notch; a
// touch-mouse event sets from_touch_pointer; both points from place_points;
// one key and one click arrive the same through input_from_script and poll; and
// a player's window is never smaller than OA's smallest dialog, 480x324.
#include "oa/app/shell/game_window.hpp"

#include "input_events.hpp"

#include "oa/test/check.hpp"

#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/input.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <string>

namespace {

namespace app = oa::app;
namespace automation = oa::app::automation;
namespace keys = oa::ui::key_bindings;

app::WindowStart test_start() {
    app::WindowStart start;
    start.width = 640;
    start.height = 480;
    return start;
}

app::OpenRequest test_open() {
    app::OpenRequest request;
    request.flags = app::game_window_flags(false, false);
    return request;
}

bool push(SDL_Event event) {
    return SDL_PushEvent(&event);
}

bool poll_kind(
    app::GameWindow& window, SDL_Event& event, app::InputEvent& input, automation::InputKind kind
) {
    while (window.poll(event, input, 0)) {
        if (input.kind == kind)
            return true;
    }
    return false;
}

SDL_Event key_down(SDL_Keycode key, SDL_Scancode scan, SDL_Keymod mod) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = key;
    event.key.scancode = scan;
    event.key.mod = mod;
    event.key.down = true;
    return event;
}

SDL_Event mouse_button(Uint8 button, bool down, float x, float y, Uint8 clicks, SDL_MouseID which) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.button = button;
    event.button.down = down;
    event.button.x = x;
    event.button.y = y;
    event.button.clicks = clicks;
    event.button.which = which;
    return event;
}

void drain(app::GameWindow& window) {
    SDL_Event event{};
    app::InputEvent input;
    while (window.poll(event, input, 0)) {
    }
}

/// Opens a window of a size as a game does, asks it to be 200x150 and returns
/// the size it is then.
///
/// @param width the width it opens at
/// @param height the height it opens at
/// @param named true when --resolution names that size
/// @param own the size the game opens at when nothing is stored
/// @return the window's size
SDL_Point dragged_small(
    int width, int height, bool named, oa::ui::engine_settings::ScreenSize own = {640, 480}
) {
    app::WindowStart start;
    start.width = width;
    start.height = height;
    app::OpenRequest request = test_open();
    request.place.emplace();
    request.place->request.fallback = own;
    if (named)
        request.place->request.resolution = {width, height};
    app::GameWindow window;
    window.open("test", start, request);
    SDL_Point size{};
    OA_CHECK(SDL_GetWindowSize(window.window(), &size.x, &size.y));
    if (named)
        OA_CHECK(size.x == width && size.y == height);
    OA_CHECK(SDL_SetWindowSize(window.window(), 200, 150));
    OA_CHECK(SDL_SyncWindow(window.window()));
    OA_CHECK(SDL_GetWindowSize(window.window(), &size.x, &size.y));
    window.close();
    app::set_window_place_watcher(nullptr);
    return size;
}

void test_smallest_window() {
    const SDL_Point player = dragged_small(640, 480, false);
    OA_CHECK(player.x == 480 && player.y == 324);
    // One an earlier version left smaller opens at it.
    const SDL_Point left = dragged_small(360, 240, false);
    OA_CHECK(left.x == 480 && left.y == 324);
    // --resolution opens smaller, and the window goes no smaller than that.
    const SDL_Point named = dragged_small(360, 400, true);
    OA_CHECK(named.x == 360 && named.y == 324);
    // A game whose own window is smaller still keeps that size.
    const SDL_Point tiny = dragged_small(210, 160, false, {210, 160});
    OA_CHECK(tiny.x == 210 && tiny.y == 160);
}

void test_closed_poll_leaves_queue() {
    app::GameWindow closed;
    SDL_Event event{};
    app::InputEvent input;
    OA_CHECK(push(key_down(SDLK_A, SDL_SCANCODE_A, SDL_KMOD_NONE)));
    OA_CHECK(!closed.poll(event, input, 0));
    OA_CHECK(!input.kind);
    app::GameWindow window;
    window.open("test", test_start(), test_open());
    OA_CHECK(window.poll(event, input, 0));
    OA_CHECK(input.kind == automation::InputKind::key_down);
    OA_CHECK(input.chord.key_code == static_cast<uint32_t>(SDLK_A));
    window.close();
}

void test_poll_kinds(app::GameWindow& window) {
    drain(window);
    const SDL_WindowID id = SDL_GetWindowID(window.window());
    SDL_Event event{};
    app::InputEvent input;

    SDL_Event escape = key_down(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, SDL_KMOD_LSHIFT);
    escape.key.windowID = id;
    OA_CHECK(push(escape));
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::key_down));
    OA_CHECK(input.kind == automation::InputKind::key_down);
    OA_CHECK(input.chord.kind == keys::InputKind::key);
    OA_CHECK(input.chord.down);
    OA_CHECK(input.chord.scancode == static_cast<uint16_t>(SDL_SCANCODE_ESCAPE));
    OA_CHECK(input.chord.key_code == static_cast<uint32_t>(SDLK_ESCAPE));
    OA_CHECK((input.chord.modifiers & keys::shift) != 0);
    OA_CHECK(!input.frame);
    OA_CHECK(!input.window);

    window.text_input(true);
    drain(window);
    const std::string typed = "Hi";
    SDL_Event text{};
    text.type = SDL_EVENT_TEXT_INPUT;
    text.text.windowID = id;
    text.text.text = typed.c_str();
    OA_CHECK(push(text));
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::text));
    OA_CHECK(input.kind == automation::InputKind::text);
    OA_CHECK(input.text == typed);
    window.text_input(false);
    drain(window);

    SDL_Event left = mouse_button(SDL_BUTTON_LEFT, true, 10.0F, 20.0F, 1, 0);
    left.button.windowID = id;
    OA_CHECK(push(left));
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::button_down));
    OA_CHECK(input.kind == automation::InputKind::button_down);
    OA_CHECK(input.chord.button == SDL_BUTTON_LEFT);
    OA_CHECK(input.chord.down);
    OA_CHECK(!input.from_touch_pointer);

    drain(window);
    SDL_Event middle = mouse_button(SDL_BUTTON_MIDDLE, true, 11.0F, 21.0F, 1, 0);
    middle.button.windowID = id;
    OA_CHECK(push(middle));
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::button_down));
    OA_CHECK(input.kind == automation::InputKind::button_down);
    OA_CHECK(input.chord.button == SDL_BUTTON_MIDDLE);

    drain(window);
    SDL_Event right = mouse_button(SDL_BUTTON_RIGHT, false, 12.0F, 22.0F, 2, 0);
    right.button.windowID = id;
    OA_CHECK(push(right));
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::button_up));
    OA_CHECK(input.kind == automation::InputKind::button_up);
    OA_CHECK(input.chord.button == SDL_BUTTON_RIGHT);
    OA_CHECK(input.chord.clicks == 2);
    OA_CHECK(!input.chord.down);

    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.windowID = id;
    wheel.wheel.x = 0.0F;
    wheel.wheel.y = 1.0F;
    wheel.wheel.mouse_x = 40.0F;
    wheel.wheel.mouse_y = 50.0F;
    drain(window);
    OA_CHECK(push(wheel));
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::wheel));
    OA_CHECK(input.kind == automation::InputKind::wheel);
    OA_CHECK(input.chord.wheel_y == 1);
    OA_CHECK(input.wheel_turn == 1.0F);

    SDL_Event finger{};
    finger.type = SDL_EVENT_FINGER_DOWN;
    finger.tfinger.windowID = id;
    finger.tfinger.x = 0.25F;
    finger.tfinger.y = 0.5F;
    finger.tfinger.touchID = 1;
    finger.tfinger.fingerID = 1;
    finger.tfinger.pressure = 1.0F;
    drain(window);
    OA_CHECK(push(finger));
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::finger_down));
    OA_CHECK(input.kind == automation::InputKind::finger_down);
    OA_CHECK(input.finger);
    OA_CHECK(input.finger_id == 1);

    SDL_Event pad{};
    pad.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    pad.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    pad.gbutton.which = 7;
    drain(window);
    OA_CHECK(push(pad));
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::pad_down));
    OA_CHECK(input.kind == automation::InputKind::pad_down);
    OA_CHECK(input.pad_button == static_cast<uint8_t>(SDL_GAMEPAD_BUTTON_SOUTH));
    OA_CHECK(input.joystick_id == 7);
}

void test_fractional_wheel(app::GameWindow& window) {
    drain(window);
    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.y = 0.5F;
    OA_CHECK(push(wheel));
    SDL_Event event{};
    app::InputEvent input;
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::wheel));
    OA_CHECK(input.wheel_turn == 0.5F);
    OA_CHECK(input.chord.wheel_y == 1);
}

void test_touch_mouse(app::GameWindow& window) {
    drain(window);
    OA_CHECK(push(mouse_button(SDL_BUTTON_LEFT, true, 8.0F, 9.0F, 1, SDL_TOUCH_MOUSEID)));
    SDL_Event event{};
    app::InputEvent input;
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::button_down));
    OA_CHECK(input.from_touch_pointer);
    OA_CHECK(input.kind == automation::InputKind::button_down);
}

void test_place_points(app::GameWindow& window) {
    drain(window);
    OA_CHECK(window.set_presented_frame(oa::app::render_policy::MenuScaling::unfiltered, 320, 240));
    // SDL converts only an event that names the renderer's window.
    SDL_Event press = mouse_button(SDL_BUTTON_LEFT, true, 81.0F, 60.0F, 1, 0);
    press.button.windowID = SDL_GetWindowID(window.window());
    OA_CHECK(push(press));
    SDL_Event event{};
    app::InputEvent input;
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::button_down));
    OA_CHECK(!input.frame);
    OA_CHECK(!input.window);
    OA_CHECK(window.place_points(input, event));
    OA_CHECK(input.window);
    OA_CHECK(input.window->x == 81);
    OA_CHECK(input.window->y == 60);
    // The window shows the frame at twice its size: 40.5 is cut to 40.
    OA_CHECK(input.frame);
    OA_CHECK(input.frame->x == 40);
    OA_CHECK(input.frame->y == 30);

    // A key has no pointer: it converts, and gets neither point.
    drain(window);
    OA_CHECK(push(key_down(SDLK_C, SDL_SCANCODE_C, SDL_KMOD_NONE)));
    OA_CHECK(poll_kind(window, event, input, automation::InputKind::key_down));
    OA_CHECK(window.place_points(input, event));
    OA_CHECK(!input.window);
    OA_CHECK(!input.frame);

    // A window that is not open places nothing.
    app::GameWindow closed;
    app::InputEvent unplaced;
    SDL_Event click = mouse_button(SDL_BUTTON_LEFT, true, 5.0F, 6.0F, 1, 0);
    OA_CHECK(!closed.place_points(unplaced, click));
    OA_CHECK(!unplaced.window);
    OA_CHECK(!unplaced.frame);
}

void test_script_matches_poll(app::GameWindow& window) {
    drain(window);
    OA_CHECK(push(key_down(SDLK_B, SDL_SCANCODE_B, SDL_KMOD_NONE)));
    SDL_Event event{};
    app::InputEvent polled;
    OA_CHECK(poll_kind(window, event, polled, automation::InputKind::key_down));
    automation::InputEvent scripted_key;
    scripted_key.kind = automation::InputKind::key_down;
    scripted_key.scancode = static_cast<uint32_t>(SDL_SCANCODE_B);
    scripted_key.keycode = static_cast<uint32_t>(SDLK_B);
    const app::InputEvent from_script = app::input_from_script(scripted_key);
    OA_CHECK(from_script.kind == polled.kind);
    OA_CHECK(from_script.chord.kind == polled.chord.kind);
    OA_CHECK(from_script.chord.down == polled.chord.down);
    OA_CHECK(from_script.chord.scancode == polled.chord.scancode);
    OA_CHECK(from_script.chord.key_code == polled.chord.key_code);

    drain(window);
    OA_CHECK(push(mouse_button(SDL_BUTTON_LEFT, true, 3.0F, 4.0F, 1, 0)));
    OA_CHECK(poll_kind(window, event, polled, automation::InputKind::button_down));
    automation::InputEvent scripted_click;
    scripted_click.kind = automation::InputKind::button_down;
    scripted_click.button = automation::PointerButton::left;
    scripted_click.clicks = 1;
    const app::InputEvent from_click = app::input_from_script(scripted_click);
    OA_CHECK(from_click.kind == polled.kind);
    OA_CHECK(from_click.chord.kind == polled.chord.kind);
    OA_CHECK(from_click.chord.down == polled.chord.down);
    OA_CHECK(from_click.chord.button == polled.chord.button);
    OA_CHECK(from_click.chord.clicks == polled.chord.clicks);

    automation::InputEvent scripted_finger;
    scripted_finger.kind = automation::InputKind::finger_move;
    scripted_finger.finger = 3;
    const app::InputEvent from_finger = app::input_from_script(scripted_finger);
    OA_CHECK(from_finger.finger && from_finger.finger_id == 3);
}

/// SDL's dummy driver has a US keyboard, and the map read from it types what
/// the built-in US one does.
void test_keyboard_in_use() {
    const auto read = app::keyboard_in_use();
    const auto us = oa::ui::key_bindings::KeyboardMap::us();
    int symbols = 0;
    for (uint16_t scancode = SDL_SCANCODE_A; scancode <= SDL_SCANCODE_SLASH; ++scancode) {
        // The key the US one leaves out, and those that print nothing.
        if (us.printed(scancode) == 0)
            continue;
        OA_CHECK(read.event_key_code(scancode) == us.event_key_code(scancode));
        OA_CHECK(read.printed(scancode) == us.printed(scancode));
        OA_CHECK(read.shifted(scancode) == us.shifted(scancode));
        symbols += read.shifted(scancode) != 0;
    }
    OA_CHECK(symbols == 21);
}

} // namespace

int main() {
    OA_CHECK(SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0"));
    OA_CHECK(SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0"));
    OA_CHECK(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD));
    test_keyboard_in_use();
    test_closed_poll_leaves_queue();
    test_smallest_window();
    app::GameWindow window;
    window.open("test", test_start(), test_open());
    OA_CHECK(window.is_open());
    test_poll_kinds(window);
    test_fractional_wheel(window);
    test_touch_mouse(window);
    test_place_points(window);
    test_script_matches_poll(window);
    window.close();
    SDL_Quit();
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window kept open from one part of the program to the next.
#include "oa/app/shell/kept_window.hpp"

#include "oa/app/shell/full_screen.hpp"

#include <array>
#include <tuple>
#include <utility>

namespace oa::app {
namespace {

/// The parked window and what was asked for the next that closes.
struct Kept {
    SDL_Window* window{};     ///< on the screen, held by no part of the program
    bool asked{};             ///< the next window to close is kept
    WaitingPicture picture{}; ///< what it shows meanwhile
};

Kept& kept() noexcept {
    static Kept state;
    return state;
}

/// Drops the presses, pointer moves and touches not read yet, so that one meant
/// for the part that ended does not press something in the next. A close, a file
/// opened with the game and a pad's arrival stay.
void drop_waiting_presses() noexcept {
    SDL_PumpEvents();
    // A key the player still holds is let go first, for the part that starts.
    SDL_ResetKeyboard();
    SDL_FlushEvents(SDL_EVENT_KEY_DOWN, SDL_EVENT_TEXT_INPUT);
    SDL_FlushEvents(SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_WHEEL);
    SDL_FlushEvents(SDL_EVENT_JOYSTICK_AXIS_MOTION, SDL_EVENT_JOYSTICK_BUTTON_UP);
    SDL_FlushEvents(SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_GAMEPAD_BUTTON_UP);
    SDL_FlushEvents(SDL_EVENT_FINGER_DOWN, SDL_EVENT_FINGER_CANCELED);
}

} // namespace

void keep_window(WaitingPicture picture) {
    kept().asked = true;
    kept().picture = std::move(picture);
}

const WaitingPicture& waiting_picture() noexcept {
    return kept().picture;
}

bool park_window(SDL_Window* window) noexcept {
    Kept& state = kept();
    if (!state.asked || window == nullptr || state.window != nullptr)
        return false;
    // The parked window's own hold on SDL's video, let go with the window.
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        return false;
    state.asked = false;
    state.window = window;
    std::ignore = SDL_StopTextInput(window);
    std::ignore = SDL_SetWindowRelativeMouseMode(window, false);
    std::ignore = SDL_SetWindowKeyboardGrab(window, false);
    std::ignore = SDL_SetWindowMinimumSize(window, 0, 0);
    release_pointer(window);
    std::ignore = SDL_ShowCursor();
    drop_waiting_presses();
    return true;
}

bool window_parked() noexcept {
    return kept().window != nullptr;
}

SDL_Window* take_parked_window(const char* title, SDL_WindowFlags flags) {
    Kept& state = kept();
    if (state.window == nullptr)
        return nullptr;
    const SDL_WindowFlags now = SDL_GetWindowFlags(state.window);
    constexpr SDL_WindowFlags fixed = SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if ((flags & SDL_WINDOW_HIDDEN) != 0 || (now & fixed) != (flags & fixed))
        return nullptr;
    SDL_Window* const window = std::exchange(state.window, nullptr);
    std::ignore = SDL_SetWindowTitle(window, title);
    const bool framed = (flags & SDL_WINDOW_BORDERLESS) == 0;
    if (framed != ((now & SDL_WINDOW_BORDERLESS) == 0))
        std::ignore = SDL_SetWindowBordered(window, framed);
    drop_waiting_presses();
    // The part that starts has its own hold on SDL's video by now.
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    return window;
}

void drop_parked_window() noexcept {
    Kept& state = kept();
    state.asked = false;
    state.picture = nullptr;
    if (state.window == nullptr)
        return;
    SDL_DestroyWindow(std::exchange(state.window, nullptr));
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    if (SDL_WasInit(0) == 0)
        SDL_Quit();
}

void quit_sdl(SDL_InitFlags held) noexcept {
    if (!window_parked()) {
        SDL_Quit();
        return;
    }
    // One subsystem may have been started more than once; SDL_Quit ends it
    // however often. A pad also holds the joysticks, so it goes first.
    constexpr std::array others{
        SDL_INIT_GAMEPAD,
        SDL_INIT_JOYSTICK,
        SDL_INIT_HAPTIC,
        SDL_INIT_SENSOR,
        SDL_INIT_CAMERA,
        SDL_INIT_AUDIO
    };
    for (const SDL_InitFlags subsystem : others)
        while (SDL_WasInit(subsystem) != 0)
            SDL_QuitSubSystem(subsystem);
    // The hold the part that ends took as it started; the window has its own.
    if (held != 0)
        SDL_QuitSubSystem(held);
    SDL_ResetHints();
}

} // namespace oa::app

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Screen size applied at once: the window resized, full screen at a
// display mode of the size or drawn at it and scaled to the screen, and the
// size the pickers show; the frame a match is drawn at, by the frame policy
// both games share; and the window's frame as Window frame says.
#include "engine_settings_state.hpp"
#include "oa/app/runtime.hpp"
#include "oa/app/shell/screen_size.hpp"
#include "oa/app/startup/start_settings.hpp"

#include <SDL3/SDL.h>

#include <iostream>

namespace oa::app {

namespace settings = oa::ui::engine_settings;
namespace display_modes = oa::platform::display_modes;

SDL_Point Runtime::scaled_frame_size() const {
    const display_modes::Size frame = oa::app::scaled_frame_size(sdl_.window, full_screen_switch_);
    return {frame.width, frame.height};
}

SDL_Point Runtime::screen_size_now() const {
    const display_modes::Size shown = shown_frame_size(sdl_.window, full_screen_switch_);
    return {shown.width, shown.height};
}

SDL_Point Runtime::match_canvas_point() const {
    // On a window at native density a layout pixel is a window point, which
    // logical presentation stretches over the display's pixels, so the
    // processor lays out and draws what it does on any other window of that
    // size; elsewhere a layout pixel is a window pixel. With no window the
    // game shows at its menus' canvas.
    const settings::ScreenSize canvas = totala_frame_policy.traits.menu_canvas;
    display_modes::Size shown{canvas.width, canvas.height};
    if (sdl_.window != nullptr) {
        if (native_density_window())
            SDL_GetWindowSize(sdl_.window, &shown.width, &shown.height);
        else
            SDL_GetWindowSizeInPixels(sdl_.window, &shown.width, &shown.height);
    }
    // Full screen on the desktop's mode at a screen size of its own draws
    // the match at that size.
    if (const SDL_Point scaled = scaled_frame_size(); scaled.x > 0 && scaled.y > 0)
        shown = {scaled.x, scaled.y};
    // The match follows the size shown, a window the player drags included:
    // no size of the launch and no --resolution holds it.
    const display_modes::Size frame = totala_frame_policy.battle_frame(shown, {});
    return {frame.width, frame.height};
}

void Runtime::attach_window_place() {
    attach_window_place_values(preference_values_, preferences_dirty_);
}

void Runtime::apply_screen_size(settings::ScreenSize size) {
    if (OA_TOUCH_FIRST || sdl_.window == nullptr)
        return;
    apply_window_screen_size(sdl_.window, full_screen_switch_, size);
    // A window's new size reaches the game as any resize does; a frame
    // scaled in full screen changes no window, so the screen is laid out
    // again now, and the match drawn again at its new size.
    apply_output_mode();
    if (screen_ == Screen::match && match_ && selected_tnt_)
        render_match_surface();
}

void Runtime::apply_window_frame() {
    if (OA_TOUCH_FIRST || sdl_.window == nullptr || !engine_settings_)
        return;
    const SDL_WindowFlags flags = SDL_GetWindowFlags(sdl_.window);
    // A window still switching to or from full screen is changed once it
    // has.
    const bool switching =
        full_screen_switch_.awaiting_shown &&
        SDL_GetTicks() - full_screen_switch_.requested_ms < full_screen_settle_ms;
    const WindowFramePlace place{
        .windowed = (flags & SDL_WINDOW_FULLSCREEN) == 0 && !switching,
        .playing = screen_ == Screen::match && match_ && !match_finished_ && !match_paused_,
        .bordered = (flags & SDL_WINDOW_BORDERLESS) == 0,
    };
    const auto request = window_frame_request(
        engine_settings_->current.window_frame == settings::WindowFrame::hidden_in_play, place
    );
    if (request != WindowFrameRequest::none &&
        !set_window_frame(sdl_.window, request == WindowFrameRequest::show))
        std::cerr << "open-annihilation: the window's frame did not change: " << SDL_GetError()
                  << '\n';
}

void Runtime::EngineSettingsState::take_screen_size(Runtime& runtime, settings::ScreenSize size) {
    choose_screen_size(runtime, size);
    runtime.apply_screen_size(runtime.engine_settings_state().current.screen_size);
}

} // namespace oa::app

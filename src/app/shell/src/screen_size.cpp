// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/screen_size.hpp"

#include "oa/platform/machine.hpp"
#include "oa/platform/system.hpp"

#include <algorithm>
#include <exception>
#include <iostream>
#include <limits>
#include <string_view>
#include <tuple>

namespace oa::app {

namespace settings = oa::ui::engine_settings;
namespace display_modes = oa::platform::display_modes;

namespace {

/// Tells whether a display's size fits a screen size's 16-bit sides.
///
/// @param size the display's size
/// @return true when both sides are above 0 and fit
bool fits_screen_size(display_modes::Size size) noexcept {
    constexpr int32_t widest = std::numeric_limits<uint16_t>::max();
    return size.width > 0 && size.height > 0 && size.width <= widest && size.height <= widest;
}

/// Tells whether the Screen size setting keeps a display's size: neither
/// side above settings::longest_screen_side.
///
/// @param size the display's size
/// @return true when both sides are above 0 and the setting keeps them
bool kept_as_setting(display_modes::Size size) noexcept {
    return size.width > 0 && size.height > 0 && size.width <= settings::longest_screen_side &&
           size.height <= settings::longest_screen_side;
}

/// Returns a display's size as the Screen size setting keeps one.
///
/// @param size the display's size, one fits_screen_size accepts
/// @return the size
settings::ScreenSize screen_size_of(display_modes::Size size) noexcept {
    return {static_cast<uint16_t>(size.width), static_cast<uint16_t>(size.height)};
}

/// Returns the screen size a window's full-screen switch follows.
///
/// @param full_screen the switch
/// @return the size applied this run; 0 by 0 for the desktop's own
display_modes::Size applied_screen(const FullScreenSwitch& full_screen) noexcept {
    return {full_screen.screen_width, full_screen.screen_height};
}

} // namespace

settings::ScreenSize reported_desktop_size(const display_modes::DisplayReport& report) noexcept {
    if (!fits_screen_size(report.desktop.size))
        return settings::desktop_screen_size;
    return screen_size_of(report.desktop.size);
}

std::vector<settings::ScreenSize> offered_screen_sizes(
    const display_modes::DisplayReport& report, display_modes::Use use, int32_t minimum_height
) {
    std::vector<settings::ScreenSize> sizes;
    for (const display_modes::Size size : display_modes::offered_sizes(report, use, minimum_height))
        if (kept_as_setting(size))
            sizes.push_back(screen_size_of(size));
    if (sizes.empty())
        sizes.push_back(
            {static_cast<uint16_t>(display_modes::smallest_size.width),
             static_cast<uint16_t>(display_modes::smallest_size.height)}
        );
    return sizes;
}

settings::ScreenSize shown_screen_size(
    const display_modes::DisplayReport& report, display_modes::Use use, settings::ScreenSize size
) {
    if (size == settings::desktop_screen_size)
        return size;
    if (display_modes::can_show(report, {size.width, size.height}, use))
        return size;
    std::cout << "open-annihilation: the display does not offer the " << size.width << 'x'
              << size.height << " screen size; this run shows the desktop's\n";
    return settings::desktop_screen_size;
}

settings::ScreenSize
default_window_size(settings::ScreenSize desktop, bool steam_game_mode) noexcept {
    settings::ScreenSize size{
        static_cast<uint16_t>(kDefaultWindowWidth), static_cast<uint16_t>(kDefaultWindowHeight)
    };
    if (steam_game_mode && desktop != settings::desktop_screen_size) {
        size.width = std::min(size.width, desktop.width);
        size.height = std::min(size.height, desktop.height);
    }
    return size;
}

void report_window_size(SDL_Window* window, settings::ScreenSize desktop, bool steam_game_mode) {
    int width = 0;
    int height = 0;
    if (!SDL_GetWindowSize(window, &width, &height))
        return;
    std::cout << "open-annihilation: window: " << width << 'x' << height;
    if (desktop == settings::desktop_screen_size)
        std::cout << " on a desktop of unknown size";
    else
        std::cout << " on a " << desktop.width << 'x' << desktop.height << " desktop";
    std::cout << (steam_game_mode ? ", in Steam's Game Mode" : ", outside Steam's Game Mode")
              << '\n';
}

FullScreenMethod run_full_screen_method() {
    const char* const driver = SDL_GetCurrentVideoDriver();
    return full_screen_method(
        driver != nullptr ? std::string_view(driver) : std::string_view(),
        oa::platform::environment_value("WAYLAND_DISPLAY").has_value(),
        oa::platform::running_in_steam_game_mode()
    );
}

ScreenHooks sdl_screen_hooks(SDL_Window* window) noexcept {
    ScreenHooks hooks{};
    hooks.context = window;
    hooks.window = [](void* context) {
        auto* const shown = static_cast<SDL_Window*>(context);
        ScreenWindow state{};
        const SDL_WindowFlags flags = SDL_GetWindowFlags(shown);
        state.full_screen = (flags & SDL_WINDOW_FULLSCREEN) != 0;
        state.exclusive = state.full_screen && SDL_GetWindowFullscreenMode(shown) != nullptr;
        state.maximised = (flags & SDL_WINDOW_MAXIMIZED) != 0;
        if (!SDL_GetWindowSize(shown, &state.size.width, &state.size.height))
            state.size = {};
        return state;
    };
    hooks.restore = [](void* context) {
        auto* const shown = static_cast<SDL_Window*>(context);
        // The size that follows needs the window back to a size of its own;
        // a window system that refuses leaves it maximised.
        if (SDL_RestoreWindow(shown))
            std::ignore = SDL_SyncWindow(shown);
    };
    hooks.set_window_size = [](void* context, display_modes::Size size) {
        // The new size reaches the game as any resize does; a window system
        // that refuses it leaves the window as it was.
        if (!SDL_SetWindowSize(static_cast<SDL_Window*>(context), size.width, size.height))
            std::cerr << "open-annihilation: the window's size of " << size.width << 'x'
                      << size.height << " was refused: " << SDL_GetError() << '\n';
    };
    hooks.keep_on_display = [](void* context, display_modes::Size size) {
        keep_window_on_display(static_cast<SDL_Window*>(context), size.width, size.height);
    };
    hooks.take_mode = [](void* context, display_modes::Size size) {
        return display_modes::take_full_screen_size(static_cast<SDL_Window*>(context), size);
    };
    hooks.take_desktop_mode = [](void* context) {
        if (!SDL_SetWindowFullscreenMode(static_cast<SDL_Window*>(context), nullptr))
            std::cerr << "open-annihilation: the desktop's display mode was refused: "
                      << SDL_GetError() << '\n';
    };
    return hooks;
}

void take_screen_size(
    SDL_Window* window, settings::ScreenSize size, bool full_screen, FullScreenMethod method
) {
    if (method == FullScreenMethod::switch_mode &&
        !display_modes::take_full_screen_size(window, {size.width, size.height}))
        std::cout << "open-annihilation: the display has no " << size.width << 'x' << size.height
                  << " mode; full screen draws at that size and scales it\n";
    if (full_screen && !SDL_SetWindowFullscreen(window, true))
        std::cerr << "open-annihilation: full screen was refused: " << SDL_GetError() << '\n';
}

WindowStart plan_window_start(const WindowStartRequest& request) {
    const bool sized = request.screen != settings::desktop_screen_size;
    const settings::ScreenSize own = sized ? request.screen : request.fallback;
    const display_modes::Size size =
        request.resolution.value_or(display_modes::Size{own.width, own.height});
    WindowStart start;
    start.width = size.width;
    start.height = size.height;
    start.full_screen = request.start_full_screen && !sized;
    if constexpr (OA_TOUCH_FIRST != 0)
        return start;
    std::optional<SavedWindow> saved;
    try {
        if (!request.preferences.empty())
            saved = read_window_place_file(request.preferences);
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: the window's place was not read: " << error.what() << '\n';
    }
    RestoredPlace restored = restore_window_place(
        saved ? &*saved : nullptr,
        request.command_line,
        request.start_full_screen,
        connected_displays()
    );
    // --resolution names this run's size and leaves the placing to the window system.
    if (request.resolution) {
        restored.sized = false;
        restored.positioned = false;
    }
    // A set screen size with nothing remembered still opens as a window,
    // then takes the size, as it always has.
    start.full_screen = restored.full_screen && (saved || !sized);
    if (restored.sized) {
        start.width = restored.width;
        start.height = restored.height;
        start.keeps_window = true;
    }
    if (restored.positioned) {
        start.x = restored.x;
        start.y = restored.y;
    }
    return start;
}

void take_start_screen(
    SDL_Window* window,
    FullScreenSwitch& full_screen,
    const WindowStartRequest& request,
    const WindowStart& start
) {
    if (request.screen == settings::desktop_screen_size)
        return;
    full_screen.screen_width = request.screen.width;
    full_screen.screen_height = request.screen.height;
    if (!start.keeps_window)
        take_screen_size(
            window, request.screen, request.start_full_screen, run_full_screen_method()
        );
}

void apply_window_screen_size(
    SDL_Window* window, FullScreenSwitch& full_screen, settings::ScreenSize size
) {
    if (OA_TOUCH_FIRST != 0 || window == nullptr)
        return;
    const AppliedScreen applied = apply_screen_size(
        sdl_screen_hooks(window), {size.width, size.height}, run_full_screen_method()
    );
    full_screen.screen_width = applied.screen.width;
    full_screen.screen_height = applied.screen.height;
    full_screen.window_width = applied.window_after_full_screen.width;
    full_screen.window_height = applied.window_after_full_screen.height;
    if (size == settings::desktop_screen_size)
        std::cout << "open-annihilation: screen size: the desktop's own\n";
    else
        std::cout << "open-annihilation: screen size: " << size.width << 'x' << size.height
                  << (applied.window_after_full_screen.width == 0 ? ", the window's; " : "; ")
                  << (applied.switched ? "full screen at a display mode of it\n"
                                       : "full screen drawn at it and scaled\n");
    // A crash before the next window event still keeps the size just applied.
    release_first_place();
    remember_open_window(window);
}

display_modes::Size scaled_frame_size(SDL_Window* window, const FullScreenSwitch& full_screen) {
    if (OA_TOUCH_FIRST != 0 || window == nullptr)
        return {};
    const ScreenHooks hooks = sdl_screen_hooks(window);
    return scaled_frame(hooks.window(hooks.context), applied_screen(full_screen));
}

display_modes::Size shown_frame_size(SDL_Window* window, const FullScreenSwitch& full_screen) {
    if (const display_modes::Size scaled = scaled_frame_size(window, full_screen);
        scaled.width > 0 && scaled.height > 0)
        return scaled;
    display_modes::Size size{};
    if (window == nullptr || !SDL_GetWindowSize(window, &size.width, &size.height))
        return {};
    return size;
}

} // namespace oa::app

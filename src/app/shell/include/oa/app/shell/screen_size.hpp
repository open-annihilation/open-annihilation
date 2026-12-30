// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Screen size setting on the game's window, for every game: the size and
// place the window opens at and whether it opens full screen, the display
// mode full screen takes, the sizes a display offers, a size applied to the
// open window at once, and the size the game shows at now.
#pragma once

#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/screen_mode.hpp"
#include "oa/platform/display_modes/sdl.hpp"
#include "oa/ui/engine_settings.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace oa::app {

/// Returns a display's desktop size as the Screen size setting keeps one.
///
/// @param report what the display reports of itself
/// @return the desktop's size; desktop_screen_size (zero by zero) when the
///     display does not report one whose sides fit 16 bits
[[nodiscard]] oa::ui::engine_settings::ScreenSize
reported_desktop_size(const oa::platform::display_modes::DisplayReport& report) noexcept;

/// Returns the screen sizes a display offers for a way of showing them, each
/// once, the narrower first and neither side above
/// oa::ui::engine_settings::longest_screen_side: the sizes the options'
/// Screen Size and the settings' Screen size offer after Desktop.
///
/// @param report what the display reports of itself
/// @param use full screen at a mode of the size, or a window of it, or a
///     frame drawn at it and scaled to the screen, which fits the desktop as
///     a window does
/// @param minimum_height the shortest size offered, in units: 480, or a
///     mod's taller floor
/// @return the sizes; never empty
[[nodiscard]] std::vector<oa::ui::engine_settings::ScreenSize> offered_screen_sizes(
    const oa::platform::display_modes::DisplayReport& report,
    oa::platform::display_modes::Use use,
    int32_t minimum_height
);

/// Returns how full screen shows a screen size in this run
/// (full_screen_method): from SDL's video driver, whether an X11 run is
/// within a Wayland session, and whether the run is in Steam's Game Mode.
/// SDL's video must be initialised.
///
/// @return the method
[[nodiscard]] FullScreenMethod run_full_screen_method();

/// Returns the steps that apply a screen size (apply_screen_size) on SDL's
/// window: its flags, size and full-screen mode; SDL_RestoreWindow,
/// SDL_SetWindowSize, keep_window_on_display, the display's mode of a size
/// (display_modes::take_full_screen_size) and the desktop's.
///
/// @param window the game's window, which the hooks take as their context
/// @return the hooks
[[nodiscard]] ScreenHooks sdl_screen_hooks(SDL_Window* window) noexcept;

/// Returns the screen size the game starts at on a display: the size, when
/// the display can show it as the run starts
/// (oa::platform::display_modes::can_show), else Desktop for this run, which
/// it says on stdout; the setting keeps the size, so that the display that
/// offers it brings it back.
///
/// @param report what the display the window opens on reports of itself
/// @param use how the run starts: full screen, or a window
/// @param size the screen size stored, or its default
/// @return the size, or desktop_screen_size
[[nodiscard]] oa::ui::engine_settings::ScreenSize shown_screen_size(
    const oa::platform::display_modes::DisplayReport& report,
    oa::platform::display_modes::Use use,
    oa::ui::engine_settings::ScreenSize size
);

/// Returns the size the game's window opens at when neither --resolution nor
/// the Screen size setting names one: kDefaultWindowWidth by
/// kDefaultWindowHeight, each side held to the desktop's in Steam's Game
/// Mode. gamescope shows the whole of a larger window shrunk to the screen,
/// but its X server keeps the pointer within the desktop's size, which would
/// leave the window's lower and right parts out of the pointer's reach.
///
/// @param desktop the desktop's size (reported_desktop_size); desktop_screen_size when
///     SDL does not report it, which leaves the default as it is
/// @param steam_game_mode whether the run is in Steam's Game Mode
///     (oa::platform::running_in_steam_game_mode)
/// @return the size
[[nodiscard]] oa::ui::engine_settings::ScreenSize
default_window_size(oa::ui::engine_settings::ScreenSize desktop, bool steam_game_mode) noexcept;

/// Logs on stdout the size the game's window opened at, the desktop's size
/// and whether the run is in Steam's Game Mode, for example
/// "open-annihilation: window: 1280x800 on a 1280x800 desktop, in Steam's
/// Game Mode". A window whose size SDL does not report logs nothing.
///
/// @param window the game's window
/// @param desktop the desktop's size (reported_desktop_size)
/// @param steam_game_mode whether the run is in Steam's Game Mode
void report_window_size(
    SDL_Window* window, oa::ui::engine_settings::ScreenSize desktop, bool steam_game_mode
);

/// Sets the display mode a window takes in full screen to the display's
/// mode of a screen size (oa::platform::display_modes::mode_for: the
/// desktop's pixel density, then its refresh rate, then the highest), where
/// full screen switches the display's mode, and puts the window in full
/// screen when asked.
///
/// The window keeps the desktop's own mode in full screen where full screen
/// scales the frame, or the display offers no mode of the size; the match
/// is then drawn at the size and scaled to the screen.
///
/// @param window the game's window, opened at the size
/// @param size the screen size, not desktop_screen_size
/// @param full_screen true to put the window in full screen
/// @param method how full screen shows the size (run_full_screen_method)
void take_screen_size(
    SDL_Window* window,
    oa::ui::engine_settings::ScreenSize size,
    bool full_screen,
    FullScreenMethod method
);

/// What a start knows before its window opens.
struct WindowStartRequest {
    /// The preferences file that remembers the window's place; empty
    /// remembers none.
    std::filesystem::path preferences{};
    /// The stored Screen size the display can show (shown_screen_size);
    /// desktop_screen_size for none.
    oa::ui::engine_settings::ScreenSize screen{};
    /// The size the game's window opens at when nothing is stored.
    oa::ui::engine_settings::ScreenSize fallback{};
    /// The size --resolution names for this run; it wins over every other
    /// and leaves the placing to the window system.
    std::optional<oa::platform::display_modes::Size> resolution{};
    /// Full screen or a window named by the command line for this run.
    PlaceOverride command_line{PlaceOverride::none};
    /// The game's first start, and a named full screen, open full screen.
    bool start_full_screen{};
};

/// How the game's window opens.
struct WindowStart {
    int width{};            ///< the contents' width
    int height{};           ///< the contents' height
    std::optional<int> x{}; ///< the left, when the window has a place
    std::optional<int> y{}; ///< the top, when the window has a place
    bool full_screen{};     ///< the window opens full screen
    /// The size is a remembered window's own, which the stored Screen size
    /// does not change; full screen uses that size later.
    bool keeps_window{};
};

/// Decides how the game's window opens: the full screen or window the player
/// left, fitted onto a connected display, else a window of the stored Screen
/// size, else the game's own size. --resolution names the size of its run,
/// and a build whose touch controls are on from the start remembers no
/// place. A file that cannot be read is reported on standard error and
/// remembers nothing. SDL's video must be initialised.
///
/// @param request what the start knows
/// @return how to open the window
[[nodiscard]] WindowStart plan_window_start(const WindowStartRequest& request);

/// Gives a window that has just opened the stored Screen size: what full
/// screen shows from now on, and, unless the window kept a remembered size,
/// the display mode of the size and full screen where the start asks for it
/// (take_screen_size). A start with no stored size changes nothing.
///
/// @param window the game's window, opened as plan_window_start said
/// @param[in,out] full_screen the window's full-screen switch
/// @param request what the start knew
/// @param start how the window opened
void take_start_screen(
    SDL_Window* window,
    FullScreenSwitch& full_screen,
    const WindowStartRequest& request,
    const WindowStart& start
);

/// Applies a screen size to the open window at once (apply_screen_size),
/// logs it, and remembers the window's new size, which is the player's own
/// choice even while a first place is held (release_first_place). The caller
/// lays its screen out again. A build whose touch controls are on from the
/// start, and a null window, change nothing.
///
/// @param window the game's window; may be null
/// @param[in,out] full_screen the window's full-screen switch
/// @param size the screen size; desktop_screen_size for the desktop's own
void apply_window_screen_size(
    SDL_Window* window, FullScreenSwitch& full_screen, oa::ui::engine_settings::ScreenSize size
);

/// Returns the frame a match is drawn at and scaled to the screen
/// (scaled_frame): the screen size applied this run, while the window is
/// full screen on the desktop's mode.
///
/// @param window the game's window; may be null
/// @param full_screen the window's full-screen switch
/// @return the frame; 0 by 0 where the match is drawn at the window's size,
///     and in a build whose touch controls are on from the start
[[nodiscard]] oa::platform::display_modes::Size
scaled_frame_size(SDL_Window* window, const FullScreenSwitch& full_screen);

/// Returns the size the game shows at now: the frame scaled to the screen in
/// full screen (scaled_frame_size), else the window's own size.
///
/// @param window the game's window; may be null
/// @param full_screen the window's full-screen switch
/// @return the size, in the window system's units; 0 by 0 without a window
[[nodiscard]] oa::platform::display_modes::Size
shown_frame_size(SDL_Window* window, const FullScreenSwitch& full_screen);

} // namespace oa::app

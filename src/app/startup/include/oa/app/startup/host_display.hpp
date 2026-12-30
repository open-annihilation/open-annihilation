// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window a start opens and the renderer it draws with, before a game has
// a runtime: the first set-up, the picker and the Game files screen show in
// it, and a game may go on in it.
#pragma once

#include "oa/app/shell/frame_policy.hpp"
#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/game_window.hpp"
#include "oa/app/shell/records_place.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/start_options.hpp"

#include <SDL3/SDL.h>

namespace oa::app {

/// Returns where the start keeps the renderer records: beside the player's
/// own preferences file, or in memory for the run with a named
/// --preferences-file, or where the player's folder cannot be found.
///
/// @param options the parsed command line
/// @return the place
[[nodiscard]] RecordsPlace records_place(const StartOptions& options);

/// The window, its renderer and SDL's video and sound, for one start.
struct HostDisplay {
    /// Opens nothing yet.
    ///
    /// @param policy how the window is sized and scaled; outlives this
    explicit HostDisplay(const FramePolicy& policy) noexcept : frames(&policy) {}

    HostDisplay(const HostDisplay&) = delete;
    HostDisplay& operator=(const HostDisplay&) = delete;

    const FramePolicy* frames;
    GameWindow game;              ///< the game window
    SDL_Window* window = nullptr; ///< its window; null until initialize
    /// The window's renderer, made by walking SDL's render drivers, and what
    /// the probe found of it.
    RendererHost renderer_host{};
    bool active = false; ///< SDL's video runs, and ends with this
    /// start_video has run: SDL's video and sound are up, with or without
    /// the window.
    bool video_started = false;
    /// initialize has run: the window opens once, early for the Game files
    /// screen or where the game opens it.
    bool initialized = false;
    /// The mode Alt+Enter last asked for while the intro movies play.
    FullScreenSwitch full_screen{};

    /// The open game window to borrow, or null when this display has none.
    [[nodiscard]] GameWindow* borrowed() noexcept { return game.is_open() ? &game : nullptr; }

    /// Starts SDL's video and sound without opening the window.
    ///
    /// Sets the hints SDL reads as its video starts, takes the game's sound
    /// for a capture first, starts the gamepads and the watch on files the
    /// system opens the game with. A launch file the system opens the game
    /// with arrives once the video has started, before any window opens. A
    /// build whose touch controls are on from the start sets their input
    /// hints before SDL starts (set_input_hints).
    ///
    /// Throws std::runtime_error when SDL's video fails. It runs at most once
    /// (video_started).
    ///
    /// @param options the parsed command line
    void start_video(const StartOptions& options);

    /// Starts SDL's video and sound (start_video) when they are not up yet,
    /// and opens the window, at the size
    /// --resolution gives when it is given, else at the Screen size setting's
    /// (start_settings, FramePolicy::window_start), else at the default, held to
    /// the desktop in Steam's Game Mode (default_window_size), and logs the
    /// size it opened at (report_window_size); at the display's own pixel
    /// density only where decide_window_density allows it, with the
    /// renderer records read first (records_place,
    /// RendererHost::open_records), and its renderer
    /// (RendererHost::create), which it describes and logs with the tier its
    /// first frame is drawn in, from the flags and the Hardware acceleration
    /// setting read before the window opens (RendererHost::decide_start_tier).
    /// A window of a set screen size takes the display's mode of that size
    /// in full screen where full screen switches modes and the display has
    /// one, and is otherwise drawn at the size and scaled to the screen
    /// there (take_screen_size, FullScreenSwitch::screen_width); a set size
    /// the display does not offer opens as Desktop for this run
    /// (shown_screen_size). A place remembered from the last run
    /// (open-annihilation.window-place) opens directly: full screen on that
    /// display, or the window at its size and place, fitted onto the main
    /// display when the old one is gone. A first start is unchanged. -d and
    /// --resolution win for this run and are not remembered. The
    /// platform's window_ready hook, when there is one, is told once the
    /// window and its renderer are made.
    ///
    /// Throws std::runtime_error when SDL, the window or the renderer fails.
    /// It runs at most once (initialized).
    ///
    /// @param options the parsed command line
    void initialize(const StartOptions& options);

    /// Ends the run's renderer records cleanly, deleting the sentinel, and
    /// closes the window and SDL. It runs at every exit through main, the
    /// fatal error's among them, as the error unwinds.
    ~HostDisplay();
};

} // namespace oa::app

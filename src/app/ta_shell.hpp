// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shell's launch of Total Annihilation's runtime: one game session, and
// the check that shuts that runtime down and starts it again.
#pragma once

#include "oa/app/runtime.hpp"

#include <memory>

namespace oa::app {

class ExtensionList;

/// A runtime the shell started, and the status its run returned.
struct PlayedRuntime {
    std::unique_ptr<Runtime> runtime; ///< the runtime; null when the start was refused
    int status = 1;                   ///< the status the run returned
};

/// Starts one runtime, runs it through the shell's game hooks and shuts it
/// down before returning.
///
/// The photo offered to the clipboard is kept, and the crash record is
/// deleted, as the call returns, while the runtime is still alive. A throw
/// from preparing the run leaves the crash record. `after_create` runs after
/// the runtime has taken the capture, the full-screen switch and the
/// Library, and before the run; null does nothing.
///
/// Throws std::runtime_error when a game is already running, and whatever
/// the runtime's constructor or the run throws.
///
/// @param options the parsed command line; moved into the runtime
/// @param assets the mounted archives
/// @param extension the extensions' combined hooks
/// @param window the window to borrow; null for none
/// @param renderer the renderer of `window`; null for none
/// @param renderer_host what made `renderer`; null for none
/// @param capture a video capture started before the runtime; null for none
/// @param full_screen the full-screen switch the window already holds
/// @param library the Library a previous run left open; null for none
/// @param attach_window points the remembered window place at this runtime
/// @param after_create called once the runtime is ready and before the run
/// @param after_context passed to `after_create`
/// @param shell the shell hooks (ExtensionList::shell); omitted, no shell hook runs
/// @return the runtime and the status its run returned
[[nodiscard]] PlayedRuntime play_runtime(
    Options options,
    oa::AssetStore& assets,
    const Extension& extension,
    SDL_Window* window,
    SDL_Renderer* renderer,
    RendererHost* renderer_host,
    std::unique_ptr<VideoCapture> capture,
    const FullScreenSwitch& full_screen,
    std::shared_ptr<const Runtime::LibraryReturn> library,
    bool attach_window,
    void (*after_create)(void* context),
    void* after_context,
    const ShellExtension& shell = {}
);

/// Starts a headless skirmish, shuts it down and starts it again, and checks
/// each match's digest against a fresh process.
///
/// With --check-game-switch, Kingdoms runs in between the matches. The
/// check observes registrations, runtime hooks and the engine heap after
/// all three shutdowns, with Total Annihilation's extensions inactive.
///
/// The fresh process is this program with the same game, seed and tick
/// count. Throws std::runtime_error when a digest differs, a run fails, or
/// the match stops short of the ticks asked for.
///
/// @param options the parsed command line
/// @param assets the mounted archives
/// @param extension the extensions' combined hooks
/// @param window the window to borrow; null for none
/// @param renderer the renderer of `window`; null for none
/// @param renderer_host what made `renderer`; null for none
/// @param full_screen the full-screen switch the window already holds
/// @param attach_window points the remembered window place at each runtime
/// @param shell the shell hooks (ExtensionList::shell)
/// @param extensions the list that owns both hook tables
/// @return 0 when the three digests are equal
[[nodiscard]] int run_game_restart_check(
    Options options,
    oa::AssetStore& assets,
    const Extension& extension,
    SDL_Window* window,
    SDL_Renderer* renderer,
    RendererHost* renderer_host,
    const FullScreenSwitch& full_screen,
    bool attach_window,
    const ShellExtension& shell,
    ExtensionList& extensions
);

} // namespace oa::app

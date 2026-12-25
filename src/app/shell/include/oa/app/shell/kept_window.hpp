// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window kept open while one part of the program ends and the next starts:
// the setup, the choice of a game, and each game. The part that ends asks for
// the window to be kept (keep_window); GameWindow::close then leaves it on the
// screen, and the next GameWindow::open takes it over. A picture may be named
// for the wait. It is drawn before the old renderer goes and again as soon as
// the new one is there, so the player never sees the desktop or an empty
// window in between.
#pragma once

#include <SDL3/SDL.h>

#include <functional>

namespace oa::app {

class RendererHost;

/// Draws and presents one picture. The host is null where SDL's own renderer
/// is used.
using WaitingPicture =
    std::function<void(SDL_Window* window, SDL_Renderer* renderer, RendererHost* host)>;

/// Asks for the next window that closes to be kept for the next that opens.
///
/// @param picture what it shows meanwhile; empty leaves the last picture there
void keep_window(WaitingPicture picture);

/// The picture the last keep_window named, until a window has taken it over.
///
/// @return the picture; empty for none
[[nodiscard]] const WaitingPicture& waiting_picture() noexcept;

/// Leaves `window` on the screen with nothing holding it but this file, when
/// keep_window asked for that. Keys, pointer and touches not read yet are
/// dropped, and what the part that ends set on the window is taken back: typed
/// text, a held pointer, a smallest size and a hidden cursor. SDL's video
/// stays up until the window is taken over or dropped.
///
/// @param window the window about to close; its renderer is gone already
/// @return false when no one asked, and the caller destroys the window
[[nodiscard]] bool park_window(SDL_Window* window) noexcept;

/// Tells whether a window is on the screen that no part of the program holds.
[[nodiscard]] bool window_parked() noexcept;

/// Hands the parked window to a part that starts, and forgets it.
///
/// The window keeps its size, its place and full screen. A window whose pixel
/// density differs from the one asked for cannot be used, since a window's
/// density is fixed as it is made, nor can one that has to start hidden.
///
/// @param title its new title
/// @param flags the flags a new window would be created with
/// @return the window; null when none is parked or it cannot be used
[[nodiscard]] SDL_Window* take_parked_window(const char* title, SDL_WindowFlags flags);

/// Closes the parked window, if there is one, and forgets what keep_window
/// asked for.
void drop_parked_window() noexcept;

/// Ends SDL as SDL_Quit does, except that a parked window's video stays up.
/// The sound, the pads and the hints start afresh for the next part either way.
///
/// @param held what the part that ends still holds of SDL once its sound and
///        its pads are gone; 0 when it gave everything back itself
void quit_sdl(SDL_InitFlags held = SDL_INIT_VIDEO) noexcept;

} // namespace oa::app

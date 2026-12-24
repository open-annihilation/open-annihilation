// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// X11 errors about a window that is gone. A window manager puts a frame of
// its own around the game's window and removes it when the window is hidden.
// Each time the game opens its window, SDL shows it, hides it and makes it
// again for the renderer. As it hides, SDL asks which frame the window is in
// and then where that frame stands; a frame removed between the two questions
// answers the second with an error, and the X library ends the program at any
// error nothing handles.
#pragma once

#include <string_view>

namespace oa::app {

/// Logs an X11 error about a window that is gone, where the X library would
/// end the game. Every other error still goes to the handler that was there.
/// SDL puts handlers of its own in place for some calls and restores this one
/// after them. The first call that finds the X library sets the handler for
/// the rest of the run; later ones do nothing.
///
/// @param video_driver SDL's video driver; only "x11" has such errors
/// @return true when the handler is in place
bool survive_gone_windows(std::string_view video_driver);

} // namespace oa::app

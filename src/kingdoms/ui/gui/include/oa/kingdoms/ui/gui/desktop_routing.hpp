// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The toolkit's shared desktop and window bodies over a desktop of Kingdoms
// window records, as plain calls. A caller that may not use the toolkit's
// headers (a later layer) routes its pointer, presses, releases and keys
// through these: each builds the toolkit access from the records and calls
// the shared body with the Kingdoms values of toolkit_rules.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui/toolkit_hooks.hpp"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::gui {

/// A desktop of window records: the store that resolves their references,
/// the hooks the bodies ask for, and the desktop record (`KingdomsUiBlock`).
struct DesktopRecords {
    ToolkitStore store{};
    ToolkitHooks hooks{};
    oa_ref32 desktop{};
};

/// The message codes a Kingdoms window's dispatch understands.
struct WindowCodes {
    int32_t key_down{};
    int32_t key_up{};
    int32_t mouse_move{};
    int32_t left_down{};
    int32_t left_up{};
};

/// The codes toolkit_rules::dispatch_codes gives.
///
/// @return the codes
[[nodiscard]] WindowCodes window_codes() noexcept;

/// The event code an activated control reports to its parent
/// (toolkit_rules::activated_code).
///
/// @return the code
[[nodiscard]] int32_t activated_code() noexcept;

/// Routes one message from the input queue through the desktop
/// (oa::ui::toolkit::ops::desktop_route): a key to the focus, a pointer move to
/// the capture or the deepest window under the pointer, which becomes the
/// hover, a button to the window under the pointer after the focus moves.
///
/// @param records the desktop
/// @param message the message
/// @return true when a window handled it
[[nodiscard]] bool
route_desktop_message(const DesktopRecords& records, const WindowMessage& message);

/// Presses a plain button once, taking capture and playing its press sound.
/// A disabled button only plays its disabled sound.
///
/// @param records the desktop
/// @param[in,out] button the button
/// @return true
[[nodiscard]] bool press_button(const DesktopRecords& records, KingdomsWindow& button);

/// Tracks the pointer over a held button and shows its cursor on capture or a hit.
/// A disabled button drops capture when dragged.
///
/// @param records the desktop
/// @param[in,out] button the button
/// @param message the pointer move, or null
/// @return true for any move, even a miss, and false for a null message
[[nodiscard]] bool
track_button(const DesktopRecords& records, KingdomsWindow& button, const WindowMessage* message);

/// A plain button's release (oa::ui::toolkit::ops::button_left_up with
/// toolkit_rules::button_press_rule): the capture is let go, and a pressed
/// button rests again and is activated when the pointer is over it.
///
/// @param records the desktop
/// @param button the button
/// @param message the release
/// @return true
[[nodiscard]] bool
release_button(const DesktopRecords& records, KingdomsWindow& button, const WindowMessage& message);

/// Activates a button: its activation sound, then its parent's notice
/// (oa::ui::toolkit::ops::button_activate in toolkit_rules' order).
///
/// @param records the desktop
/// @param button the button
void activate_button(const DesktopRecords& records, KingdomsWindow& button);

/// Plays one of a window's sounds when the index is inside its state count
/// (oa::ui::toolkit::ops::window_play_sound).
///
/// @param records the desktop
/// @param window the window
/// @param index the sound's slot
void play_window_sound(const DesktopRecords& records, KingdomsWindow& window, int32_t index);

/// The deepest shown window under a point, the window itself when no child
/// is (oa::ui::toolkit::ops::window_hit_test); null when the point misses it.
///
/// @param records the desktop
/// @param window the window
/// @param x the point's column
/// @param y the point's row
/// @return the window hit
[[nodiscard]] KingdomsWindow*
window_hit(const DesktopRecords& records, KingdomsWindow& window, int32_t x, int32_t y);

/// The latest child that holds a point, asked again, or the window itself
/// (oa::ui::toolkit::ops::window_default_child_at).
///
/// @param records the desktop
/// @param window the window
/// @param x the point's column
/// @param y the point's row
/// @return the window under the point
[[nodiscard]] KingdomsWindow*
window_child_at(const DesktopRecords& records, KingdomsWindow& window, int32_t x, int32_t y);

/// True when the point lies in the window's rectangle, its far edges
/// included (oa::ui::toolkit::ops::window_default_contains).
///
/// @param records the desktop
/// @param window the window
/// @param x the point's column
/// @param y the point's row
/// @return true for a hit
[[nodiscard]] bool
window_contains(const DesktopRecords& records, KingdomsWindow& window, int32_t x, int32_t y);

/// The window that takes the focus from this one: itself when it is shown
/// and takes the focus, else its parent's answer
/// (oa::ui::toolkit::ops::window_default_focus_target, toolkit_rules'
/// focus_parent_ask).
///
/// @param records the desktop
/// @param window the window
/// @param from the window the search started from; null for none
/// @param backwards true to search backwards
/// @return the window, or null
[[nodiscard]] KingdomsWindow* window_focus_target(
    const DesktopRecords& records, KingdomsWindow& window, KingdomsWindow* from, bool backwards
);

/// The first window under `root` with a name, depth first
/// (oa::ui::toolkit::ops::window_find_named).
///
/// @param records the desktop
/// @param root the window searched
/// @param name the name, compared exactly
/// @param kind a class the window must be, or null for any
/// @return the window, or null
[[nodiscard]] KingdomsWindow* window_named(
    const DesktopRecords& records, KingdomsWindow& root, const char* name, const char* kind
);

/// A window's default key press (oa::ui::toolkit::ops::window_default_key_down
/// with toolkit_rules::keys): Tab moves the focus, another key goes to the
/// parent.
///
/// @param records the desktop
/// @param window the window
/// @param message the key
/// @return true when it was handled
[[nodiscard]] bool window_key_down(
    const DesktopRecords& records, KingdomsWindow& window, const WindowMessage& message
);

/// A window's default key release: it goes to the parent
/// (oa::ui::toolkit::ops::window_default_key_up).
///
/// @param records the desktop
/// @param window the window
/// @param message the key
/// @return true when it was handled
[[nodiscard]] bool
window_key_up(const DesktopRecords& records, KingdomsWindow& window, const WindowMessage& message);

/// The window that holds the pointer's capture, or null.
///
/// @param records the desktop
/// @return the window
[[nodiscard]] KingdomsWindow* desktop_captured(const DesktopRecords& records);

/// Gives a window the capture; null lets it go.
///
/// @param records the desktop
/// @param window the window, or null
void desktop_capture(const DesktopRecords& records, KingdomsWindow* window);

/// The window under the pointer, as the last routed move left it, or null.
///
/// @param records the desktop
/// @return the window
[[nodiscard]] KingdomsWindow* desktop_hover(const DesktopRecords& records);

} // namespace oa::kingdoms::ui::gui

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The table through which the automation endpoint (src/app/automation)
// reads what the running game holds beyond what the check host
// (check_host.hpp) reads: the preferences as the game holds them now, the
// file they live in, the running match's Game block, world and digest, the
// controls of the screen shown and the frames the game presents in its
// window; through which it holds keys and pointer buttons down for the
// game's reads of what is held (the input it hands the game goes through
// SDL's event queue, as a device's does); and through which it ends the run.
// The other entries only read, or have the game copy what it presents; none
// changes what the game shows, plays or simulates. The endpoint gets the table with
// automation_host() from a hook that is given the runtime, and may keep it
// while the runtime lives, on the thread that runs main(). What an entry
// returns stays valid until the runtime next runs a frame, a pass of its
// screens or a hook of the endpoint's, unless the entry says otherwise.
//
// The header names only the standard library's types and declares the
// engine's it names, so the endpoint needs nothing more of the engine's to
// read it.
#pragma once

#include "oa/app/shell/automation_control.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace oa {
struct Game;
struct World;
} // namespace oa

namespace oa::ui::frontend_renderer {
struct Surface;
}

namespace oa::app {

class Runtime;

struct AutomationHost {
    void* context{};
    /// Returns the preferences as the game holds them now, by key: what the
    /// preferences file held when the game started, with every change the
    /// game has made since, whether it has written them to the file yet or
    /// not.
    ///
    /// @param context AutomationHost::context
    /// @return the values, each as the file writes it
    const std::map<std::string, std::string>* (*preferences)(void* context){};
    /// Returns the preferences file the game reads and writes.
    ///
    /// @param context AutomationHost::context
    /// @return its path; valid while the runtime lives
    const std::filesystem::path* (*preferences_file)(void* context){};
    /// Returns the running match's Game block.
    ///
    /// @param context AutomationHost::context
    /// @return the block, which the endpoint only reads; null while no match runs
    const oa::Game* (*match_game)(void* context){};
    /// Collects the controls of the built-in screen shown and of the dialog
    /// over it, or of the match's panel or dialog: those of the panel that
    /// takes the pointer, the dialog's while one is up, and a stacked
    /// dialog's (a message box) before them. Open Annihilation's own screens
    /// (the OA layer: the OA button, Settings, a notice or a prompt) come
    /// right after a stacked dialog's, ahead of the rest, and while one of
    /// them takes every input the controls after them are listed hidden and
    /// disabled. They stay in the list.
    /// The screens of the screen packages are not among them. A package
    /// reports the windows it shows through package_windows.
    ///
    /// @param context AutomationHost::context
    /// @param[out] controls replaced by the controls, in the panel's order
    void (*controls)(void* context, std::vector<AutomationControl>* controls){};
    /// Collects the controls of the windows extensions show over the game,
    /// from the sources the extensions registered (set_extension_window_source).
    /// They take the pointer over the screen, so the endpoint lists them
    /// ahead of the screen's own controls. Changes nothing.
    ///
    /// @param context AutomationHost::context
    /// @param[out] controls replaced by the controls, the windows in
    ///        registration order and each window's controls in its own order
    void (*windows)(void* context, std::vector<AutomationControl>* controls){};
    /// Holds a key down for the game's reads of the keys held, or lets it
    /// go, as the keyboard holds one between its key events. What the
    /// endpoint holds is kept for the process and outlives the runtime.
    ///
    /// @param context AutomationHost::context
    /// @param scancode the key, an SDL_Scancode; one SDL does not count is ignored
    /// @param down true to hold it, false to let it go
    void (*hold_key)(void* context, uint32_t scancode, bool down){};
    /// Sets the pointer buttons held down for the game's reads of the
    /// buttons held, as the mouse holds them between its button events;
    /// kept for the process as hold_key's keys are.
    ///
    /// @param context AutomationHost::context
    /// @param buttons SDL_BUTTON_MASK bits of the buttons held; 0 for none
    void (*hold_buttons)(void* context, uint32_t buttons){};
    /// Has the game copy each frame it presents in its window into a
    /// surface, from the next frame it presents until stop_frame_capture:
    /// the window's whole picture, in its own pixels, RGB with three bytes a
    /// pixel and rows from the top, read just before it is shown, cursor and
    /// all; the loading screen's frames too, which it presents as it draws
    /// them. A frame the game does not present, as while its device is
    /// lost, leaves the surface as it is. Calling it again with the same
    /// surface changes nothing.
    ///
    /// @param context AutomationHost::context
    /// @param[out] into the surface; it must live until stop_frame_capture
    /// @return false, and nothing changed, when the game already copies the
    ///         frames it presents somewhere else
    bool (*start_frame_capture)(void* context, oa::ui::frontend_renderer::Surface* into){};
    /// Stops the copying start_frame_capture began into a surface; does
    /// nothing when the game copies its frames somewhere else, or nowhere.
    ///
    /// @param context AutomationHost::context
    /// @param into the surface start_frame_capture was given
    void (*stop_frame_capture)(void* context, const oa::ui::frontend_renderer::Surface* into){};
    /// Returns the running match's world: its Game block, its players'
    /// setup blocks and its units.
    ///
    /// @param context AutomationHost::context
    /// @return the world, which the endpoint only reads; null while no match runs
    const oa::World* (*match_world)(void* context){};
    /// Returns the digest of the running match's state that a saved game
    /// carries, as the saved-game check prints it ("saveload: ... digest"):
    /// the units, players, map, camera and random state at this tick.
    /// Changes nothing; worked out only when asked, over the whole match.
    ///
    /// @param context AutomationHost::context
    /// @return the digest; that of no match while none runs
    uint64_t (*match_digest)(void* context){};
    /// Ends the run once the frame being run has been handled, as the main
    /// menu's Exit does: a running match is left first, with no question, as
    /// the surrender question's Yes leaves it, and a match being loaded is
    /// stopped. The run's exit status is left as it is.
    ///
    /// @param context AutomationHost::context
    void (*quit)(void* context){};
    /// Collects the windows the screen package shown reports
    /// (ScreenDesc::windows). A package that reports none leaves the list
    /// empty. Each control's `window` is the window's name and
    /// `package_window` is set, so the tree places the window under the
    /// package. Changes nothing.
    ///
    /// @param context AutomationHost::context
    /// @param[out] controls replaced by the controls, the windows in the
    ///        package's order and each window's controls in its own order
    void (*package_windows)(void* context, std::vector<AutomationControl>* controls){};
    /// Returns the name of the gadget the game has under the pointer: a
    /// match's gadget, or the frontend screen's. Null when the pointer is
    /// over none the game names. The screen answer uses it when no listed
    /// control's rectangle holds the pointer.
    ///
    /// @param context AutomationHost::context
    /// @return the name; valid until the runtime next runs a frame; null for none
    const char* (*hovered)(void* context){};
};

/// Returns the table through which the automation endpoint reads the running game.
///
/// @param runtime the running game, which the table's entries read
/// @return the table, every entry set and bound to `runtime`
[[nodiscard]] AutomationHost automation_host(Runtime& runtime);

} // namespace oa::app

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a game gives the automation endpoint: the screen it shows and its
// controls, its match's tick, its preferences and its pictures, and the ways
// it is driven. Every game is served through this one table, so the endpoint
// itself names no game: what a game's match and battle room hold, and the
// events they give, the game writes itself.
//
// A game binds the table each time it has the endpoint served, and the
// endpoint calls it only then, on the thread that runs the game.
#pragma once

#include "oa/app/shell/automation_control.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::frontend_renderer {
struct Surface;
}

namespace oa::app::automation {

class Endpoint;
struct Answer;
struct Request;
struct ScreenWatch;

/// The running game as the endpoint reads and drives it. An entry is set
/// unless its comment says what null means.
struct ServedGameHooks {
    std::string_view
        game{};      ///< the game's id, such as "kingdoms"; it outlives the process's endpoint
    void* context{}; ///< passed back to every entry

    // -- What shows ---------------------------------------------------------------

    /// Returns the window's SDL id; 0 for a game without one.
    uint32_t (*window)(void* context){};
    /// Names the screen shown, as the protocol gives it.
    std::string (*screen)(void* context){};
    /// Returns the frontend's own state number. Null answers 0.
    int32_t (*frontend_state)(void* context){};
    /// Reads where the game draws its pointer, on its canvas.
    void (*pointer)(void* context, int32_t* x, int32_t* y){};
    /// Reads the map pixel at the battlefield's top-left corner. False while
    /// no match is on screen.
    bool (*camera)(void* context, int32_t* x, int32_t* y){};
    /// Collects the controls of the screen shown and of what lies over it, in
    /// the order they take the pointer, each finished
    /// (finish_control_access).
    void (*controls)(void* context, std::vector<AutomationControl>& controls){};
    /// Returns the name of what the game has under the pointer, for a pointer
    /// over no listed control. Null, or a null name, has none.
    const char* (*hovered)(void* context){};

    // -- What it holds ------------------------------------------------------------

    /// Returns the preferences as the game holds them now, by key.
    const std::map<std::string, std::string>* (*preferences)(void* context){};
    /// Returns the preferences file; null for none.
    const std::filesystem::path* (*preferences_file)(void* context){};
    /// Returns the running match's tick; 0 while no match runs.
    uint32_t (*tick)(void* context){};
    /// Tells whether the clock steps by the frame. Null answers false.
    bool (*fixed_clock)(void* context){};
    /// Answers match: writes the running match's members, or refuses.
    void (*match)(void* context, Endpoint& endpoint, const Request& request, Answer& answer){};
    /// Answers room: writes the battle room's members, or refuses.
    void (*room)(void* context, Endpoint& endpoint, const Request& request, Answer& answer){};
    /// Returns what the game's event watch last saw of its screen
    /// (event_feed.hpp).
    ScreenWatch* (*screen_watch)(void* context){};
    /// Sends the events of one frame: what changed since the last.
    void (*send_events)(void* context, Endpoint& endpoint){};

    // -- Its pictures -------------------------------------------------------------

    /// Has the game copy each frame it presents in its window into a surface,
    /// RGB, rows from the top, until stop_capture. False, and nothing
    /// changed, when it copies them somewhere else already.
    bool (*start_capture)(void* context, oa::ui::frontend_renderer::Surface* into){};
    /// Stops the copying start_capture began into a surface.
    void (*stop_capture)(void* context, const oa::ui::frontend_renderer::Surface* into){};
    /// Returns the frame last composed, before it was drawn in the window;
    /// null when the game holds none.
    const oa::ui::frontend_renderer::Surface* (*composed)(void* context){};

    // -- How it is driven ---------------------------------------------------------

    /// Holds a key, an SDL_Scancode, down for the game's reads of the keys
    /// held, or lets it go. Null for a game that follows the key events alone.
    void (*hold_key)(void* context, uint32_t scancode, bool down){};
    /// Sets the pointer buttons held, SDL_BUTTON_MASK bits, for the game's
    /// reads of them. Null for a game that follows the button events alone.
    void (*hold_buttons)(void* context, uint32_t buttons){};
    /// Offers the left button's press or release at a canvas point before it
    /// becomes an event. True when the game took it. Null takes none.
    bool (*take_press)(void* context, int32_t x, int32_t y, bool down){};
    /// Ends the run once this frame has been handled, as the main menu's Exit
    /// does, with no question.
    void (*quit)(void* context){};
};

} // namespace oa::app::automation

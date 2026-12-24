// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Device events pushed onto SDL's queue for a running game, and let go
// again: what the automation endpoint's input requests and the MCP server's
// input have in common.
#pragma once

#include "device_events.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace oa::app::automation {

/// How a game holds down what its events hold, for its own reads of what is
/// held. A null entry is a game that follows the events alone.
struct DeviceHolds {
    void* context{};                                            ///< passed back to both
    void (*key)(void* context, uint32_t scancode, bool down){}; ///< holds a key, or lets it go
    void (*buttons)(void* context, uint32_t buttons){};         ///< sets the buttons held
};

/// Returns where a window shows its game's canvas now.
///
/// @param window the window's id; 0 for none
/// @return the placement
[[nodiscard]] WindowPlacement placement_in(SDL_WindowID window);

/// Returns the first touch screen SDL knows of.
///
/// @return its id, a virtual touch screen on the dummy video driver, or 0 without one
[[nodiscard]] SDL_TouchID touch_screen();

/// Pushes made events onto SDL's event queue, holding what each holds down
/// just before it, as SDL's devices change their state before their event
/// is queued.
///
/// @param holds how the game holds keys and buttons
/// @param frame the frame whose pump this is
/// @param[in,out] texts the text events' characters, kept until a later pump
/// @param[in,out] texts_frame the frame whose pump pushed them
/// @param[in,out] held_now what is held now; replaced by held_after
/// @param[in,out] steps the events
/// @param held_after what is held once they are taken
/// @return the events SDL's queue took; fewer than were pushed when it is full
size_t push_steps(
    const DeviceHolds& holds,
    uint64_t frame,
    std::deque<std::string>& texts,
    uint64_t& texts_frame,
    HeldDevices& held_now,
    std::vector<Step>& steps,
    const HeldDevices& held_after
);

/// Lets go of every key, button and finger a drive holds, with the events
/// that say so, as a keyboard and mouse unplugged would.
///
/// @param holds how the game holds keys and buttons
/// @param window the game's window
/// @param[in,out] held what the drive holds
void let_go(const DeviceHolds& holds, SDL_WindowID window, HeldDevices& held);

} // namespace oa::app::automation

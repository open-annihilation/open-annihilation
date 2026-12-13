// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The automation endpoint's input: the events of an input request become
// SDL events pushed onto SDL's event queue at the frame's pump, which the
// main loop's next poll hands to the game as it hands a device's; the
// request is answered at the next frame's pump, once they have been taken.
// The keys and buttons the events hold down are held for the game's reads
// of what is held (the automation host's hold_key and hold_buttons), and
// let go when the client leaves.
#pragma once

#include "device_events.hpp"
#include "endpoint.hpp"

#include <SDL3/SDL.h>

namespace oa::app::automation {

/// Returns where the game's window shows the canvas now.
///
/// @param check the check host
/// @return the placement
[[nodiscard]] WindowPlacement window_placement(const CheckHost& check);

/// Returns where the game's window shows the canvas now.
///
/// @param endpoint the endpoint, served
/// @return the placement
[[nodiscard]] WindowPlacement window_placement(const Endpoint& endpoint);

/// Answers input: checks the events and expect_screen, pushes the events
/// and holds the request until the game has taken them.
///
/// Refuses bad_request for events that cannot be read, screen_changed when
/// the screen is no longer the one expect_screen names, and unsupported
/// for a finger on a machine with no touch screen; nothing is pushed then.
///
/// @param[in,out] endpoint the endpoint
/// @param request the request
/// @param[in,out] answer the answer
void answer_input(Endpoint& endpoint, const Request& request, Answer& answer);

/// Answers the held input request with the frame and tick at which the
/// game took its events, at the pump of the frame after the one that
/// pushed them; and lets go of what the endpoint holds once its client
/// has left.
///
/// @param[in,out] endpoint the endpoint
/// @param stage the stage of the frame
void answer_taken_input(Endpoint& endpoint, FrameStage stage);

} // namespace oa::app::automation

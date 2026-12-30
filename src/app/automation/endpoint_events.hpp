// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The events of the endpoint's client, whichever game sends them: the
// subscribe request, the hooks a game's watch sends them through, and the
// frame's work that has the game send its own.
#pragma once

#include "endpoint.hpp"

#include "oa/app/automation/event_feed.hpp"

namespace oa::app::automation {

/// Returns the hooks through which the event watch sends to the endpoint's client.
///
/// @param[in,out] endpoint the endpoint
/// @return the hooks, their context the endpoint
[[nodiscard]] EventHooks endpoint_hooks(Endpoint& endpoint);

/// Answers subscribe: the client is sent the kinds of event its events
/// names ("all", or a list of kinds) from now on, in place of those it
/// took before; the answer's events lists them.
///
/// @param[in,out] endpoint the endpoint
/// @param request the request
/// @param[in,out] answer the answer
void answer_subscribe(Endpoint& endpoint, const Request& request, Answer& answer);

/// Has the running game send the events of one frame (a row of the
/// endpoint's frame work), at the pump stage.
///
/// @param[in,out] endpoint the endpoint, which gives the running game
/// @param stage the stage of the frame
void send_frame_events(Endpoint& endpoint, FrameStage stage);

} // namespace oa::app::automation

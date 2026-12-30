// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation as the automation endpoint serves it: the game's hosts
// (check_host.hpp, automation_host.hpp) bound to the endpoint's table, and
// what the endpoint reports of its match and battle room (reports.hpp) and of
// their events (events.hpp).
#pragma once

#include "endpoint.hpp"

#include "oa/app/automation_host.hpp"
#include "oa/app/check_host.hpp"

#include <cstdint>
#include <span>

namespace oa::app::automation {

/// The running game's hosts, for the time the endpoint is served.
struct TotalaGame {
    /// Reads the hosts of a runtime.
    ///
    /// @param runtime the running game, which outlives this
    explicit TotalaGame(Runtime& runtime);

    /// Binds the endpoint's table to these hosts.
    ///
    /// @return the table; its context is this
    [[nodiscard]] ServedGameHooks hooks();

    CheckHost check{};           ///< what the game shows
    AutomationHost automation{}; ///< what it holds, and how it is driven
    bool fixed_clock{};          ///< its clock steps by the frame
};

/// Sends the events of a match's loading, while no frame runs.
///
/// @param[in,out] endpoint the endpoint, serving a TotalaGame
/// @param rows the loading screen's rows, each 0 to 100 percent
void send_loading_events(Endpoint& endpoint, std::span<const uint8_t> rows);

/// Sends the end of the running match, as it is torn down.
///
/// @param[in,out] endpoint the endpoint, serving a TotalaGame
void send_match_gone(Endpoint& endpoint);

/// Sends one frame's events to the status stream, when a launcher is
/// following and the endpoint is not serving them itself.
///
/// @param[in,out] runtime the running game
void report_status_frame(Runtime& runtime);

} // namespace oa::app::automation

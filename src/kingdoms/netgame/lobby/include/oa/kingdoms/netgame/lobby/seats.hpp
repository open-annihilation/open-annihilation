// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Host selection, readiness and departure in the battle room.
#pragma once

#include "oa/kingdoms/core/game.h"

#include <cstdint>

namespace oa::kingdoms::netgame::records {
struct Session;
struct SessionHooks;
} // namespace oa::kingdoms::netgame::records

namespace oa::kingdoms::netgame::lobby {

/// Match services for readiness and shutdown. Each is required when reached.
struct SeatHooks {
    /// Owner of the match and its reporter.
    void* context{};
    /// Counts occupied remote seats without changing the match. Null is fatal.
    int32_t (*count_remote)(void* context){};
    /// Stops reporting and frees the reporter's tables. Null is fatal.
    void (*release_report)(void* context){};
};

/// Drops occupied local and computer seats in order, then stops reporting.
///
/// @param[in,out] session match whose drop service removes each player by full network id
/// @param hooks reporter shutdown, required even with no local seats when sending is enabled
/// @quirk Disabling sending also suppresses reporter shutdown.
void net_drop_live_seats_and_report(records::Session& session, const SeatHooks& hooks);

/// Passes a seat and its requested colour to the session for assignment or a request to the host.
///
/// @param[in,out] seat player whose colour may change
/// @param colour signed colour request, passed through unchanged
/// @param hooks session services with a required colour handler
void net_forward_player_colour(
    KingdomsPlayer& seat, int32_t colour, const records::SessionHooks& hooks
);

/// Checks for an empty seat or a missing open flag after all live seats are ready.
///
/// @param session match and resolved setup blocks in seat order
/// @param hooks remote seat count service
/// @return true if a gap exists, a remote seat is present, every occupied local,
///         computer and remote seat is ready and the player count differs from one
[[nodiscard]] bool
net_report_empty_or_unflagged_seat(const records::Session& session, const SeatHooks& hooks);

/// Finds the first playing slot with a nonzero status and host byte.
///
/// @param session match and resolved setup blocks in seat order
/// @return seat index or 10 when there is no host
/// @quirk Occupancy does not affect the host search.
[[nodiscard]] uint8_t net_find_host_seat(const records::Session& session);

} // namespace oa::kingdoms::netgame::lobby

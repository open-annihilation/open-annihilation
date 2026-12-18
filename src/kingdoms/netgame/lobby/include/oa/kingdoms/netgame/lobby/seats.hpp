// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Host selection, readiness and departure in the battle room.
#pragma once

#include "oa/kingdoms/core/game.h"

#include <array>
#include <cstdint>

namespace oa::kingdoms::netgame::records {
struct RecordSession;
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

/// Selects a group for a new machine in the battle room.
///
/// @param game match with its ten playing seats
/// @return lowest free group from one to ten, or zero when all are taken
[[nodiscard]] uint8_t net_free_machine_group(const KingdomsGame& game) noexcept;

/// Updates the shared machine flag after a player setup or group assignment.
///
/// @param[in,out] game match with its ten playing seats
void net_note_shared_machines(KingdomsGame& game) noexcept;

/// Copies the host's map onto a guest whose map name differs, and the low option bit with it.
///
/// @param[in,out] own the guest's setup
/// @param host the host's setup
/// @return true when the map name was copied
bool net_take_host_map(KingdomsPlayerInfo& own, const KingdomsPlayerInfo& host) noexcept;

/// Stores the player count in the low nibble of the session flags.
///
/// @param[in,out] info the setup whose session flags change
/// @param count the player count, stored in the low four bits
void net_store_player_count(KingdomsPlayerInfo& info, uint8_t count) noexcept;

/// Sets the ready bit, keeps the count, and requests the start when this machine is the host.
///
/// @param flags the session flags before the change
/// @param count the player count stored in the low four bits
/// @param hosting true when this machine is the host
/// @return the session flags to send
[[nodiscard]] uint8_t net_ready_session_flags(uint8_t flags, uint8_t count, bool hosting) noexcept;

/// Sets the entering bit on the session flags.
///
/// @param flags the session flags before the change
/// @return the session flags with the entering bit set
[[nodiscard]] uint8_t net_entering_session_flags(uint8_t flags) noexcept;

/// Toggles the ready bit on a guest's session flags.
///
/// @param[in,out] info the guest's setup
void net_toggle_seat_ready(KingdomsPlayerInfo& info) noexcept;

/// Each colour holds its seat index, or the free mark.
using ColourOwners = std::array<uint8_t, OA_KINGDOMS_PLAYER_COUNT>;

/// Finds the first available colour, starting at a seat's preference.
///
/// @param owners seat indices by colour
/// @param seat player choosing a colour
/// @param preferred requested colour, or a value outside the palette to start at zero
/// @return selected colour, keeping the starting choice when all are held
[[nodiscard]] uint8_t net_allocate_colour(
    const ColourOwners& owners, const KingdomsPlayer& seat, int32_t preferred
) noexcept;

/// Releases every colour belonging to one seat.
///
/// @param[in,out] owners seat indices by colour
/// @param seat player giving up its colours
void net_release_player_colour(ColourOwners& owners, const KingdomsPlayer& seat) noexcept;

/// Requests a colour from the host or assigns it and sends the change.
///
/// @param[in,out] owners seat indices by colour
/// @param[in,out] match local and mirrored seat settings
/// @param[in,out] delivery outgoing channels for this match
/// @param[in,out] seat player choosing a colour in the match
/// @param preferred requested colour
void net_resolve_player_colour(
    ColourOwners& owners,
    records::Session& match,
    records::RecordSession& delivery,
    KingdomsPlayer& seat,
    int32_t preferred
);

} // namespace oa::kingdoms::netgame::lobby

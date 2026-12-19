// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Placement exchange and short match announcements.
#pragma once

#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/sim/scenario/victory.hpp"
#include "oa/platform/system.hpp"

#include <array>
#include <span>
#include <string_view>

namespace oa::kingdoms::netgame::records {

/// The shared rate calculation does not update the queue or its eleven channels.
inline constexpr std::array<std::string_view, 1> status_not_implemented = {
    "net_apply_send_pacing",
};

namespace wire {
#pragma pack(push, 1)

/// A player's kills, losses, score, tick and built count. The two 16-bit counts are
/// sign-extended on send. Each word is little-endian.
struct PlayerStatus {
    uint8_t type{};
    uint8_t request{};
    uint8_t kills[4]{};
    uint8_t losses[4]{};
    uint8_t score[4]{};
    uint8_t tick[4]{};
    uint8_t units_built[4]{};
    uint8_t reserved[4]{}; ///< carried unchanged by the sender
};

/// The match counter before the broadcast advances it.
struct SharedCounter {
    uint8_t type{};
    uint8_t counter[4]{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(PlayerStatus, 26);
OA_ASSERT_OFFSET(PlayerStatus, type, 0);
OA_ASSERT_OFFSET(PlayerStatus, request, 1);
OA_ASSERT_OFFSET(PlayerStatus, kills, 2);
OA_ASSERT_OFFSET(PlayerStatus, losses, 6);
OA_ASSERT_OFFSET(PlayerStatus, score, 10);
OA_ASSERT_OFFSET(PlayerStatus, tick, 14);
OA_ASSERT_OFFSET(PlayerStatus, units_built, 18);
OA_ASSERT_OFFSET(PlayerStatus, reserved, 22);
OA_ASSERT_SIZE(SharedCounter, 5);
OA_ASSERT_OFFSET(SharedCounter, type, 0);
OA_ASSERT_OFFSET(SharedCounter, counter, 1);
} // namespace wire

/// Operations in addition to the match's usual delivery hooks.
struct StatusHooks {
    void* context{};
    /// Sends between two ids with guaranteed delivery, returning the full result. Null is fatal.
    uint32_t (*guaranteed)(void*, uint32_t, uint32_t, std::span<const uint8_t>){};
    /// Waits after the complete seat walk, in milliseconds. Null is fatal.
    void (*delay)(void*, uint32_t){[](void*, uint32_t ms) { oa::platform::sleep_ms(ms); }};
};

/// The setup blocks follow the playable seats in slot order.
struct StatusSession {
    RecordSession& delivery;
    std::span<const KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_COUNT> info;
    StatusHooks hooks{};
    wire::PlayerStatus outgoing{};
};

/// The current mission and its resolved end controller for placement replies.
struct StatusVictory {
    sim::scenario::victory::Controller& controller;
    const sim::core::units::MissionHeader& mission;
    const sim::core::session::SeatInfoHooks& seats;
    const sim::scenario::victory::Hooks& hooks;
};

/// Sends mana directly to another seat with guaranteed delivery.
/// @param[in,out] session match and delivery services
/// @param sender giving seat index
/// @param target receiving seat index
/// @param amount mana offered
/// @param hops remaining forwards
void net_send_shared_resource(
    StatusSession& session, uint8_t sender, uint8_t target, float amount, uint8_t hops
);

/// Requests missing placement confirmations, then waits a quarter second.
/// @param[in,out] session match, seat setup and delivery services
/// @return one when no pair needed a request, zero even for a suppressed request
uint32_t net_send_status_handshake(StatusSession& session);

/// Announces one local or computer seat's placement.
/// @param[in,out] session outgoing record and delivery services
/// @param sender seat whose placement is announced
/// @param target receiving seat, or null for a broadcast
/// @param request nonzero to ask for confirmation
void net_send_player_status(
    StatusSession& session,
    const KingdomsPlayer& sender,
    const KingdomsPlayer* target,
    uint8_t request
);

/// Applies the first placement and answers flagged records from each eligible seat.
/// @param[in,out] session match, placement marks and delivery services
/// @param record complete status record admitted by the session
/// @param[in,out] sender seat to update, or null for an absent sender
/// @param[in,out] victory mission state checked after each acknowledgement
void net_handle_player_status(
    StatusSession& session,
    const wire::PlayerStatus& record,
    KingdomsPlayer* sender,
    const StatusVictory& victory
);

/// Broadcasts the match counter from seat zero, then advances it even if delivery failed.
/// @param[in,out] session match and delivery services
/// @param[in,out] counter match counter, wrapping at 32 bits
void net_send_shared_dword(RecordSession& session, uint32_t& counter);

/// Checks whether the host is occupied and simulated here.
/// @param session match and resolved seat setup
/// @return one for a local or computer host, zero otherwise
uint32_t net_check_join_version(const StatusSession& session);

/// Sends a colour assignment from the first human seat on this machine.
/// @param[in,out] session match and delivery services
/// @param target recipient, or null for the absent id
/// @param colour assigned colour index
void net_send_colour(RecordSession& session, const KingdomsPlayer* target, uint8_t colour);

/// Asks the host for a colour, broadcasting when there is no host id.
/// @param[in,out] session match, seat setup and delivery services
/// @param sender requesting player id
/// @param colour requested colour index
void net_send_colour_request(StatusSession& session, uint32_t sender, uint8_t colour);

} // namespace oa::kingdoms::netgame::records

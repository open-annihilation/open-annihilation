// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/netgame/transport/condenser.hpp"
#include "oa/netgame/transport/session.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::netgame::transport {

/// Returns the size of the player data published when joining a game.
///
/// @return length in bytes
[[nodiscard]] uint8_t net_player_data_size() noexcept;

/// Stages one game's payload for delivery to a player.
///
/// @param[in,out] condenser outgoing frame storage
/// @param target destination player id
/// @param payload bytes to send
/// @return false without changing the stage if the frame would not fit
[[nodiscard]] bool net_grow_datagram_buffer(
    oa::netgame::Condenser& condenser, uint32_t target, std::span<const uint8_t> payload
) noexcept;

/// Sends the staged payload and clears the stage, even on failure.
///
/// @param[in,out] condenser outgoing frame storage
/// @param wire connection carrying the frame
/// @param[in,out] stats match traffic counters
/// @param sender local player id
/// @param stored_only nonzero when the match disables compression
/// @param guaranteed whether the session guarantees delivery
/// @param simulate_loss whether to simulate packet loss
/// @param loss_percent percentage of eligible frames to drop
/// @return network status, including success for a simulated drop
/// @quirk Guaranteed delivery skips the engine loss draw entirely.
[[nodiscard]] uint32_t net_send_condenser_frame(
    oa::netgame::Condenser& condenser,
    const oa::netgame::NetTransport& wire,
    oa::netgame::TrafficStats& stats,
    uint32_t sender,
    uint32_t stored_only,
    bool guaranteed,
    bool simulate_loss,
    int32_t loss_percent
) noexcept;

/// Delivers a held body or takes one datagram from the session.
///
/// @param[in,out] condenser incoming frame storage
/// @param[in,out] session connection retaining the sender and destination ids
/// @param[in,out] stats match traffic counters
/// @param[out] packet destination with room for size bytes
/// @param[in,out] size capacity in bytes, then the delivered or required length
/// @param wire where the datagram comes from, null for the session's own transport;
///        a recorder passes one that keeps the sealed bytes as they arrive
/// @return network status, keeping a decoded body for retry if it did not fit
[[nodiscard]] uint32_t net_decode_condenser_frame(
    oa::netgame::Condenser& condenser,
    oa::netgame::session::Session& session,
    oa::netgame::TrafficStats& stats,
    uint8_t* packet,
    uint32_t& size,
    const oa::netgame::NetTransport* wire = nullptr
) noexcept;

/// Takes one record while sending is enabled, growing the receive capacity on retry.
///
/// @param[in,out] game match holding the receive capacity and packet slot
/// @param[in,out] session connection retaining the sender and destination ids
/// @param[in,out] stats match traffic counters
/// @param[in,out] packet full storage resolved from game.packet_buffer, including room for growth
/// @param frames frame receiver returning one record and its ids, or null for direct session traffic
/// @return true when a record was delivered
/// @quirk Only direct traffic counts a datagram here. The frame receiver counts its own.
/// @quirk An empty message counts a record under the type byte already in the slot.
[[nodiscard]] bool net_note_repeated_packet(
    KingdomsGame& game,
    oa::netgame::session::Session& session,
    oa::netgame::TrafficStats& stats,
    std::span<uint8_t> packet,
    const oa::netgame::NetTransport* frames
) noexcept;

/// Lists outstanding differences from the shared condenser.
///
/// @return routine names and the outstanding cases
[[nodiscard]] std::span<const std::string_view> not_implemented_condenser() noexcept;

} // namespace oa::kingdoms::netgame::transport

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Frame delivery and the receive ring.
#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/netgame/transport/condenser.hpp"
#include "oa/netgame/transport/frame.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::netgame::transport {

/// Returns the version value whose low word identifies the joining player.
///
/// @param base version contribution, zero for a standard game
/// @return version with the build increment, wrapping at 32 bits
[[nodiscard]] uint32_t net_join_version_word(uint32_t base = 0) noexcept;

/// Stages and sends one frame, retaining its destination even after a failed send.
///
/// @param[in,out] condenser outgoing storage and destination
/// @param wire connection carrying the frame
/// @param[in,out] stats match traffic counters
/// @param sender local player id
/// @param target destination player id, zero for broadcast
/// @param frame bytes to send, including the sequence
/// @param stored_only nonzero when compression is disabled
/// @param guaranteed whether the session guarantees delivery
/// @param simulate_loss whether eligible frames can be dropped
/// @param loss_percent percentage of eligible frames to drop
/// @return true on success, including simulated loss
[[nodiscard]] bool net_log_send_size(
    oa::netgame::Condenser& condenser,
    const oa::netgame::NetTransport& wire,
    oa::netgame::TrafficStats& stats,
    uint32_t sender,
    uint32_t target,
    std::span<const uint8_t> frame,
    uint32_t stored_only,
    bool guaranteed,
    bool simulate_loss,
    int32_t loss_percent
) noexcept;

/// Finds a sender or takes the first unused slot, then tries departed players.
///
/// @param[in,out] receiver shared frame slots, retaining a view of the game's seats
/// @param game match owning the seats for the receiver's lifetime
/// @param peer sender id
/// @return the sender's slot or null if all slots still belong to players
/// @quirk An unused slot ends the search even if a later slot has the sender's id.
[[nodiscard]] oa::netgame::PeerFrameState* net_find_player_frame(
    oa::netgame::FrameReceiver& receiver, const KingdomsGame& game, uint32_t peer
) noexcept;

/// Splits a frame into the sender's ring using Kingdoms record sizes.
///
/// @param[in,out] ring sender's records and previous frame tick
/// @param frame bytes starting with the sequence
/// @param tick current game tick
/// @param sender sending player id
/// @param target destination player id
/// @param fresh whether to spread the records over successive ticks
/// @param[out] outcome whether the frame was consumed or must be retried
/// @return the shared frame decoder's status
/// @quirk With records still waiting, a nonempty frame brings them due now
///        and leaves the previous frame tick unchanged.
[[nodiscard]] oa::netgame::WireError net_unpack_received_frame(
    oa::netgame::PeerRecords& ring,
    std::span<const uint8_t> frame,
    int32_t tick,
    uint32_t sender,
    uint32_t target,
    bool fresh,
    oa::netgame::UnpackOutcome& outcome
) noexcept;

/// Lists the outstanding differences in frame storage and delivery.
///
/// @return routine names and outstanding cases
[[nodiscard]] std::span<const std::string_view> not_implemented_receive() noexcept;

} // namespace oa::kingdoms::netgame::transport

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Directed team sight and chat for selected seats.
#pragma once

#include "oa/kingdoms/netgame/records/session_records.hpp"

namespace oa::kingdoms::netgame::records {

/// The shared send channel lacks the packet pools and uses a different flush deadline.
inline constexpr std::array<std::string_view, 6> directed_not_implemented = {
    "net_grow_packet_pools",
    "net_log_outbound_frame",
    "net_log_buffer_full",
    "net_free_sent_packets",
    "net_note_reusable_buffer",
    "net_drop_pending_packet",
};

namespace wire {
#pragma pack(push, 1)

/// A change to the recipient's team sight for the sender.
struct DirectedMessage {
    uint8_t type{};
    uint8_t value{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(DirectedMessage, 2);
OA_ASSERT_OFFSET(DirectedMessage, type, 0);
OA_ASSERT_OFFSET(DirectedMessage, value, 1);
} // namespace wire

/// Services for directed traffic. Each missing service is fatal when reached.
struct DirectedHooks {
    void* context{};
    /// Sends the complete record between player ids, restoring delivery mode.
    /// Returns the full transport result. Null is fatal.
    uint32_t (*guaranteed)(void*, uint32_t from, uint32_t to, const wire::DirectedMessage&){};
    /// Submits the formatted line for the local seat and returns the full report status.
    /// Null is fatal in a network mission.
    uint32_t (*report)(void*, std::string_view){};
};

/// Sends a guaranteed team byte to an occupied mirrored seat.
/// @param[in,out] session match seats and resolved setup blocks
/// @param sender player originating the record
/// @param target destination seat index
/// @param value team byte to send
/// @param hooks guaranteed delivery service
/// @quirk Only setup role two is excluded, including when the value is zero.
void net_send_directed_byte(
    Session& session,
    const KingdomsPlayer& sender,
    uint8_t target,
    uint8_t value,
    const DirectedHooks& hooks
);

/// Redirects each unit's sight when a mirrored sender changes its team byte.
/// @param[in,out] session match seats, units and visibility maps
/// @param[in,out] receiver recipient in the match's player array
/// @param sender sending seat index
/// @param value new team byte, zero to return sight to the sender
/// @quirk A change between two nonzero values also repaints the whole inclusive range.
void net_handle_directed_byte(
    Session& session, KingdomsPlayer& receiver, uint8_t sender, uint8_t value
);

/// Sends a formatted line to selected remote players, then posts it locally.
/// @param[in,out] session match, outgoing record buffer and local chat service
/// @param sender speaking seat index
/// @param selected one selection byte per player
/// @param text terminated message text
/// @param channel local display channel
/// @param recipient terminated addressee label or null to omit the arrow and label
/// @param hooks network mission reporting service
/// @quirk An occupied speaker with the open flag reaches only seats with that flag.
void net_send_selected_chat(
    Session& session,
    uint8_t sender,
    std::span<const uint8_t, OA_KINGDOMS_PLAYER_COUNT> selected,
    const char* text,
    uint8_t channel,
    const char* recipient,
    const DirectedHooks& hooks
);

} // namespace oa::kingdoms::netgame::records

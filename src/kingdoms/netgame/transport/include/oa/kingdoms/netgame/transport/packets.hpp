// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/net.hpp"
#include "oa/netgame/transport/condenser.hpp"

#include <memory>
#include <span>
#include <string_view>

namespace oa::kingdoms::netgame::transport {

/// Classifies text entered in the network address box.
/// @param text terminated address or host name
/// @return zero for a host name or accepted address, 1 through 3 for bad syntax,
///         4 through 6 for a reserved first number
/// @quirk Three dots suffice even when the last one ends the text. Only the
///        first number is checked for a reserved range.
[[nodiscard]] uint8_t net_classify_dotted_address(const char* text) noexcept;

/// Services for the address box.
struct AddressHooks {
    void* context{};
    /// Returns localized text or the key itself when absent. Null is fatal.
    const char* (*lookup)(void*, const char* key){};
};

/// Looks up the message for an address check.
/// @param status whole status code
/// @param hooks lobby text service
/// @return borrowed message text, valid while the text table is loaded
[[nodiscard]] const char*
net_report_tcpip_address_status(uint32_t status, const AddressHooks& hooks);

/// Session-owned references and receive blocks, indexed from one.
struct PacketStorage {
    oa_ref32 manager{};
    oa_ref32 manager_operations{};
    oa_ref32 collector_operations{};
    std::span<std::unique_ptr<uint8_t[]>> receive_blocks{};
};

/// Operations on the session's pinned records. Each missing operation is fatal when used.
struct PacketHooks {
    void* context{};
    /// Sets the channel's reuse window in ticks from milliseconds. Null is fatal.
    void (*set_reuse)(void*, KingdomsNetChannel&, uint32_t milliseconds){};
    /// Sets the channel's send interval in ticks from milliseconds. Null is fatal.
    void (*set_interval)(void*, KingdomsNetChannel&, uint32_t milliseconds){};
    /// Marks the player unused and opens its record ring. Null is fatal.
    void (*open_player)(void*, KingdomsPlayerFrame&){};
    /// Releases the player's saved frame, ring and copy. Null is fatal.
    void (*close_player)(void*, KingdomsPlayerFrame&){};
    /// Releases the channel's buffers, their slots and its packets. Null is fatal.
    void (*close_channel)(void*, KingdomsNetChannel&){};
    /// Finds or opens a channel for the id, returning null on failure. A missing hook is fatal.
    KingdomsNetChannel* (*find)(void*, KingdomsSendQueue&, uint32_t id, uint32_t create){};
    /// Appends the sender's record to the channel and returns its full success word. Null is fatal.
    uint32_t (*enqueue)(void*, KingdomsNetChannel&, uint32_t sender, std::span<const uint8_t>){};
    /// Reserves the leading sequence word again if the queue has a frame. Null is fatal.
    void (*reset_frame)(void*, KingdomsSendQueue&){};
    /// Returns the buffer's full reuse decision for the retention time in ticks. Null is fatal.
    uint32_t (*eligible)(void*, oa_ref32 buffer, uint32_t ticks){};
    /// Unlinks all packets held by the buffer and empties it. Null is fatal.
    void (*clear_buffer)(void*, oa_ref32 buffer){};
    /// Rebuilds both channel pools and updates the resolved packet span. Null is fatal.
    uint32_t (*grow)(
        void*,
        KingdomsNetChannel&,
        uint32_t buffers,
        uint32_t packets,
        std::span<KingdomsNetPacket>&
    ){};
};

/// Starts the session's packet manager.
/// @param[out] queue session send queue
/// @param storage session references
/// @param hooks channel and receiver services
void net_create_packet_manager(
    KingdomsSendQueue& queue, const PacketStorage& storage, const PacketHooks& hooks
);

/// Starts the channels, clears the outgoing frame and opens the receiver.
/// @param[out] queue session send queue
/// @param storage references for the queue and its operation tables
/// @param hooks channel and receiver services
/// @return the initialized queue
KingdomsSendQueue& net_construct_packet_manager(
    KingdomsSendQueue& queue, const PacketStorage& storage, const PacketHooks& hooks
);

/// Closes the receiver before releasing the channels in reverse order.
/// @param[in,out] queue active send queue
/// @param[in,out] storage session references and owned receive blocks
/// @param hooks receiver and channel services
void net_destroy_packet_manager(
    KingdomsSendQueue& queue, PacketStorage& storage, const PacketHooks& hooks
);

/// Opens one receive slot per player.
/// @param[out] receiver frame receiver embedded in the queue
/// @param storage queue and receiver references
/// @param hooks player frame services
/// @return the initialized receiver
KingdomsFrameReceiver& net_construct_packet_collector(
    KingdomsFrameReceiver& receiver, const PacketStorage& storage, const PacketHooks& hooks
);

/// Releases the owned receive block and closes the player slots in reverse order.
/// @param[in,out] receiver active frame receiver
/// @param[in,out] storage receiver references and owned blocks
/// @param hooks player frame services
/// @quirk While a saved frame is active the held block is the one the receiver owns.
void net_destroy_packet_collector(
    KingdomsFrameReceiver& receiver, PacketStorage& storage, const PacketHooks& hooks
);

/// Initializes an idle channel without touching the unused ring entries.
/// @param[out] channel destination channel
/// @param hooks timing services
/// @return the initialized channel
KingdomsNetChannel&
net_construct_packet_channel(KingdomsNetChannel& channel, const PacketHooks& hooks);

/// Advances the channel pool cursor and claims the next packet.
/// @param[in,out] channel active channel with a nonempty packet pool
/// @param[in,out] pool resolved packet storage, replaced on growth
/// @param kind group of packets to send together
/// @param hooks retention, release and growth services
/// @return the claimed packet
/// @quirk Above the growth limit a busy buffer is released even inside the reuse window.
KingdomsNetPacket& net_take_packet_from_pool(
    KingdomsNetChannel& channel,
    std::span<KingdomsNetPacket>& pool,
    uint32_t kind,
    const PacketHooks& hooks
);

/// Appends a record to an already selected channel.
/// @param sender sending player id
/// @param[in,out] channel destination channel
/// @param bytes complete record
/// @param hooks channel services
/// @return the channel's enqueue result
[[nodiscard]] uint32_t net_enqueue_packet_drop_id(
    uint32_t sender,
    KingdomsNetChannel& channel,
    std::span<const uint8_t> bytes,
    const PacketHooks& hooks
);

/// Finds or opens a directed channel and queues a record on it.
/// @param[in,out] queue session send queue
/// @param sender sending player id
/// @param target destination player id
/// @param bytes complete record
/// @param hooks channel services
/// @return zero when no channel was available, otherwise its enqueue result
[[nodiscard]] uint32_t net_enqueue_directed_packet(
    KingdomsSendQueue& queue,
    uint32_t sender,
    uint32_t target,
    std::span<const uint8_t> bytes,
    const PacketHooks& hooks
);

/// Outgoing delivery state for a session.
struct FrameDelivery {
    oa::netgame::Condenser& condenser;
    const oa::netgame::NetTransport& wire;
    oa::netgame::TrafficStats& stats;
    uint32_t stored_only{};
    bool guaranteed{};
    bool simulate_loss{};
    int32_t loss_percent{};
};

/// Stamps and sends the assembled frame, then resets the queue for the next one.
/// @param[in,out] queue session send queue
/// @param sender local player id
/// @param channel destination and broadcast sequence
/// @param[in,out] frame resolved outgoing storage including the sequence word
/// @param[in,out] delivery session transport and traffic counters
/// @param hooks frame reset service
/// @return one, including when delivery fails
/// @quirk Only broadcasts carry the channel's current sequence.
[[nodiscard]] uint32_t net_send_channel_frame(
    KingdomsSendQueue& queue,
    uint32_t sender,
    const KingdomsNetChannel& channel,
    std::span<uint8_t> frame,
    FrameDelivery& delivery,
    const PacketHooks& hooks
);

} // namespace oa::kingdoms::netgame::transport

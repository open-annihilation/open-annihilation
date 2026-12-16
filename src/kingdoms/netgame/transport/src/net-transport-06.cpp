// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/transport/packets.hpp"

#include "oa/kingdoms/netgame/transport.hpp"
#include "oa/netgame/transport/wire.hpp"

#include <charconv>
#include <iterator>

namespace oa::kingdoms::netgame::transport {
namespace {
constexpr size_t address_limit = 15;
constexpr unsigned part_digits = 3;
constexpr unsigned required_dots = 3;
constexpr unsigned loopback = 127;
constexpr unsigned multicast_start = 224;
constexpr uint8_t accepted = 0;
constexpr uint8_t too_long = 1;
constexpr uint8_t wrong_parts = 2;
constexpr uint8_t bad_part = 3;
constexpr uint8_t local_address = 4;
constexpr uint8_t multicast_address = 5;
constexpr uint8_t zero_network = 6;
constexpr uint32_t open_if_missing = 1;
constexpr uint32_t packet_growth = 800;

/// Requires the session service at the point of use.
template <class F>
F require(F operation, const char* name) {
    if (!operation)
        not_implemented(name);
    return operation;
}
} // namespace

uint8_t net_classify_dotted_address(const char* text) noexcept {
    const std::string_view address{text};
    for (char c : address)
        if (c != '.' && (c < '0' || c > '9'))
            return accepted;
    if (address.empty())
        return accepted;
    if (address.size() > address_limit)
        return too_long;

    unsigned dots = 0;
    unsigned digits = 0;
    for (char c : address) {
        if (c == '.') {
            if (!digits)
                return bad_part;
            digits = 0;
            ++dots;
        } else if (++digits > part_digits) {
            return bad_part;
        }
    }
    if (dots != required_dots)
        return wrong_parts;

    unsigned first{};
    std::from_chars(text, text + address.size(), first);
    if (!first)
        return zero_network;
    if (first == loopback)
        return local_address;
    return first >= multicast_start ? multicast_address : accepted;
}

const char* net_report_tcpip_address_status(uint32_t status, const AddressHooks& hooks) {
    const char* key = "TCPIP_ADDRESS_IS_VALID";
    if (status >= too_long && status <= bad_part)
        key = "TCPIP_ADDRESS_MALFORMED";
    else if (status >= local_address && status <= zero_network)
        key = "TCPIP_ADDRESS_APPEARS_TO_BE_RESERVED";
    return require(hooks.lookup, "lookup_sorted_string")(hooks.context, key);
}

void net_create_packet_manager(
    KingdomsSendQueue& queue, const PacketStorage& storage, const PacketHooks& hooks
) {
    net_construct_packet_manager(queue, storage, hooks);
}

KingdomsSendQueue& net_construct_packet_manager(
    KingdomsSendQueue& queue, const PacketStorage& storage, const PacketHooks& hooks
) {
    queue.default_rate = OA_KINGDOMS_NET_DEFAULT_RATE;
    for (auto& channel : queue.channels)
        net_construct_packet_channel(channel, hooks);
    queue.frame_bytes = 0;
    queue.frame_used = 0;
    queue.frame_capacity = 0;
    net_construct_packet_collector(queue.receiver, storage, hooks);
    queue.operations = storage.manager_operations;
    return queue;
}

void net_destroy_packet_manager(
    KingdomsSendQueue& queue, PacketStorage& storage, const PacketHooks& hooks
) {
    queue.operations = storage.manager_operations;
    net_destroy_packet_collector(queue.receiver, storage, hooks);
    for (auto i = std::rbegin(queue.channels); i != std::rend(queue.channels); ++i)
        require(hooks.close_channel, "close_channel")(hooks.context, *i);
}

KingdomsFrameReceiver& net_construct_packet_collector(
    KingdomsFrameReceiver& receiver, const PacketStorage& storage, const PacketHooks& hooks
) {
    receiver.parent = storage.manager;
    receiver.zero = 0;
    receiver.from_id = UINT32_MAX;
    receiver.to_id = UINT32_MAX;
    receiver.held = 0;
    receiver.receive_buffer = 0;
    receiver.held_buffer = 0;
    for (auto& player : receiver.players)
        require(hooks.open_player, "open_player")(hooks.context, player);
    receiver.capacity = 0;
    receiver.held_from = UINT32_MAX;
    receiver.held_to = UINT32_MAX;
    receiver.length = 0;
    receiver.held_length = 0;
    receiver.operations = storage.collector_operations;
    return receiver;
}

void net_destroy_packet_collector(
    KingdomsFrameReceiver& receiver, PacketStorage& storage, const PacketHooks& hooks
) {
    receiver.operations = storage.collector_operations;
    const oa_ref32 owned = receiver.held_buffer ? receiver.held_buffer : receiver.receive_buffer;
    if (owned > storage.receive_blocks.size())
        not_implemented("receive block");
    if (owned)
        storage.receive_blocks[owned - 1].reset();
    for (auto i = std::rbegin(receiver.players); i != std::rend(receiver.players); ++i)
        require(hooks.close_player, "close_player")(hooks.context, *i);
}

KingdomsNetChannel&
net_construct_packet_channel(KingdomsNetChannel& channel, const PacketHooks& hooks) {
    channel.buffer_index = OA_KINGDOMS_NET_NO_ID;
    channel.interval_ticks = 0;
    channel.buffers = 0;
    channel.buffer_count = 0;
    channel.frame_number = OA_KINGDOMS_NET_NO_FRAME;
    channel.player_id = OA_KINGDOMS_NET_NO_ID;
    channel.reuse_ticks = 0;
    channel.packet_index = OA_KINGDOMS_NET_NO_ID;
    channel.pending_bytes = 0;
    channel.next_send_tick = 0;
    channel.packets = 0;
    channel.packet_count = 0;
    channel.queue_head = 0;
    channel.queue_tail = 0;
    channel.ring_write = OA_KINGDOMS_NET_NO_ID;
    channel.ring_count = 0;
    channel.ring_read = 0;
    require(hooks.set_reuse, "set_reuse")(hooks.context, channel, OA_KINGDOMS_NET_REUSE_MS_MIN);
    require(hooks.set_interval, "set_interval")(
        hooks.context, channel, OA_KINGDOMS_NET_DEFAULT_RATE
    );
    return channel;
}

KingdomsNetPacket& net_take_packet_from_pool(
    KingdomsNetChannel& channel,
    std::span<KingdomsNetPacket>& pool,
    uint32_t kind,
    const PacketHooks& hooks
) {
    for (;;) {
        uint32_t next = static_cast<uint32_t>(channel.packet_index) + 1u;
        if (next >= channel.packet_count)
            next = 0;
        if (next >= pool.size())
            not_implemented("packet pool");
        auto& packet = pool[next];
        const oa_ref32 buffer = packet.buffer;
        if (buffer) {
            if (!require(hooks.eligible, "net_note_reusable_buffer")(
                    hooks.context, buffer, channel.reuse_ticks
                ) &&
                channel.packet_count <= OA_KINGDOMS_NET_PACKET_POOL_LIMIT) {
                require(hooks.grow, "net_grow_packet_pools")(
                    hooks.context, channel, 0, packet_growth, pool
                );
                continue;
            }
            require(hooks.clear_buffer, "net_free_sent_packets")(hooks.context, buffer);
        }
        channel.packet_index = static_cast<int32_t>(next);
        packet.kind = kind;
        return packet;
    }
}

uint32_t net_enqueue_packet_drop_id(
    uint32_t sender,
    KingdomsNetChannel& channel,
    std::span<const uint8_t> bytes,
    const PacketHooks& hooks
) {
    return require(hooks.enqueue, "enqueue")(hooks.context, channel, sender, bytes);
}

uint32_t net_enqueue_directed_packet(
    KingdomsSendQueue& queue,
    uint32_t sender,
    uint32_t target,
    std::span<const uint8_t> bytes,
    const PacketHooks& hooks
) {
    auto* channel =
        require(hooks.find, "find_channel")(hooks.context, queue, target, open_if_missing);
    if (!channel)
        return 0;
    return net_enqueue_packet_drop_id(sender, *channel, bytes, hooks);
}

uint32_t net_send_channel_frame(
    KingdomsSendQueue& queue,
    uint32_t sender,
    const KingdomsNetChannel& channel,
    std::span<uint8_t> frame,
    FrameDelivery& delivery,
    const PacketHooks& hooks
) {
    if (frame.size() < OA_KINGDOMS_NET_FRAME_SEQUENCE_BYTES || queue.frame_used > frame.size())
        not_implemented("outgoing frame");
    const auto sequence = channel.player_id == 0 ? channel.frame_number : OA_KINGDOMS_NET_UNICAST;
    oa::netgame::store_u32(frame.data(), static_cast<uint32_t>(sequence));
    require(delivery.wire.send, "session_send");
    (void)net_log_send_size(
        delivery.condenser,
        delivery.wire,
        delivery.stats,
        sender,
        static_cast<uint32_t>(channel.player_id),
        frame.first(queue.frame_used),
        delivery.stored_only,
        delivery.guaranteed,
        delivery.simulate_loss,
        delivery.loss_percent
    );
    require(hooks.reset_frame, "reset_frame")(hooks.context, queue);
    return 1;
}

} // namespace oa::kingdoms::netgame::transport

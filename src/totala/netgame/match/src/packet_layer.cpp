// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/match/packet_layer.hpp"

#include "oa/netgame/dplay/engine.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace oa::netgame::match {
namespace {

// Largest datagram taken off the transport only to be dropped: the
// engine never queues a longer message.
constexpr uint32_t oversized_datagram_limit = dplay::receive_queue_bytes;

// The loss roll scales a 15-bit rand() value, 0..0x7fff; the platform's
// rand() may run wider.
int32_t rand15() {
    return std::rand() & static_cast<int32_t>(rand15_range - 1);
}

/// Stages one frame for its destination and sends it through the condenser as a FrameSink.
///
/// Uses guaranteed delivery while the layer asks for it, and the Game's
/// compression and simulated-loss options. Counts sent frames and failures.
///
/// @param context The PacketLayer.
/// @param from Transport id of the sending player.
/// @param to Destination transport id; 0 broadcasts.
/// @param frame Frame bytes, sequence header included.
/// @param size Frame length in bytes.
void send_bytes_to_player(
    void* context, uint32_t from, uint32_t to, const uint8_t* frame, std::size_t size
) {
    auto* layer = static_cast<PacketLayer*>(context);
    if (!condenser_stage(&layer->send_condenser, to, frame, static_cast<uint32_t>(size))) {
        ++layer->send_failures;
        return;
    }
    const auto flags = layer->guaranteed ? send_flag_guaranteed : 0u;
    const Game* options = layer->send_options;
    const bool compress = options == nullptr || options->compression_off == 0;
    const int32_t loss_percent = options != nullptr ? options->send_error_percent : 0;
    const auto result = condenser_send(
        &layer->send_condenser,
        layer->transport,
        &layer->traffic,
        from,
        flags,
        compress,
        loss_percent,
        rand15
    );
    if (result == transport_result::ok)
        ++layer->sent_frames;
    else
        ++layer->send_failures;
}

FrameSink sink_of(PacketLayer* layer) {
    return FrameSink{layer, send_bytes_to_player};
}

/// Empties the receive state so nothing waits to be parsed again.
///
/// @param[in,out] layer Queue to reset.
void reset_receive(PacketLayer* layer) {
    layer->pending = false;
    layer->queued = false;
}

/// Resets the receive state and the channels: channel 0 broadcasts, the other ten wait for a destination.
///
/// The game also sizes each channel's pools here, always at 2 send buffers
/// and 100 packets, channel 0 included; these channels have fixed storage.
///
/// @param[in,out] layer Queue whose channels are set up at its pacing.
void init_channels(PacketLayer* layer) {
    reset_receive(layer);
    send_channel_init(&layer->channels[0], broadcast_destination_id, layer->ticks_between_sends);
    for (std::size_t i = 1; i < channel_count; ++i)
        send_channel_init(&layer->channels[i], free_channel_id, layer->ticks_between_sends);
}

/// Tells whether a transport id still names a player of the bound player table.
///
/// @param layer Queue whose receiver holds the table.
/// @param id Transport id.
/// @return False without a bound table, or when no player record carries the id.
bool names_player(const PacketLayer* layer, uint32_t id) {
    return player_id_listed(layer->receiver.players, id);
}

/// Returns the channel for a destination, claiming a free slot for a new unicast id.
///
/// With every unicast slot taken, the first one whose destination no longer
/// names a player of the bound table (a player who left) is started again for
/// the new id; its queued records are dropped with it.
///
/// @param[in,out] layer Queue holding the channels.
/// @param to_id Destination transport id; 0 is the broadcast channel.
/// @return The channel, or null when every unicast slot is taken by a player still in the table.
SendChannel* channel_for(PacketLayer* layer, uint32_t to_id) {
    if (to_id == broadcast_destination_id)
        return &layer->channels[0];
    SendChannel* free_slot = nullptr;
    for (std::size_t i = 1; i < channel_count; ++i) {
        auto& channel = layer->channels[i];
        if (channel.destination_id == to_id)
            return &channel;
        if (free_slot == nullptr && channel.destination_id == free_channel_id)
            free_slot = &channel;
    }
    for (std::size_t i = 1;
         i < channel_count && free_slot == nullptr && layer->receiver.players.records != nullptr &&
         layer->receiver.players.count != 0;
         ++i)
        if (!names_player(layer, layer->channels[i].destination_id))
            free_slot = &layer->channels[i];
    if (free_slot != nullptr)
        send_channel_init(free_slot, to_id, layer->ticks_between_sends);
    return free_slot;
}

PeerFrameState* peer_of(PacketLayer* layer, uint32_t peer_id) {
    for (auto& peer : layer->receiver.peers)
        if (peer.peer_id == static_cast<int32_t>(peer_id))
            return &peer;
    return nullptr;
}

bool pop_any(PacketLayer* layer, int32_t tick, Packet* out) {
    for (auto& peer : layer->receiver.peers) {
        if (peer.peer_id == -1)
            break;
        auto& records = peer.records;
        const uint8_t* data = nullptr;
        uint16_t length = 0;
        if (pop_due_record(&records, tick, &data, &length)) {
            *out = Packet{PacketKind::record, records.from_id, records.to_id, length, data};
            return true;
        }
    }
    return false;
}

/// Makes a record ring split frames with the receiver's settings.
///
/// @param[out] records Ring to set.
/// @param receiver Receiver whose settings it takes.
void take_receiver_settings(PeerRecords& records, const FrameReceiver& receiver) {
    records.recorder_records = receiver.recorder_records;
    records.presence_records = receiver.presence_records;
    records.wide_records = receiver.wide_records;
    records.route_batches = receiver.route_batches;
}

// Parse a frame into its peer's ring. False when the ring was busy and the
// frame must wait.
bool unpack(
    PacketLayer* layer,
    const uint8_t* frame,
    uint32_t size,
    uint32_t from,
    uint32_t to,
    bool fresh,
    int32_t tick
) {
    auto* peer = frame_receiver_find_peer(&layer->receiver, from);
    if (peer == nullptr) {
        ++layer->dropped_frames;
        return true;
    }
    UnpackOutcome outcome{};
    take_receiver_settings(peer->records, layer->receiver);
    const auto error =
        unpack_frame_records(&peer->records, frame, size, tick, from, to, fresh, &outcome);
    if (error != WireError::ok) {
        ++layer->dropped_frames;
        return true;
    }
    return outcome == UnpackOutcome::unpacked;
}

void hold(
    bool* flag,
    bool* fresh_out,
    uint32_t* from_out,
    uint32_t* to_out,
    uint32_t* size_out,
    uint8_t* storage,
    const FrameDelivery& d
) {
    std::memcpy(storage, d.frame, d.size);
    *flag = true;
    *fresh_out = d.fresh;
    *from_out = d.from_id;
    *to_out = d.to_id;
    *size_out = static_cast<uint32_t>(d.size);
}

// Retry the waiting frames in arrival order; one whose peer's ring is still
// busy waits again.
void drain_waiting(PacketLayer* layer, int32_t tick) {
    if (layer->pending) {
        if (!unpack(
                layer,
                layer->pending_frame,
                layer->pending_size,
                layer->pending_from,
                layer->pending_to,
                layer->pending_fresh,
                tick
            ))
            return;
        layer->pending = false;
    }
    if (layer->queued) {
        if (!unpack(
                layer,
                layer->queued_frame,
                layer->queued_size,
                layer->queued_from,
                layer->queued_to,
                layer->queued_fresh,
                tick
            )) {
            std::memcpy(layer->pending_frame, layer->queued_frame, layer->queued_size);
            layer->pending = true;
            layer->pending_fresh = layer->queued_fresh;
            layer->pending_from = layer->queued_from;
            layer->pending_to = layer->queued_to;
            layer->pending_size = layer->queued_size;
        }
        layer->queued = false;
    }
}

// Take a datagram longer than the receive buffer off the transport and
// drop it; false when it cannot be taken off (beyond the limit, no memory
// or the transport refuses again), leaving it for a later call.
bool discard_oversized(PacketLayer* layer, uint32_t needed) {
    if (needed <= sizeof layer->rx || needed > oversized_datagram_limit ||
        layer->transport.receive == nullptr)
        return false;
    auto* scratch = static_cast<uint8_t*>(std::malloc(needed));
    if (scratch == nullptr)
        return false;
    uint32_t from = 0;
    uint32_t to = 0;
    uint32_t size = needed;
    const auto result =
        layer->transport.receive(layer->transport.context, &from, &to, scratch, &size);
    std::free(scratch);
    return result == transport_result::ok;
}

/// Takes the next record that is due and is not the key exchange's, which is
/// read here.
bool next_record(PacketLayer* layer, int32_t tick, Packet* out) {
    while (pop_any(layer, tick, out)) {
        if (out->size == 0 || out->data[0] != key_exchange_record_type)
            return true;
        cipher_read(&layer->cipher, out->from_id, {out->data, out->size});
        *out = Packet{};
    }
    return false;
}

/// Returns the whole player records behind the bound table of ids.
///
/// @param table The receiver's view, made by player_ids_of.
/// @return The OA_PLAYER_COUNT records, or null without a bound table.
const Player* player_records(const PlayerIdView& table) {
    if (table.count != OA_PLAYER_COUNT || table.stride != sizeof(Player))
        return nullptr;
    return reinterpret_cast<const Player*>(table.records);
}

/// Tells whether every other machine of the game has the game key.
///
/// A computer player has no key of its own: the player who runs it, on the
/// same machine, answers for it.
bool everyone_ready(const PacketLayer* layer) {
    const Player* players = player_records(layer->receiver.players);
    if (players == nullptr)
        return false;
    const auto remote = [](const Player& player) {
        return player.in_use != 0 && player.status == OA_PLAYER_STATUS_MIRRORED;
    };
    bool any = false;
    for (std::size_t i = 0; i < OA_PLAYER_COUNT; ++i) {
        const Player& player = players[i];
        if (!remote(player))
            continue;
        any = true;
        bool ready = cipher_ready(layer->cipher, player.player_id);
        for (std::size_t j = 0; j < OA_PLAYER_COUNT && !ready; ++j)
            ready = remote(players[j]) && player.machine_group != 0 &&
                    players[j].machine_group == player.machine_group &&
                    cipher_ready(layer->cipher, players[j].player_id);
        if (!ready)
            return false;
    }
    return any;
}

uint32_t send_through_cipher(
    void* context, uint32_t from, uint32_t to, uint32_t flags, const uint8_t* data, uint32_t size
) {
    auto* layer = static_cast<PacketLayer*>(context);
    auto& cipher = layer->cipher;
    if (cipher.encrypting && from == cipher.own_id &&
        (to == broadcast_destination_id ? everyone_ready(layer) : cipher_ready(cipher, to))) {
        const auto written = cipher_encrypt(&cipher, {data, size}, layer->cipher_tx);
        if (written != 0) {
            ++layer->encrypted_sent;
            return layer->plain_transport.send(
                layer->plain_transport.context,
                from,
                to,
                flags,
                layer->cipher_tx,
                static_cast<uint32_t>(written)
            );
        }
    }
    return layer->plain_transport.send(layer->plain_transport.context, from, to, flags, data, size);
}

uint32_t receive_through_cipher(
    void* context, uint32_t* from, uint32_t* to, uint8_t* buffer, uint32_t* size
) {
    auto* layer = static_cast<PacketLayer*>(context);
    const uint32_t capacity = *size;
    for (;;) {
        *size = capacity;
        const auto result =
            layer->plain_transport.receive(layer->plain_transport.context, from, to, buffer, size);
        if (result != transport_result::ok || *from == system_message_sender_id ||
            !cipher_packet({buffer, *size}))
            return result;
        // One no key opens is dropped, and the next is read in its place.
        const auto plain = cipher_decrypt(&layer->cipher, *from, {buffer, *size});
        if (plain != 0) {
            ++layer->encrypted_received;
            *size = static_cast<uint32_t>(plain);
            return result;
        }
        ++layer->encrypted_refused;
        ++layer->dropped_frames;
    }
}

// The transport a queue reads through once datagrams are read ahead of it:
// it sends as before, and receives the kept datagrams first.
uint32_t send_under(
    void* context, uint32_t from, uint32_t to, uint32_t flags, const uint8_t* data, uint32_t size
) {
    const auto& under = static_cast<TransportAhead*>(context)->under;
    return under.send != nullptr ? under.send(under.context, from, to, flags, data, size)
                                 : transport_result::no_connection;
}

uint32_t
receive_kept(void* context, uint32_t* from, uint32_t* to, uint8_t* buffer, uint32_t* size) {
    auto& ahead = *static_cast<TransportAhead*>(context);
    if (ahead.kept.empty())
        return ahead.under.receive != nullptr
                   ? ahead.under.receive(ahead.under.context, from, to, buffer, size)
                   : transport_result::no_connection;
    const DatagramAhead& oldest = ahead.kept.front();
    const auto length = static_cast<uint32_t>(oldest.bytes.size());
    const uint32_t room = *size;
    *size = length;
    if (length > room)
        return transport_result::buffer_too_small;
    *from = oldest.from_id;
    *to = oldest.to_id;
    std::copy(oldest.bytes.begin(), oldest.bytes.end(), buffer);
    ahead.kept.pop_front();
    return transport_result::ok;
}

// What a datagram is opened with to look at it: a condenser and a ring of its
// own, so that the queue's sequences and waiting records stay as they are.
struct Glass {
    Condenser condenser{};
    PeerRecords records{};
    uint8_t frame[sizeof(PacketLayer::rx)]{};
};

// Gives one kept datagram to the condenser that opens it for a look.
uint32_t
look_receive(void* context, uint32_t* from, uint32_t* to, uint8_t* buffer, uint32_t* size) {
    const auto& datagram = *static_cast<const DatagramAhead*>(context);
    if (datagram.bytes.size() > *size)
        return transport_result::buffer_too_small;
    *from = datagram.from_id;
    *to = datagram.to_id;
    *size = static_cast<uint32_t>(datagram.bytes.size());
    std::copy(datagram.bytes.begin(), datagram.bytes.end(), buffer);
    return transport_result::ok;
}

// Every packet handed out is counted by its first byte.
bool delivered(PacketLayer* layer, const Packet* out) {
    if (out->size != 0)
        traffic_stats_count_record(
            &layer->traffic, out->data[0], out->size, TrafficChannel::received
        );
    return true;
}

} // namespace

void packet_layer_create(PacketLayer* layer) noexcept {
    layer->transport = NetTransport{};
    layer->plain_transport = NetTransport{};
    cipher_stop(&layer->cipher);
    layer->guaranteed = false;
    layer->send_options = nullptr;
    layer->ticks_between_sends = send_pacing(0).ticks_between_sends;
    layer->sent_frames = layer->send_failures = layer->dropped_frames = 0;
    layer->encrypted_sent = layer->encrypted_received = layer->encrypted_refused = 0;
    for (auto& channel : layer->channels)
        send_channel_init(&channel, free_channel_id, layer->ticks_between_sends);
    condenser_init(&layer->send_condenser);
    condenser_init(&layer->receive_condenser);
    layer->traffic = TrafficStats{};
    layer->receiver.players = {};
    frame_receiver_init(&layer->receiver);
    reset_receive(layer);
}

bool packet_layer_set_rate(PacketLayer* layer, int32_t sends_per_second) noexcept {
    const auto pacing = send_pacing(sends_per_second);
    if (!pacing.layer_enabled)
        return false;
    layer->ticks_between_sends = pacing.ticks_between_sends;
    for (auto& channel : layer->channels)
        channel.ticks_between_sends = pacing.ticks_between_sends;
    return true;
}

void packet_layer_start(PacketLayer* layer, const NetTransport& transport) noexcept {
    layer->transport = transport;
    cipher_stop(&layer->cipher);
    init_channels(layer);
}

void packet_layer_start_cipher(
    PacketLayer* layer,
    bool hosting,
    uint32_t own_id,
    const std::optional<std::array<uint8_t, 32>>& copy_key,
    const CipherSeed& seed
) noexcept {
    // Under a read-ahead, whose kept datagrams are plain already; over it,
    // each would read through the other without end.
    auto& transport = layer->transport.receive == receive_kept
                          ? static_cast<TransportAhead*>(layer->transport.context)->under
                          : layer->transport;
    if (!layer->cipher.on)
        layer->plain_transport = transport;
    layer->encrypted_sent = layer->encrypted_received = layer->encrypted_refused = 0;
    cipher_start(&layer->cipher, hosting, own_id, copy_key, seed);
    transport = NetTransport{layer, send_through_cipher, receive_through_cipher};
}

void packet_layer_set_encrypting(PacketLayer* layer, bool running) noexcept {
    layer->cipher.encrypting = running && layer->cipher.on;
}

WireError packet_layer_send(
    PacketLayer* layer,
    uint32_t from_id,
    uint32_t to_id,
    const uint8_t* record,
    std::size_t size,
    uint32_t now_time
) noexcept {
    if (layer == nullptr || record == nullptr)
        return WireError::bad_argument;
    auto* channel = channel_for(layer, to_id);
    if (channel == nullptr)
        return WireError::overflow;
    const auto error = send_channel_queue(channel, from_id, record, size, now_time, sink_of(layer));
    if (error == WireError::ok && size != 0)
        traffic_stats_count_record(
            &layer->traffic, record[0], static_cast<uint32_t>(size), TrafficChannel::sent
        );
    return error;
}

void packet_layer_flush(PacketLayer* layer, uint32_t now_time, bool force) noexcept {
    const auto sink = sink_of(layer);
    std::size_t at = 0;
    for (auto message = cipher_next_message(&layer->cipher, now_time, &at); !message.empty();
         message = cipher_next_message(&layer->cipher, now_time, &at))
        (void)send_channel_queue(
            &layer->channels[0],
            layer->cipher.own_id,
            message.data(),
            message.size(),
            now_time,
            sink
        );
    for (auto& channel : layer->channels)
        if (channel.destination_id != free_channel_id)
            (void)send_channel_flush(&channel, now_time, force, sink);
}

bool packet_layer_receive(PacketLayer* layer, int32_t tick, Packet* out) noexcept {
    if (layer == nullptr || out == nullptr)
        return false;
    *out = Packet{};
    for (;;) {
        if (next_record(layer, tick, out))
            return delivered(layer, out);
        // A waiting frame is parsed before another datagram is read, and the
        // call ends on what it made due: nothing read later, a system message
        // included, overtakes its records.
        if (layer->pending || layer->queued) {
            drain_waiting(layer, tick);
            return next_record(layer, tick, out) && delivered(layer, out);
        }
        uint32_t from = 0;
        uint32_t to = 0;
        uint32_t size = sizeof layer->rx;
        const auto result = condenser_receive(
            &layer->receive_condenser,
            layer->transport,
            &layer->traffic,
            &from,
            &to,
            layer->rx,
            &size
        );
        if (result == transport_result::buffer_too_small) {
            ++layer->dropped_frames;
            if (!discard_oversized(layer, size))
                return false;
            continue;
        }
        if (result != transport_result::ok)
            return false;
        if (from == system_message_sender_id) {
            *out = Packet{PacketKind::system, from, to, size, layer->rx};
            return delivered(layer, out);
        }
        FrameDeliveries deliveries{};
        if (frame_receiver_accept(&layer->receiver, from, to, layer->rx, size, &deliveries) !=
            WireError::ok) {
            ++layer->dropped_frames;
            continue;
        }
        for (uint8_t i = 0; i < deliveries.count; ++i) {
            const auto& d = deliveries.items[i];
            if (layer->pending) {
                hold(
                    &layer->queued,
                    &layer->queued_fresh,
                    &layer->queued_from,
                    &layer->queued_to,
                    &layer->queued_size,
                    layer->queued_frame,
                    d
                );
                continue;
            }
            if (!unpack(
                    layer, d.frame, static_cast<uint32_t>(d.size), d.from_id, d.to_id, d.fresh, tick
                ))
                hold(
                    &layer->pending,
                    &layer->pending_fresh,
                    &layer->pending_from,
                    &layer->pending_to,
                    &layer->pending_size,
                    layer->pending_frame,
                    d
                );
        }
    }
}

void packet_layer_read_ahead(
    PacketLayer* layer, TransportAhead* ahead, void* context, RecordGlance glance
) noexcept {
    if (layer == nullptr || ahead == nullptr || glance == nullptr)
        return;
    if (layer->transport.context != ahead) {
        ahead->under = layer->transport;
        ahead->kept.clear();
        layer->transport = NetTransport{ahead, send_under, receive_kept};
    }
    if (ahead->under.receive == nullptr)
        return;
    std::unique_ptr<Glass> glass;
    while (ahead->kept.size() < datagrams_ahead_limit) {
        DatagramAhead datagram;
        datagram.bytes.resize(sizeof layer->rx);
        auto size = static_cast<uint32_t>(datagram.bytes.size());
        // One too long to decode stays in the transport, for
        // packet_layer_receive() to drop.
        if (ahead->under.receive(
                ahead->under.context,
                &datagram.from_id,
                &datagram.to_id,
                datagram.bytes.data(),
                &size
            ) != transport_result::ok)
            return;
        datagram.bytes.resize(size);
        datagram.bytes.shrink_to_fit();
        ahead->kept.push_back(std::move(datagram));
        DatagramAhead& kept = ahead->kept.back();
        if (kept.from_id == system_message_sender_id)
            continue;
        if (!glass)
            glass = std::make_unique<Glass>();
        condenser_init(&glass->condenser);
        uint32_t from = 0;
        uint32_t to = 0;
        size = sizeof glass->frame;
        if (condenser_receive(
                &glass->condenser,
                NetTransport{&kept, nullptr, look_receive},
                nullptr,
                &from,
                &to,
                glass->frame,
                &size
            ) != transport_result::ok ||
            size <= frame_header_bytes)
            continue;
        peer_records_reset(&glass->records);
        take_receiver_settings(glass->records, layer->receiver);
        glass->records.record_layout = layer->receiver.record_layout;
        UnpackOutcome outcome{};
        if (unpack_frame_records(
                &glass->records, glass->frame, size, 0, from, to, false, &outcome
            ) != WireError::ok)
            continue;
        const uint8_t* record = nullptr;
        uint16_t length = 0;
        while (pop_due_record(&glass->records, 0, &record, &length))
            glance(context, from, record, length);
    }
}

void packet_layer_release_peer(PacketLayer* layer, uint32_t peer_id) noexcept {
    if (auto* peer = peer_of(layer, peer_id)) {
        peer_records_reset(&peer->records);
        peer->saved_length = 0;
    }
    for (std::size_t i = 1; i < channel_count; ++i)
        if (layer->channels[i].destination_id == peer_id)
            send_channel_init(&layer->channels[i], free_channel_id, layer->ticks_between_sends);
}

bool packet_layer_idle(const PacketLayer* layer) noexcept {
    if (layer->pending || layer->queued)
        return false;
    for (const auto& peer : layer->receiver.peers)
        if (peer.records.count != 0)
            return false;
    return true;
}

} // namespace oa::netgame::match

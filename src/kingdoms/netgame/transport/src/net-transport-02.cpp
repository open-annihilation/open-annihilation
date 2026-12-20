// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/transport/condenser.hpp"

#include "oa/base/rand15.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/transport.hpp"

namespace oa::kingdoms::netgame::transport {
namespace net = oa::netgame;

uint8_t net_player_data_size() noexcept {
    return net::create_player_data_bytes;
}

bool net_grow_datagram_buffer(
    net::Condenser& condenser, uint32_t target, std::span<const uint8_t> payload
) noexcept {
    if (payload.size() > net::condenser_stage_bytes)
        return false;
    return net::condenser_stage(
        &condenser, target, payload.data(), static_cast<uint32_t>(payload.size())
    );
}

uint32_t net_send_condenser_frame(
    net::Condenser& condenser,
    const net::NetTransport& wire,
    net::TrafficStats& stats,
    uint32_t sender,
    uint32_t stored_only,
    bool guaranteed,
    bool simulate_loss,
    int32_t loss_percent
) noexcept {
    const auto flags = guaranteed ? net::send_flag_guaranteed : 0u;
    const auto loss = simulate_loss && !guaranteed ? loss_percent : 0;
    return net::condenser_send(
        &condenser, wire, &stats, sender, flags, stored_only == 0, loss, oa::base::rand15::rand15
    );
}

uint32_t net_decode_condenser_frame(
    net::Condenser& condenser,
    net::session::Session& session,
    net::TrafficStats& stats,
    uint8_t* packet,
    uint32_t& size,
    const net::NetTransport* wire
) noexcept {
    return net::condenser_receive(
        &condenser,
        wire ? *wire : net::session::session_transport(&session),
        &stats,
        &session.recv_from,
        &session.recv_to,
        packet,
        &size
    );
}

bool net_note_repeated_packet(
    KingdomsGame& game,
    net::session::Session& session,
    net::TrafficStats& stats,
    std::span<uint8_t> packet,
    const net::NetTransport* frames
) noexcept {
    if ((game.send_enable & OA_KINGDOMS_SEND_ENABLE) == 0)
        return false;
    if (frames && !frames->receive)
        not_implemented("net_receive_into_ring");

    uint32_t size = game.receive_capacity;
    if (size > packet.size())
        return false;
    for (;;) {
        const auto status =
            frames ? frames->receive(
                         frames->context, &session.recv_from, &session.recv_to, packet.data(), &size
                     )
                   : net::session::session_receive(&session, packet.data(), &size);
        if (status == net::transport_result::ok)
            break;
        if (status != net::transport_result::buffer_too_small || size <= game.receive_capacity ||
            size > packet.size())
            return false;
        // The owner reserves the entire slot. Growing it keeps the same game reference.
        game.receive_capacity = size;
    }
    if (packet.empty() || size > game.receive_capacity)
        return false;
    constexpr auto received = net::TrafficChannel::received;
    net::traffic_stats_count_record(
        &stats, packet.front(), size, received, records::kingdoms_record_layout().last_type
    );
    if (!frames)
        net_count_datagram(stats, size, 0, 0);
    return true;
}

std::span<const std::string_view> not_implemented_condenser() noexcept {
    static constexpr std::string_view pending[] = {
        "net_grow_datagram_buffer (shared stage reserves the header and cannot grow)",
        "net_decode_condenser_frame (shared decoder rejects empty and oversized bodies)",
    };
    return pending;
}

} // namespace oa::kingdoms::netgame::transport

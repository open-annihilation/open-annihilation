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

} // namespace oa::kingdoms::netgame::transport

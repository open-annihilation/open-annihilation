// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The route one battle installs through the relay. Datagrams that do not
// fit in one relay record are refused. A stream is split into records the
// relay accepts, and the far side joins those records back into one stream.
#include "oa/boneyards/tunnel/overlay_route.hpp"

#include "oa/boneyards/tunnel/stream.hpp"

#include <cstring>
#include <span>

namespace oa::boneyards::tunnel {
namespace {

TunnelRoute g_route;

OverlayIp address_of(const uint8_t ip[4]) {
    OverlayIp overlay{};
    if (ip != nullptr)
        std::memcpy(overlay.octet, ip, 4);
    return overlay;
}

bool route_claims(void* context, const uint8_t ip[4]) {
    return static_cast<const TunnelRoute*>(context)->claims(ip);
}

bool route_self(void* context, uint8_t ip[4]) {
    return static_cast<const TunnelRoute*>(context)->self_address(ip);
}

bool route_send_datagram(
    void* context,
    const uint8_t to[4],
    uint16_t source_port,
    uint16_t destination_port,
    const uint8_t* bytes,
    std::size_t size
) {
    return static_cast<TunnelRoute*>(context)->send_datagram(
        to, source_port, destination_port, bytes, size
    );
}

bool route_send_stream(
    void* context,
    const uint8_t to[4],
    uint16_t source_port,
    uint16_t destination_port,
    const uint8_t* bytes,
    std::size_t size
) {
    return static_cast<TunnelRoute*>(context)->send_stream(
        to, source_port, destination_port, bytes, size
    );
}

bool route_take(void* context, oa::netgame::sock::OverlayPacket* packet) {
    if (packet == nullptr)
        return false;
    return static_cast<TunnelRoute*>(context)->take(*packet);
}

void route_pump(void* context) {
    static_cast<TunnelRoute*>(context)->pump();
}

} // namespace

void TunnelRoute::show_failure() {
    if (failure_shown_)
        return;
    failure_shown_ = true;
    if (notice_ != nullptr)
        notice_(notice_context_);
}

bool TunnelRoute::install(
    const OverlayLaunch& launch, OverlayRouteNotice notice, void* notice_context
) {
    remove();
    launch_ = launch;
    notice_ = notice;
    notice_context_ = notice_context;
    OverlayIp self{};
    std::memcpy(self.octet, launch.overlay_ip, 4);
    if (!tunnel_.connect(
            launch.relay_host, launch.relay_port, self, launch.key_bytes(), launch.key_id
        )) {
        show_failure();
        return false;
    }
    installed_ = true;
    return true;
}

void TunnelRoute::remove() {
    if (installed_)
        tunnel_.finish(route_finish_ms);
    installed_ = false;
    failure_shown_ = false;
}

bool TunnelRoute::claims(const uint8_t ip[4]) const {
    return ip != nullptr && ip[0] == 10 && ip[1] == 66;
}

bool TunnelRoute::self_address(uint8_t ip[4]) const {
    if (!installed_ || ip == nullptr)
        return false;
    std::memcpy(ip, launch_.overlay_ip, 4);
    return true;
}

bool TunnelRoute::send_datagram(
    const uint8_t to[4],
    uint16_t source_port,
    uint16_t destination_port,
    const uint8_t* bytes,
    std::size_t size
) {
    if (size > max_payload_bytes)
        return false;
    const std::span<const uint8_t> payload(size == 0 ? nullptr : bytes, size);
    return tunnel_.send_datagram(address_of(to), source_port, destination_port, payload);
}

bool TunnelRoute::send_stream(
    const uint8_t to[4],
    uint16_t source_port,
    uint16_t destination_port,
    const uint8_t* bytes,
    std::size_t size
) {
    const OverlayIp destination = address_of(to);
    std::size_t offset = 0;
    do {
        const std::size_t chunk =
            size - offset > max_payload_bytes ? max_payload_bytes : size - offset;
        const std::span<const uint8_t> payload(chunk == 0 ? nullptr : bytes + offset, chunk);
        if (!tunnel_.send_stream(destination, source_port, destination_port, payload))
            return false;
        offset += chunk;
    } while (offset < size);
    return true;
}

bool TunnelRoute::take(oa::netgame::sock::OverlayPacket& packet) {
    if (!installed_)
        return false;
    Packet taken;
    if (!tunnel_.take(taken))
        return false;
    held_ = std::move(taken.bytes);
    std::memcpy(packet.source, taken.source.octet, 4);
    packet.source_port = taken.source_port;
    std::memcpy(packet.destination, taken.destination.octet, 4);
    packet.destination_port = taken.destination_port;
    packet.stream = taken.channel == Channel::stream;
    packet.bytes = held_.empty() ? nullptr : held_.data();
    packet.size = held_.size();
    return true;
}

void TunnelRoute::pump() {
    if (!installed_)
        return;
    tunnel_.pump();
    const Fault fault = tunnel_.fault();
    if (fault == Fault::cannot_connect || fault == Fault::cannot_resolve)
        show_failure();
}

void install_overlay_route(
    const OverlayLaunch& launch, OverlayRouteNotice notice, void* notice_context
) {
    if (!g_route.install(launch, notice, notice_context)) {
        remove_overlay_route();
        return;
    }
    oa::netgame::sock::OverlayRoute route{};
    route.context = &g_route;
    route.claims = route_claims;
    route.self_address = route_self;
    route.send_datagram = route_send_datagram;
    route.send_stream = route_send_stream;
    route.take = route_take;
    route.pump = route_pump;
    oa::netgame::sock::set_overlay_route(&route);
}

void remove_overlay_route() {
    oa::netgame::sock::set_overlay_route(nullptr);
    g_route.remove();
}

void pump_overlay_route() {
    g_route.pump();
}

} // namespace oa::boneyards::tunnel

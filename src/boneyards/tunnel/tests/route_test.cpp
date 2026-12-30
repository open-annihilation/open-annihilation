// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Two routes in one process through the shared in-process relay on
// 127.0.0.1: a datagram and a stream of bytes addressed to 10.66.x.y cross
// from one route to the other, and an address outside 10.66.0.0/16 is not
// claimed. An unreachable relay gives the notice once; a relay that refuses
// the handshake with a malformed challenge gives no notice, which is the
// shared route's current behaviour. A route that is removed still delivers
// the bytes sent just before.
#include "oa/boneyards/tunnel/hmac.hpp"
#include "oa/boneyards/tunnel/overlay_route.hpp"
#include "oa/boneyards/tunnel/stream.hpp"
#include "oa/netgame/socket/stream_socket.hpp"
#include "oa/test/check.hpp"

#include "test_relay.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace tunnel = oa::boneyards::tunnel;
using oa::boneyards::tunnel::test::TestRelay;

namespace {

constexpr int poll_limit = 5000;

struct NoticeCount {
    int calls{};
};

void count_notice(void* context) {
    ++static_cast<NoticeCount*>(context)->calls;
}

tunnel::OverlayIp overlay_of(const uint8_t ip[4]) {
    tunnel::OverlayIp overlay{};
    std::memcpy(overlay.octet, ip, 4);
    return overlay;
}

oa::boneyards::OverlayLaunch
launch_for(const uint8_t ip[4], std::string_view key, uint32_t key_id, uint16_t relay_port) {
    oa::boneyards::OverlayLaunch launch{};
    std::memcpy(launch.overlay_ip, ip, 4);
    std::memcpy(launch.key, key.data(), key.size());
    launch.key_len = key.size();
    launch.key_id = key_id;
    launch.relay_host = "127.0.0.1";
    launch.relay_port = relay_port;
    return launch;
}

std::span<const uint8_t> text_bytes(std::string_view text) {
    return std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

template <typename Ready>
bool pump_until(
    TestRelay& relay, tunnel::TunnelRoute& first, tunnel::TunnelRoute& second, Ready ready
) {
    for (int step = 0; step < poll_limit; ++step) {
        relay.pump();
        first.pump();
        second.pump();
        if (ready())
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

void two_routes_exchange() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    const std::array<uint8_t, 4> first_ip{10, 66, 1, 10};
    const std::array<uint8_t, 4> second_ip{10, 66, 1, 11};
    relay.add_key(overlay_of(first_ip.data()), text_bytes("alpha-key"), 11);
    relay.add_key(overlay_of(second_ip.data()), text_bytes("beta-key"), 12);

    tunnel::TunnelRoute first;
    tunnel::TunnelRoute second;
    NoticeCount first_notices{};
    NoticeCount second_notices{};
    OA_CHECK(first.install(
        launch_for(first_ip.data(), "alpha-key", 11, relay.port()), count_notice, &first_notices
    ));
    OA_CHECK(second.install(
        launch_for(second_ip.data(), "beta-key", 12, relay.port()), count_notice, &second_notices
    ));
    OA_CHECK(first.installed() && second.installed());

    const std::array<uint8_t, 4> outside{192, 168, 1, 10};
    const std::array<uint8_t, 4> neighbouring{10, 67, 1, 10};
    OA_CHECK(first.claims(second_ip.data()));
    OA_CHECK(!first.claims(outside.data()));
    OA_CHECK(!first.claims(neighbouring.data()));
    OA_CHECK(!first.claims(nullptr));
    std::array<uint8_t, 5> self{};
    self[4] = 0xee;
    OA_CHECK(first.self_address(self.data()));
    OA_CHECK(std::memcmp(self.data(), first_ip.data(), 4) == 0);
    OA_CHECK(self[4] == 0xee);
    OA_CHECK(second.self_address(self.data()));
    OA_CHECK(std::memcmp(self.data(), second_ip.data(), 4) == 0);
    OA_CHECK(self[4] == 0xee);

    OA_CHECK(first.send_datagram(second_ip.data(), 2300, 2400, text_bytes("unit").data(), 4));
    OA_CHECK(first.send_datagram(second_ip.data(), 2300, 2400, text_bytes("x").data(), 1));
    const std::vector<uint8_t> biggest(tunnel::max_payload_bytes, 0x5a);
    OA_CHECK(first.send_datagram(second_ip.data(), 2300, 2400, biggest.data(), biggest.size()));
    OA_CHECK(first.send_stream(second_ip.data(), 2300, 2301, text_bytes("y").data(), 1));
    std::vector<uint8_t> stream_bytes(tunnel::max_payload_bytes + 100);
    for (std::size_t index = 0; index < stream_bytes.size(); ++index)
        stream_bytes[index] = static_cast<uint8_t>(index % 251);
    OA_CHECK(
        first.send_stream(second_ip.data(), 2300, 2301, stream_bytes.data(), stream_bytes.size())
    );

    oa::netgame::sock::OverlayPacket datagram{};
    const bool got_datagram =
        pump_until(relay, first, second, [&] { return second.take(datagram) && !datagram.stream; });
    OA_CHECK(got_datagram);
    if (got_datagram) {
        OA_CHECK(std::memcmp(datagram.source, first_ip.data(), 4) == 0);
        OA_CHECK(std::memcmp(datagram.destination, second_ip.data(), 4) == 0);
        OA_CHECK(datagram.source_port == 2300 && datagram.destination_port == 2400);
        OA_CHECK(datagram.size == 4 && std::memcmp(datagram.bytes, "unit", 4) == 0);
    }
    oa::netgame::sock::OverlayPacket one_byte{};
    OA_CHECK(pump_until(relay, first, second, [&] {
        return second.take(one_byte) && !one_byte.stream;
    }));
    OA_CHECK(one_byte.size == 1 && one_byte.bytes[0] == static_cast<uint8_t>('x'));
    oa::netgame::sock::OverlayPacket largest{};
    OA_CHECK(pump_until(relay, first, second, [&] {
        return second.take(largest) && !largest.stream;
    }));
    OA_CHECK(largest.size == biggest.size());
    OA_CHECK(
        largest.size == biggest.size() &&
        std::memcmp(largest.bytes, biggest.data(), biggest.size()) == 0
    );

    oa::netgame::sock::OverlayPacket small_stream{};
    OA_CHECK(pump_until(relay, first, second, [&] {
        return second.take(small_stream) && small_stream.stream;
    }));
    OA_CHECK(small_stream.size == 1 && small_stream.bytes[0] == static_cast<uint8_t>('y'));
    OA_CHECK(small_stream.source_port == 2300 && small_stream.destination_port == 2301);

    std::vector<uint8_t> received;
    const bool got_stream = pump_until(relay, first, second, [&] {
        oa::netgame::sock::OverlayPacket packet{};
        while (second.take(packet)) {
            OA_CHECK(packet.stream);
            received.insert(received.end(), packet.bytes, packet.bytes + packet.size);
            if (received.size() >= stream_bytes.size())
                return true;
        }
        return false;
    });
    OA_CHECK(got_stream);
    OA_CHECK(received == stream_bytes);
    OA_CHECK(first_notices.calls == 0 && second_notices.calls == 0);

    const std::vector<uint8_t> too_big(tunnel::max_payload_bytes + 1, 0x22);
    OA_CHECK(!first.send_datagram(second_ip.data(), 2300, 2300, too_big.data(), too_big.size()));

    first.remove();
    second.remove();
    OA_CHECK(!first.installed() && !second.installed());
    oa::netgame::sock::OverlayPacket packet{};
    OA_CHECK(!first.take(packet));
    OA_CHECK(!first.self_address(self.data()));
    OA_CHECK(!first.send_datagram(second_ip.data(), 2300, 2300, text_bytes("unit").data(), 4));
    OA_CHECK(!first.send_stream(second_ip.data(), 2300, 2300, text_bytes("unit").data(), 4));
}

void installed_route_exchanges_through_the_socket_layer() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    const std::array<uint8_t, 4> global_ip{10, 66, 2, 10};
    const std::array<uint8_t, 4> peer_ip{10, 66, 2, 11};
    relay.add_key(overlay_of(global_ip.data()), text_bytes("gamma-key"), 21);
    relay.add_key(overlay_of(peer_ip.data()), text_bytes("delta-key"), 22);

    tunnel::TunnelRoute peer;
    NoticeCount global_notices{};
    NoticeCount peer_notices{};
    OA_CHECK(peer.install(
        launch_for(peer_ip.data(), "delta-key", 22, relay.port()), count_notice, &peer_notices
    ));
    tunnel::install_overlay_route(
        launch_for(global_ip.data(), "gamma-key", 21, relay.port()), count_notice, &global_notices
    );
    const oa::netgame::sock::OverlayRoute* route = oa::netgame::sock::overlay_route();
    OA_CHECK(route != nullptr);
    if (route == nullptr) {
        peer.remove();
        return;
    }
    auto pump_both = [&] {
        relay.pump();
        if (route->pump != nullptr)
            route->pump(route->context);
        peer.pump();
    };
    OA_CHECK(route->claims(route->context, peer_ip.data()));
    OA_CHECK(!route->take(route->context, nullptr));
    OA_CHECK(route->send_datagram(
        route->context, peer_ip.data(), 2300, 2400, text_bytes("unit").data(), 4
    ));
    OA_CHECK(route->send_stream(
        route->context, peer_ip.data(), 2300, 2401, text_bytes("orders").data(), 6
    ));

    oa::netgame::sock::OverlayPacket datagram{};
    bool got_datagram = false;
    for (int step = 0; step < poll_limit && !got_datagram; ++step) {
        pump_both();
        got_datagram = peer.take(datagram) && !datagram.stream;
        if (!got_datagram)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    OA_CHECK(got_datagram);
    OA_CHECK(datagram.size == 4 && std::memcmp(datagram.bytes, "unit", 4) == 0);
    oa::netgame::sock::OverlayPacket stream{};
    bool got_stream = false;
    for (int step = 0; step < poll_limit && !got_stream; ++step) {
        pump_both();
        got_stream = peer.take(stream) && stream.stream;
        if (!got_stream)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    OA_CHECK(got_stream);
    OA_CHECK(stream.size == 6 && std::memcmp(stream.bytes, "orders", 6) == 0);
    OA_CHECK(stream.source_port == 2300 && stream.destination_port == 2401);

    OA_CHECK(peer.send_datagram(global_ip.data(), 2400, 2300, text_bytes("shell").data(), 5));
    oa::netgame::sock::OverlayPacket reply{};
    bool got_reply = false;
    for (int step = 0; step < poll_limit && !got_reply; ++step) {
        pump_both();
        got_reply = route->take(route->context, &reply);
        if (!got_reply)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    OA_CHECK(got_reply);
    if (got_reply) {
        OA_CHECK(std::memcmp(reply.source, peer_ip.data(), 4) == 0);
        OA_CHECK(reply.size == 5 && std::memcmp(reply.bytes, "shell", 5) == 0);
    }
    OA_CHECK(global_notices.calls == 0 && peer_notices.calls == 0);
    tunnel::remove_overlay_route();
    OA_CHECK(oa::netgame::sock::overlay_route() == nullptr);
    peer.remove();
}

void unreachable_relay_notices_once() {
    NoticeCount notices{};
    oa::boneyards::OverlayLaunch launch{};
    launch.overlay_ip[0] = 10;
    launch.overlay_ip[1] = 66;
    launch.overlay_ip[2] = 0;
    launch.overlay_ip[3] = 2;
    launch.key[0] = 1;
    launch.key_len = 1;
    launch.key_id = 1;
    launch.relay_host = "127.0.0.1";
    launch.relay_port = 1;
    // A route removed before it is pumped shows nothing.
    tunnel::install_overlay_route(launch, count_notice, &notices);
    tunnel::remove_overlay_route();
    for (int step = 0; step < 20; ++step)
        tunnel::pump_overlay_route();
    OA_CHECK(notices.calls == 0);

    // A launch the relay cannot be opened for at all notices at install.
    tunnel::TunnelRoute unopenable;
    NoticeCount unopenable_notices{};
    oa::boneyards::OverlayLaunch no_port = launch;
    no_port.relay_port = 0;
    OA_CHECK(!unopenable.install(no_port, count_notice, &unopenable_notices));
    OA_CHECK(unopenable_notices.calls == 1);
    OA_CHECK(!unopenable.installed());

    tunnel::install_overlay_route(launch, count_notice, &notices);
    const oa::netgame::sock::OverlayRoute* route = oa::netgame::sock::overlay_route();
    OA_CHECK(route != nullptr);
    if (route != nullptr) {
        const uint8_t claimed[4] = {10, 66, 4, 5};
        const uint8_t outside[4] = {192, 168, 4, 5};
        OA_CHECK(route->claims(route->context, claimed));
        OA_CHECK(!route->claims(route->context, outside));
        uint8_t self[4]{};
        OA_CHECK(route->self_address(route->context, self));
        OA_CHECK(self[0] == 10 && self[1] == 66 && self[2] == 0 && self[3] == 2);
    }
    for (int step = 0; step < poll_limit && notices.calls == 0; ++step) {
        if (route != nullptr && route->pump != nullptr)
            route->pump(route->context);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    OA_CHECK(notices.calls == 1);
    for (int step = 0; step < 20; ++step)
        tunnel::pump_overlay_route();
    OA_CHECK(notices.calls == 1);
    tunnel::remove_overlay_route();
    OA_CHECK(oa::netgame::sock::overlay_route() == nullptr);

    // The notice is shown again for the next route.
    tunnel::TunnelRoute again;
    NoticeCount again_notices{};
    OA_CHECK(again.install(launch, count_notice, &again_notices));
    for (int step = 0; step < poll_limit && again_notices.calls == 0; ++step) {
        again.pump();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    OA_CHECK(again_notices.calls == 1);
    again.remove();
    OA_CHECK(again.install(launch, count_notice, &again_notices));
    for (int step = 0; step < poll_limit && again_notices.calls == 1; ++step) {
        again.pump();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    OA_CHECK(again_notices.calls == 2);
    again.remove();

    // A launch that cannot be opened leaves no route on the socket layer.
    tunnel::install_overlay_route(launch, count_notice, &notices);
    OA_CHECK(oa::netgame::sock::overlay_route() != nullptr);
    NoticeCount failed_notices{};
    tunnel::install_overlay_route(no_port, count_notice, &failed_notices);
    OA_CHECK(failed_notices.calls == 1);
    OA_CHECK(oa::netgame::sock::overlay_route() == nullptr);
}

void malformed_challenge_gives_no_notice() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    const std::array<uint8_t, 4> self_ip{10, 66, 3, 10};
    tunnel::TunnelRoute route;
    NoticeCount notices{};
    relay.add_key(overlay_of(self_ip.data()), text_bytes("alpha-key"), 11);
    OA_CHECK(route.install(
        launch_for(self_ip.data(), "alpha-key", 11, relay.port()), count_notice, &notices
    ));
    for (int step = 0; step < 200; ++step) {
        // The client tries again after a moment, which these steps can outlast.
        relay.arm_malformed();
        relay.pump();
        route.pump();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    // The relay sent only malformed challenges, so this client never answered
    // it and the handshake was refused. The notice is only for a relay that
    // cannot be reached, so none is shown here.
    OA_CHECK(relay.responses_seen() == 0);
    OA_CHECK(notices.calls == 0);
    route.remove();
}

// The bytes sent just before a route is removed still cross: a game that
// ends closes its session, which says that its player left, and takes the
// route off in the same step, with no pump between.
void removed_route_delivers_its_last_bytes() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    const std::array<uint8_t, 4> leaver_ip{10, 66, 3, 10};
    const std::array<uint8_t, 4> stayer_ip{10, 66, 3, 11};
    relay.add_key(overlay_of(leaver_ip.data()), text_bytes("leaver-key"), 31);
    relay.add_key(overlay_of(stayer_ip.data()), text_bytes("stayer-key"), 32);
    tunnel::TunnelRoute leaver;
    tunnel::TunnelRoute stayer;
    OA_CHECK(leaver.install(launch_for(leaver_ip.data(), "leaver-key", 31, relay.port()), nullptr));
    OA_CHECK(stayer.install(launch_for(stayer_ip.data(), "stayer-key", 32, relay.port()), nullptr));
    // Both are through the handshake once a first record has crossed.
    OA_CHECK(leaver.send_stream(stayer_ip.data(), 2300, 2301, text_bytes("hello").data(), 5));
    oa::netgame::sock::OverlayPacket packet{};
    OA_CHECK(pump_until(relay, leaver, stayer, [&] { return stayer.take(packet); }));

    OA_CHECK(leaver.send_stream(stayer_ip.data(), 2300, 2301, text_bytes("left").data(), 4));
    std::atomic<bool> removed{false};
    std::thread relaying([&] {
        while (!removed) {
            relay.pump();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });
    const auto started = std::chrono::steady_clock::now();
    leaver.remove();
    const auto took = std::chrono::steady_clock::now() - started;
    removed = true;
    relaying.join();
    OA_CHECK(!leaver.installed());
    // The relay's acknowledgement ends the wait, not the clock.
    OA_CHECK(took < std::chrono::milliseconds(tunnel::route_finish_ms));
    const bool heard = pump_until(relay, leaver, stayer, [&] { return stayer.take(packet); });
    OA_CHECK(heard);
    if (heard)
        OA_CHECK(packet.size == 4 && std::memcmp(packet.bytes, "left", 4) == 0);

    // A relay that never answers holds a route only for the set time.
    OA_CHECK(stayer.send_stream(leaver_ip.data(), 2300, 2301, text_bytes("late").data(), 4));
    const auto alone = std::chrono::steady_clock::now();
    stayer.remove();
    const auto waited = std::chrono::steady_clock::now() - alone;
    OA_CHECK(waited >= std::chrono::milliseconds(tunnel::route_finish_ms / 2));
    OA_CHECK(waited < std::chrono::milliseconds(tunnel::route_finish_ms * 5));
}

} // namespace

int main() {
    two_routes_exchange();
    installed_route_exchanges_through_the_socket_layer();
    unreachable_relay_notices_once();
    malformed_challenge_gives_no_notice();
    removed_route_delivers_its_last_bytes();
    return oa::test::check_exit_status();
}

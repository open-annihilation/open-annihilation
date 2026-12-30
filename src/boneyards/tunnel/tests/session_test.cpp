// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Two clients through an in-process relay on 127.0.0.1. The relay speaks the
// server side of the handshake and forwards a data frame to the session whose
// overlay address is the frame's destination. Nothing here dials any other address.
#include "oa/boneyards/tunnel.hpp"
#include "oa/boneyards/tunnel/hmac.hpp"
#include "oa/boneyards/tunnel/stream.hpp"
#include "oa/netgame/socket/stream_socket.hpp"
#include "oa/test/check.hpp"

#include "test_relay.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace tunnel = oa::boneyards::tunnel;
using oa::boneyards::tunnel::test::TestRelay;

namespace {

constexpr char loopback_text[] = "127.0.0.1";
constexpr int poll_limit = 5000;
// How long a pump loop waits when it must show that nothing arrives. Long enough
// that a frame already on the socket would have been delivered.
constexpr uint64_t quiet_ms = 300;

tunnel::OverlayIp address_of(uint8_t first, uint8_t second, uint8_t third, uint8_t fourth) {
    tunnel::OverlayIp address{};
    address.octet[0] = first;
    address.octet[1] = second;
    address.octet[2] = third;
    address.octet[3] = fourth;
    return address;
}

std::span<const uint8_t> text_bytes(std::string_view text) {
    return std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

std::array<uint8_t, 4> ordinal_bytes(uint32_t ordinal) {
    return {
        static_cast<uint8_t>((ordinal >> 24) & 0xffu),
        static_cast<uint8_t>((ordinal >> 16) & 0xffu),
        static_cast<uint8_t>((ordinal >> 8) & 0xffu),
        static_cast<uint8_t>(ordinal & 0xffu),
    };
}

bool ordinal_of(const tunnel::Packet& packet, uint32_t& ordinal) {
    if (packet.bytes.size() != 4)
        return false;
    ordinal = (uint32_t{packet.bytes[0]} << 24) | (uint32_t{packet.bytes[1]} << 16) |
              (uint32_t{packet.bytes[2]} << 8) | uint32_t{packet.bytes[3]};
    return true;
}

bool payload_is(const tunnel::Packet& packet, std::string_view text) {
    if (packet.bytes.size() != text.size())
        return false;
    for (size_t index = 0; index < text.size(); ++index) {
        if (packet.bytes[index] != static_cast<uint8_t>(text[index]))
            return false;
    }
    return true;
}

void report_tunnel(const char* name, const tunnel::Tunnel& client) {
    std::fprintf(
        stderr,
        "%s state %u fault %s\n",
        name,
        static_cast<unsigned>(client.state()),
        tunnel::Tunnel::fault_text(client.fault())
    );
}

struct Clock {
    uint64_t now{1000000};
};

uint64_t clock_now(void* context) {
    return static_cast<Clock*>(context)->now;
}

template <typename Ready>
bool wait_for(
    TestRelay& relay, tunnel::Tunnel* first, tunnel::Tunnel* second, Clock& clock, Ready ready
) {
    for (int step = 0; step < poll_limit; ++step) {
        relay.pump();
        if (first != nullptr)
            first->pump();
        if (second != nullptr)
            second->pump();
        if (ready())
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        clock.now += 1;
    }
    return false;
}

void bind_clock(tunnel::Tunnel& client, Clock& clock) {
    client.set_clock(clock_now, &clock);
}

bool open_pair(
    TestRelay& relay,
    tunnel::Tunnel& first,
    tunnel::Tunnel& second,
    Clock& clock,
    tunnel::OverlayIp first_ip,
    std::string_view first_key,
    uint32_t first_id,
    tunnel::OverlayIp second_ip,
    std::string_view second_key,
    uint32_t second_id
) {
    relay.add_key(first_ip, text_bytes(first_key), first_id);
    relay.add_key(second_ip, text_bytes(second_key), second_id);
    bind_clock(first, clock);
    bind_clock(second, clock);
    if (!first.connect(loopback_text, relay.port(), first_ip, text_bytes(first_key), first_id))
        return false;
    if (!second.connect(loopback_text, relay.port(), second_ip, text_bytes(second_key), second_id))
        return false;
    return wait_for(relay, &first, &second, clock, [&] {
        return first.state() == tunnel::State::open && second.state() == tunnel::State::open;
    });
}

bool wait_until_attached(
    TestRelay& relay,
    tunnel::Tunnel& first,
    tunnel::Tunnel& second,
    Clock& clock,
    tunnel::OverlayIp first_ip,
    tunnel::OverlayIp second_ip
) {
    return wait_for(relay, &first, &second, clock, [&] {
        return relay.handshakes(first_ip) >= 1 && relay.handshakes(second_ip) >= 1;
    });
}

bool stays_quiet(TestRelay& relay, tunnel::Tunnel& first, tunnel::Tunnel& second, Clock& clock) {
    const uint64_t started = clock.now;
    bool leaked = false;
    const bool finished = wait_for(relay, &first, &second, clock, [&] {
        tunnel::Packet packet;
        if (first.take(packet) || second.take(packet)) {
            leaked = true;
            return true;
        }
        return clock.now - started >= quiet_ms;
    });
    return finished && !leaked;
}

void rejects_a_bad_request() {
    tunnel::Tunnel client;
    const auto self = address_of(10, 66, 1, 10);
    const auto key = text_bytes("alpha-key");
    OA_CHECK(!client.connect("", 1, self, key, 1));
    OA_CHECK(client.state() == tunnel::State::idle);
    OA_CHECK(!client.connect(loopback_text, 0, self, key, 1));
    OA_CHECK(!client.connect(loopback_text, 1, self, {}, 1));
    OA_CHECK(!client.send_datagram(address_of(10, 66, 1, 11), 2300, 2300, text_bytes("no")));
    OA_CHECK(!client.send_stream(address_of(10, 66, 1, 11), 2300, 2300, text_bytes("no")));
}

void exchange_datagrams_and_stream_bytes() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel first;
    tunnel::Tunnel second;
    const auto first_ip = address_of(10, 66, 1, 10);
    const auto second_ip = address_of(10, 66, 1, 11);
    if (!open_pair(
            relay, first, second, clock, first_ip, "alpha-key", 1, second_ip, "beta-key", 2
        )) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    if (!wait_until_attached(relay, first, second, clock, first_ip, second_ip)) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }

    std::vector<uint8_t> too_big(tunnel::max_payload_bytes + 1, 0x22);
    std::vector<uint8_t> biggest(tunnel::max_payload_bytes, 0x11);
    OA_CHECK(!first.send_datagram(second_ip, 2300, 2300, too_big));
    OA_CHECK(first.send_datagram(second_ip, 2300, 2300, text_bytes("unit")));
    OA_CHECK(first.send_stream(second_ip, 47624, 100, text_bytes("orders")));
    OA_CHECK(first.send_datagram(second_ip, 2300, 2300, {}));
    OA_CHECK(first.send_datagram(second_ip, 2300, 2300, biggest));
    OA_CHECK(second.send_datagram(first_ip, 2300, 2350, text_bytes("shell")));
    OA_CHECK(second.send_stream(first_ip, 2000, 2001, text_bytes("plan")));

    std::vector<tunnel::Packet> to_second;
    std::vector<tunnel::Packet> to_first;
    const bool arrived = wait_for(relay, &first, &second, clock, [&] {
        tunnel::Packet packet;
        while (second.take(packet))
            to_second.push_back(std::move(packet));
        while (first.take(packet))
            to_first.push_back(std::move(packet));
        return to_second.size() >= 4 && to_first.size() >= 2;
    });
    if (!arrived) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        std::fprintf(stderr, "arrived %zu and %zu\n", to_second.size(), to_first.size());
        OA_CHECK(false);
        return;
    }
    OA_CHECK(to_second.size() == 4);
    OA_CHECK(to_first.size() == 2);
    OA_CHECK(payload_is(to_second[0], "unit"));
    OA_CHECK(to_second[0].channel == tunnel::Channel::datagram);
    OA_CHECK(!to_second[0].control);
    OA_CHECK(to_second[0].source == first_ip);
    OA_CHECK(to_second[0].source_port == 2300);
    OA_CHECK(to_second[0].destination_port == 2300);
    OA_CHECK(payload_is(to_second[1], "orders"));
    OA_CHECK(to_second[1].channel == tunnel::Channel::stream);
    OA_CHECK(to_second[1].control);
    OA_CHECK(to_second[1].source_port == 47624);
    OA_CHECK(to_second[1].destination_port == 100);
    OA_CHECK(to_second[2].bytes.empty());
    OA_CHECK(to_second[2].channel == tunnel::Channel::datagram);
    OA_CHECK(to_second[3].bytes.size() == tunnel::max_payload_bytes);
    OA_CHECK(to_second[3].bytes[0] == 0x11);
    OA_CHECK(payload_is(to_first[0], "shell"));
    OA_CHECK(to_first[0].channel == tunnel::Channel::datagram);
    OA_CHECK(to_first[0].destination_port == 2350);
    OA_CHECK(payload_is(to_first[1], "plan"));
    OA_CHECK(to_first[1].channel == tunnel::Channel::stream);
    OA_CHECK(!to_first[1].control);

    relay.replay_last(second_ip);
    OA_CHECK(stays_quiet(relay, first, second, clock));

    first.close();
    OA_CHECK(first.state() == tunnel::State::closed);
    OA_CHECK(!first.send_datagram(second_ip, 2300, 2300, text_bytes("late")));
}

void cut_mid_stream_delivers_once() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel first;
    tunnel::Tunnel second;
    const auto first_ip = address_of(10, 66, 2, 10);
    const auto second_ip = address_of(10, 66, 2, 11);
    if (!open_pair(
            relay, first, second, clock, first_ip, "alpha-key", 1, second_ip, "beta-key", 2
        )) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    if (!wait_until_attached(relay, first, second, clock, first_ip, second_ip)) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    relay.pause_read(first_ip, true);
    OA_CHECK(first.send_datagram(second_ip, 2300, 2300, text_bytes("one")));
    OA_CHECK(first.send_datagram(second_ip, 2300, 2300, text_bytes("two")));
    OA_CHECK(first.send_datagram(second_ip, 2300, 2300, text_bytes("three")));
    if (!stays_quiet(relay, first, second, clock)) {
        OA_CHECK(false);
        return;
    }
    const int before = relay.handshakes(first_ip);
    relay.cut(first_ip);
    std::vector<tunnel::Packet> got;
    const bool arrived = wait_for(relay, &first, &second, clock, [&] {
        tunnel::Packet packet;
        while (second.take(packet))
            got.push_back(std::move(packet));
        return got.size() >= 3 && first.state() == tunnel::State::open;
    });
    if (!arrived) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        std::fprintf(
            stderr, "after cut %zu handshakes %d\n", got.size(), relay.handshakes(first_ip)
        );
        OA_CHECK(false);
        return;
    }
    OA_CHECK(got.size() == 3);
    OA_CHECK(payload_is(got[0], "one"));
    OA_CHECK(payload_is(got[1], "two"));
    OA_CHECK(payload_is(got[2], "three"));
    OA_CHECK(relay.handshakes(first_ip) > before);
}

void malformed_challenge_is_refused() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel client;
    bind_clock(client, clock);
    const auto self = address_of(10, 66, 3, 10);
    relay.add_key(self, text_bytes("alpha-key"), 1);
    relay.arm_malformed();
    OA_CHECK(client.connect(loopback_text, relay.port(), self, text_bytes("alpha-key"), 1));
    const bool refused = wait_for(relay, &client, nullptr, clock, [&] {
        return client.fault() == tunnel::Fault::malformed_challenge &&
               client.state() == tunnel::State::waiting;
    });
    if (!refused) {
        report_tunnel("client", client);
        OA_CHECK(false);
        return;
    }
    OA_CHECK(relay.responses_seen() == 0);
    OA_CHECK(client.state() != tunnel::State::open);
}

void go_away_reconnects() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel first;
    tunnel::Tunnel second;
    const auto first_ip = address_of(10, 66, 4, 10);
    const auto second_ip = address_of(10, 66, 4, 11);
    if (!open_pair(
            relay, first, second, clock, first_ip, "alpha-key", 1, second_ip, "beta-key", 2
        )) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    if (!wait_until_attached(relay, first, second, clock, first_ip, second_ip)) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    const int before = relay.handshakes(first_ip);
    const uint64_t started = clock.now;
    relay.send_go_away(first_ip);
    const bool back = wait_for(relay, &first, &second, clock, [&] {
        return relay.handshakes(first_ip) > before && first.state() == tunnel::State::open;
    });
    if (!back) {
        report_tunnel("first", first);
        OA_CHECK(false);
        return;
    }
    OA_CHECK(clock.now - started < 240);
    OA_CHECK(first.send_datagram(second_ip, 2300, 2300, text_bytes("after")));
    std::vector<tunnel::Packet> got;
    const bool arrived = wait_for(relay, &first, &second, clock, [&] {
        tunnel::Packet packet;
        while (second.take(packet))
            got.push_back(std::move(packet));
        return !got.empty();
    });
    if (!arrived) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    OA_CHECK(got.size() == 1);
    OA_CHECK(payload_is(got[0], "after"));
}

/// Sends `count` numbered datagrams from `first` to `second_ip`.
bool send_numbered(tunnel::Tunnel& first, tunnel::OverlayIp second_ip, uint32_t count) {
    for (uint32_t ordinal = 0; ordinal < count; ++ordinal) {
        const std::array<uint8_t, 4> payload = ordinal_bytes(ordinal);
        if (!first.send_datagram(second_ip, 2300, 2300, payload))
            return false;
    }
    return true;
}

void burst_between_takes_delivers_all_in_order() {
    constexpr uint32_t burst = 200;
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel first;
    tunnel::Tunnel second;
    const auto first_ip = address_of(10, 66, 5, 10);
    const auto second_ip = address_of(10, 66, 5, 11);
    if (!open_pair(
            relay, first, second, clock, first_ip, "alpha-key", 1, second_ip, "beta-key", 2
        )) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    if (!wait_until_attached(relay, first, second, clock, first_ip, second_ip)) {
        OA_CHECK(false);
        return;
    }
    if (!send_numbered(first, second_ip, burst)) {
        OA_CHECK(false);
        return;
    }
    int settled = 0;
    const bool queued = wait_for(relay, &first, &second, clock, [&] {
        if (relay.forwarded_to(second_ip) < static_cast<int>(burst))
            return false;
        ++settled;
        return settled >= 8;
    });
    if (!queued) {
        std::fprintf(
            stderr,
            "burst forwarded %d ack %llu\n",
            relay.forwarded_to(second_ip),
            static_cast<unsigned long long>(relay.client_ack(second_ip))
        );
        OA_CHECK(false);
        return;
    }
    std::vector<uint32_t> got;
    tunnel::Packet packet;
    while (second.take(packet)) {
        uint32_t ordinal = 0;
        if (!ordinal_of(packet, ordinal)) {
            OA_CHECK(false);
            return;
        }
        got.push_back(ordinal);
    }
    OA_CHECK(got.size() == burst);
    for (uint32_t ordinal = 0; ordinal < got.size(); ++ordinal)
        OA_CHECK(got[ordinal] == ordinal);
    // Every acknowledged record was kept: the acknowledgement does not run past
    // the packets take returned, and nothing in the burst is missing.
    OA_CHECK(relay.client_ack(second_ip) <= static_cast<uint64_t>(got.size()));
    OA_CHECK(relay.client_ack(second_ip) == burst);
}

void full_queue_leaves_the_rest_unacknowledged() {
    constexpr uint32_t extra = 40;
    const auto total = static_cast<uint32_t>(tunnel::receive_bound + extra);
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel first;
    tunnel::Tunnel second;
    const auto first_ip = address_of(10, 66, 6, 10);
    const auto second_ip = address_of(10, 66, 6, 11);
    if (!open_pair(
            relay, first, second, clock, first_ip, "alpha-key", 1, second_ip, "beta-key", 2
        )) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    if (!wait_until_attached(relay, first, second, clock, first_ip, second_ip)) {
        OA_CHECK(false);
        return;
    }
    if (!send_numbered(first, second_ip, total)) {
        OA_CHECK(false);
        return;
    }
    int settled = 0;
    const bool held = wait_for(relay, &first, &second, clock, [&] {
        if (relay.forwarded_to(second_ip) < static_cast<int>(total))
            return false;
        if (relay.client_ack(second_ip) != tunnel::receive_bound)
            return false;
        ++settled;
        return settled >= 30;
    });
    if (!held) {
        std::fprintf(
            stderr,
            "queue forwarded %d ack %llu bound %zu\n",
            relay.forwarded_to(second_ip),
            static_cast<unsigned long long>(relay.client_ack(second_ip)),
            tunnel::receive_bound
        );
        OA_CHECK(false);
        return;
    }
    std::vector<uint32_t> got;
    const bool arrived = wait_for(relay, &first, &second, clock, [&] {
        tunnel::Packet packet;
        while (second.take(packet)) {
            uint32_t ordinal = 0;
            if (!ordinal_of(packet, ordinal)) {
                OA_CHECK(false);
                return true;
            }
            got.push_back(ordinal);
        }
        return got.size() >= total;
    });
    if (!arrived) {
        std::fprintf(stderr, "queue delivered %zu of %u\n", got.size(), total);
        OA_CHECK(false);
        return;
    }
    OA_CHECK(got.size() == total);
    for (uint32_t ordinal = 0; ordinal < got.size(); ++ordinal)
        OA_CHECK(got[ordinal] == ordinal);
    int acked = 0;
    const bool complete = wait_for(relay, &first, &second, clock, [&] {
        ++acked;
        return relay.client_ack(second_ip) == total || acked >= 40;
    });
    OA_CHECK(complete);
    OA_CHECK(relay.client_ack(second_ip) == total);
}

void record_past_a_gap_is_delivered_when_the_gap_fills() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel first;
    tunnel::Tunnel second;
    const auto first_ip = address_of(10, 66, 7, 10);
    const auto second_ip = address_of(10, 66, 7, 11);
    if (!open_pair(
            relay, first, second, clock, first_ip, "alpha-key", 1, second_ip, "beta-key", 2
        )) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    if (!wait_until_attached(relay, first, second, clock, first_ip, second_ip)) {
        OA_CHECK(false);
        return;
    }
    const int before = relay.handshakes(second_ip);
    OA_CHECK(relay.inject(second_ip, 2, first_ip, text_bytes("later")));
    OA_CHECK(relay.inject(second_ip, 1, first_ip, text_bytes("first")));
    std::vector<tunnel::Packet> got;
    const bool arrived = wait_for(relay, &first, &second, clock, [&] {
        tunnel::Packet packet;
        while (second.take(packet))
            got.push_back(std::move(packet));
        return got.size() >= 2;
    });
    if (!arrived) {
        std::fprintf(stderr, "gap fill delivered %zu\n", got.size());
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    OA_CHECK(got.size() == 2);
    OA_CHECK(payload_is(got[0], "first"));
    OA_CHECK(payload_is(got[1], "later"));
    OA_CHECK(relay.handshakes(second_ip) == before);
    OA_CHECK(second.state() == tunnel::State::open);
}

void open_gap_reconnects_without_a_new_connect() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel first;
    tunnel::Tunnel second;
    const auto first_ip = address_of(10, 66, 8, 10);
    const auto second_ip = address_of(10, 66, 8, 11);
    if (!open_pair(
            relay, first, second, clock, first_ip, "alpha-key", 1, second_ip, "beta-key", 2
        )) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    if (!wait_until_attached(relay, first, second, clock, first_ip, second_ip)) {
        OA_CHECK(false);
        return;
    }
    const int before = relay.handshakes(second_ip);
    OA_CHECK(relay.inject(second_ip, 2, first_ip, text_bytes("early")));
    const bool resumed = wait_for(relay, &first, &second, clock, [&] {
        return relay.handshakes(second_ip) > before && second.state() == tunnel::State::open;
    });
    if (!resumed) {
        std::fprintf(stderr, "gap resume handshakes %d\n", relay.handshakes(second_ip));
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    tunnel::Packet packet;
    OA_CHECK(!second.take(packet));
}

// Nothing comes back for the stall interval while a record is unacknowledged.
// The tunnel connects again and that record arrives once.
void stall_reconnects_and_delivers_once() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel first;
    tunnel::Tunnel second;
    const auto first_ip = address_of(10, 66, 9, 10);
    const auto second_ip = address_of(10, 66, 9, 11);
    if (!open_pair(
            relay, first, second, clock, first_ip, "alpha-key", 1, second_ip, "beta-key", 2
        )) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    if (!wait_until_attached(relay, first, second, clock, first_ip, second_ip)) {
        OA_CHECK(false);
        return;
    }
    relay.pause_read(first_ip, true);
    OA_CHECK(first.send_datagram(second_ip, 2300, 2300, text_bytes("kept")));
    const int before = relay.handshakes(first_ip);
    const uint64_t armed_at = clock.now;
    const bool armed = wait_for(relay, &first, &second, clock, [&] {
        return clock.now >= armed_at + 30 && first.state() == tunnel::State::open;
    });
    if (!armed || relay.handshakes(first_ip) != before) {
        std::fprintf(stderr, "stall armed handshakes %d\n", relay.handshakes(first_ip));
        OA_CHECK(false);
        return;
    }
    clock.now += tunnel::stall_ms;
    std::vector<tunnel::Packet> got;
    const bool arrived = wait_for(relay, &first, &second, clock, [&] {
        tunnel::Packet packet;
        while (second.take(packet))
            got.push_back(std::move(packet));
        return got.size() >= 1 && first.state() == tunnel::State::open &&
               relay.handshakes(first_ip) > before;
    });
    if (!arrived) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        std::fprintf(
            stderr, "stall delivered %zu handshakes %d\n", got.size(), relay.handshakes(first_ip)
        );
        OA_CHECK(false);
        return;
    }
    OA_CHECK(got.size() == 1);
    OA_CHECK(payload_is(got[0], "kept"));
    OA_CHECK(stays_quiet(relay, first, second, clock));
}

// A record past a gap is still delivered when the missing record arrives,
// including after the gap has connected again.
void held_gap_survives_reconnect_and_then_fills() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel first;
    tunnel::Tunnel second;
    const auto first_ip = address_of(10, 66, 9, 20);
    const auto second_ip = address_of(10, 66, 9, 21);
    if (!open_pair(
            relay, first, second, clock, first_ip, "alpha-key", 1, second_ip, "beta-key", 2
        )) {
        report_tunnel("first", first);
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    if (!wait_until_attached(relay, first, second, clock, first_ip, second_ip)) {
        OA_CHECK(false);
        return;
    }
    const int before = relay.handshakes(second_ip);
    OA_CHECK(relay.inject(second_ip, 2, first_ip, text_bytes("later")));
    const bool resumed = wait_for(relay, &first, &second, clock, [&] {
        return relay.handshakes(second_ip) > before && second.state() == tunnel::State::open;
    });
    if (!resumed) {
        std::fprintf(stderr, "held gap handshakes %d\n", relay.handshakes(second_ip));
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    tunnel::Packet early;
    OA_CHECK(!second.take(early));
    OA_CHECK(relay.inject(second_ip, 1, first_ip, text_bytes("first")));
    std::vector<tunnel::Packet> got;
    const bool arrived = wait_for(relay, &first, &second, clock, [&] {
        tunnel::Packet packet;
        while (second.take(packet))
            got.push_back(std::move(packet));
        return got.size() >= 2;
    });
    if (!arrived) {
        std::fprintf(stderr, "held gap delivered %zu\n", got.size());
        report_tunnel("second", second);
        OA_CHECK(false);
        return;
    }
    OA_CHECK(got.size() == 2);
    OA_CHECK(payload_is(got[0], "first"));
    OA_CHECK(payload_is(got[1], "later"));
}

// The relay accepts nothing more. The tunnel retries, then reports the lost
// connection once the resume window has passed, and does not connect again.
void peer_that_never_returns_reports_the_loss() {
    TestRelay relay;
    OA_CHECK(relay.listen());
    Clock clock;
    tunnel::Tunnel client;
    bind_clock(client, clock);
    const auto self = address_of(10, 66, 9, 30);
    relay.add_key(self, text_bytes("alpha-key"), 1);
    OA_CHECK(client.connect(loopback_text, relay.port(), self, text_bytes("alpha-key"), 1));
    const bool opened = wait_for(relay, &client, nullptr, clock, [&] {
        return client.state() == tunnel::State::open;
    });
    if (!opened) {
        report_tunnel("client", client);
        OA_CHECK(false);
        return;
    }
    const int opened_accepts = relay.accepts();
    relay.seal();
    const bool retried =
        wait_for(relay, &client, nullptr, clock, [&] { return relay.accepts() > opened_accepts; });
    if (!retried) {
        report_tunnel("client", client);
        std::fprintf(stderr, "accepts %d\n", relay.accepts());
        OA_CHECK(false);
        return;
    }
    // The window is six minutes. Move the clock instead of waiting it out.
    clock.now += tunnel::resume_window_ms + 1;
    int drained = 0;
    const bool stopped = wait_for(relay, &client, nullptr, clock, [&] {
        ++drained;
        return drained >= 50 && client.fault() == tunnel::Fault::connection_lost &&
               client.state() == tunnel::State::waiting;
    });
    if (!stopped) {
        report_tunnel("client", client);
        OA_CHECK(false);
        return;
    }
    const int stopped_at = relay.accepts();
    relay.unseal();
    clock.now += 8000;
    bool grew = false;
    int after = 0;
    const bool settled = wait_for(relay, &client, nullptr, clock, [&] {
        if (relay.accepts() != stopped_at)
            grew = true;
        ++after;
        return grew || after >= 500;
    });
    OA_CHECK(settled);
    OA_CHECK(!grew);
    OA_CHECK(client.fault() == tunnel::Fault::connection_lost);
    OA_CHECK(client.state() == tunnel::State::waiting);
    OA_CHECK(
        std::strcmp(tunnel::Tunnel::fault_text(client.fault()), "the relay connection ended") == 0
    );
    OA_CHECK(!client.send_datagram(address_of(10, 66, 9, 31), 2300, 2300, text_bytes("late")));
}

} // namespace

int main() {
    rejects_a_bad_request();
    exchange_datagrams_and_stream_bytes();
    cut_mid_stream_delivers_once();
    malformed_challenge_is_refused();
    go_away_reconnects();
    burst_between_takes_delivers_all_in_order();
    full_queue_leaves_the_rest_unacknowledged();
    record_past_a_gap_is_delivered_when_the_gap_fills();
    open_gap_reconnects_without_a_new_connect();
    stall_reconnects_and_delivers_once();
    held_gap_survives_reconnect_and_then_fills();
    peer_that_never_returns_reports_the_loss();
    return oa::test::check_exit_status();
}

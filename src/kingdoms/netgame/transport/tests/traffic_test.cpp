// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Datagram totals for both directions, signed condensed lengths and counter wraparound.

#include "oa/netgame/transport/condenser.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdio>

namespace {

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/netgame/transport/tests/cases/traffic_test.txt"};

struct NetCountDatagramCase {
    const char* name{};
    uint32_t size{};
    int32_t condensed{};
    uint32_t sent{};
    uint32_t condensed_bytes{};
    uint32_t received_datagrams{};
    uint32_t received_bytes{};
    uint32_t sent_datagrams{};
    uint32_t sent_bytes{};
    bool condensed_bytes_written{};
    uint32_t condensed_bytes_after{};
    bool received_datagrams_written{};
    uint32_t received_datagrams_after{};
    bool received_bytes_written{};
    uint32_t received_bytes_after{};
    bool sent_datagrams_written{};
    uint32_t sent_datagrams_after{};
    bool sent_bytes_written{};
    uint32_t sent_bytes_after{};
};

inline const auto& net_count_datagram_cases = reference_file.cases<NetCountDatagramCase, 8>("net_count_datagram");

// clang-format on

/// Checks all five totals, including those the datagram leaves unchanged.
void check_datagram(const NetCountDatagramCase& c) {
    oa::netgame::TrafficStats stats{};
    stats.condensed_bytes = c.condensed_bytes;
    stats.received_datagrams = c.received_datagrams;
    stats.received_bytes = c.received_bytes;
    stats.sent_datagrams = c.sent_datagrams;
    stats.sent_bytes = c.sent_bytes;

    using oa::netgame::TrafficChannel;
    const auto channel = c.sent == 0 ? TrafficChannel::received : TrafficChannel::sent;
    oa::netgame::traffic_stats_count_datagram(&stats, c.size, c.condensed, channel);

    const int before = oa::test::failed_checks();
    OA_CHECK(
        stats.condensed_bytes ==
        (c.condensed_bytes_written ? c.condensed_bytes_after : c.condensed_bytes)
    );
    OA_CHECK(
        stats.received_datagrams ==
        (c.received_datagrams_written ? c.received_datagrams_after : c.received_datagrams)
    );
    OA_CHECK(
        stats.received_bytes ==
        (c.received_bytes_written ? c.received_bytes_after : c.received_bytes)
    );
    OA_CHECK(
        stats.sent_datagrams ==
        (c.sent_datagrams_written ? c.sent_datagrams_after : c.sent_datagrams)
    );
    OA_CHECK(stats.sent_bytes == (c.sent_bytes_written ? c.sent_bytes_after : c.sent_bytes));
    if (oa::test::failed_checks() != before)
        std::fprintf(stderr, "Datagram case: %s\n", c.name);
}

} // namespace

int main() {
    for (const auto& c : net_count_datagram_cases)
        check_datagram(c);
    return oa::test::check_exit_status();
}

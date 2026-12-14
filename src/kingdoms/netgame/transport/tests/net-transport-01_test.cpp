// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Datagram totals for both directions, signed condensed lengths and counter wraparound.

#include "oa/kingdoms/netgame/transport/route.hpp"

#include "oa/test/check.hpp"

#include <cstdio>

namespace {

// clang-format off
// Reference cases, generated: set zthhzyhyms, 8 cases. Do not edit by hand.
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
inline constexpr NetCountDatagramCase net_count_datagram_cases[] = {
    {"receive", 30u, 0, 0u, 37u, 5u, 101u, 7u, 211u, false, 0, true, 6u, true, 131u, false, 0, false, 0},
    {"send with wire length", 23u, 20, 1u, 37u, 5u, 101u, 7u, 211u, true, 57u, false, 0, false, 0, true, 8u, true, 234u},
    {"send without wire length", 48u, 0, 1u, 37u, 5u, 101u, 7u, 211u, false, 0, false, 0, false, 0, true, 8u, true, 259u},
    {"ignore negative length", 8u, -1, 1u, 37u, 5u, 101u, 7u, 211u, false, 0, false, 0, false, 0, true, 8u, true, 219u},
    {"positive length independent of direction", 0u, 1, 0u, 37u, 5u, 101u, 7u, 211u, true, 38u, true, 6u, false, 0, false, 0, false, 0},
    {"whole direction word", 65537u, (-2147483647 - 1), 256u, 37u, 5u, 101u, 7u, 211u, false, 0, false, 0, false, 0, true, 8u, true, 65748u},
    {"receive wraps", 16u, -1, 0u, 37u, 4294967295u, 4294967289u, 7u, 211u, false, 0, true, 0u, true, 9u, false, 0, false, 0},
    {"send wraps", 29u, 18, 1u, 4294967294u, 5u, 101u, 4294967295u, 4294967280u, true, 16u, false, 0, false, 0, true, 0u, true, 13u},
};
// End of reference cases zthhzyhyms.
// clang-format on

/// Checks all five totals, including those the datagram leaves unchanged.
void check_datagram(const NetCountDatagramCase& c) {
    oa::netgame::TrafficStats stats{};
    stats.condensed_bytes = c.condensed_bytes;
    stats.received_datagrams = c.received_datagrams;
    stats.received_bytes = c.received_bytes;
    stats.sent_datagrams = c.sent_datagrams;
    stats.sent_bytes = c.sent_bytes;

    oa::kingdoms::netgame::transport::net_count_datagram(stats, c.size, c.condensed, c.sent);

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
    OA_CHECK(oa::kingdoms::netgame::transport::not_implemented_route().empty());
    for (const auto& c : net_count_datagram_cases)
        check_datagram(c);
    return oa::test::check_exit_status();
}

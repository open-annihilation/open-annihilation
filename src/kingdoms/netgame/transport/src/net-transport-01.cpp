// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/transport/route.hpp"

namespace oa::kingdoms::netgame::transport {

void net_count_datagram(
    oa::netgame::TrafficStats& stats, uint32_t size, int32_t condensed, uint32_t sent
) noexcept {
    using oa::netgame::TrafficChannel;
    const auto channel = sent == 0 ? TrafficChannel::received : TrafficChannel::sent;
    oa::netgame::traffic_stats_count_datagram(&stats, size, condensed, channel);
}

std::span<const std::string_view> not_implemented_route() noexcept {
    return {};
}

} // namespace oa::kingdoms::netgame::transport

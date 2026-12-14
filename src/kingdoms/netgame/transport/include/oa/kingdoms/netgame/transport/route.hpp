// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Datagram accounting.
#pragma once

#include "oa/netgame/transport/condenser.hpp"

#include <span>
#include <stdint.h>
#include <string_view>

namespace oa::kingdoms::netgame::transport {

/// Counts one datagram and its bytes in the session's traffic totals.
///
/// The counters wrap at 32 bits. A positive condensed length contributes
/// to the condensed byte total independently of direction.
///
/// @param[in,out] stats traffic counters for this session
/// @param size wire bytes received or bytes sent before condensing, including the header
/// @param condensed condensed length in bytes, ignored when zero or negative
/// @param sent zero for a received datagram, nonzero for a sent one
void net_count_datagram(
    oa::netgame::TrafficStats& stats, uint32_t size, int32_t condensed, uint32_t sent
) noexcept;

/// Names this unit still has to implement.
[[nodiscard]] std::span<const std::string_view> not_implemented_route() noexcept;

} // namespace oa::kingdoms::netgame::transport

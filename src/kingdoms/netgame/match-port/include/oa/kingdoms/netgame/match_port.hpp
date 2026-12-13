// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a Kingdoms network match does while it is being played. The seat
// advance is declared in its own header. The module declares three routines
// with no body, leaves one unnamed routine undeclared, and this header
// publishes the speed limits and the added seconds of a Kingdoms match.
#pragma once

#include "oa/kingdoms/netgame/match_port/status.hpp"

#include <stdint.h>

#include <span>

namespace oa::kingdoms::netgame::match_port {

/// Lowest speed a match will store. A lower choice is raised to this.
inline constexpr int32_t speed_low = 0;

/// Highest speed a match will store. A higher choice is lowered to this.
inline constexpr int32_t speed_high = 20;

/// Lowest speed kept while a network match is up.
inline constexpr int32_t network_speed_floor = 1;

/// Seconds added to a silent seat's timeout before that seat is dropped.
inline constexpr int32_t stall_grace_seconds = 20;

/// Names of the match routines declared here that have no body yet.
///
/// @return those names, in declaration order
[[nodiscard]] std::span<const char* const> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::netgame::match_port

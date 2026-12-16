// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat status, speed limits and stall allowance in a Kingdoms network match.
#pragma once

#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/match_status/status.hpp"

#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"

#include <stdint.h>

#include <span>

namespace oa::kingdoms::netgame::match_status {

/// Lowest speed a match will store. A lower choice is raised to this.
inline constexpr int32_t speed_low = 0;

/// Highest speed a match will store. A higher choice is lowered to this.
inline constexpr int32_t speed_high = 20;

/// Lowest speed kept while a network match is up.
inline constexpr int32_t network_speed_floor = 1;

/// Seconds added to a silent seat's timeout before that seat is dropped.
inline constexpr int32_t stall_grace_seconds = 20;

/// Lists match operations still awaiting a compatible implementation.
///
/// @return pending operation names
[[nodiscard]] std::span<const char* const> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::netgame::match_status

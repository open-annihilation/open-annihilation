// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The status of a Kingdoms seat, and what the seat lookups both games share read of it.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/sim/match_records.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::core::seats {

inline constexpr uint8_t status_free = 0;     ///< no player
inline constexpr uint8_t status_local = 1;    ///< the player at this machine
inline constexpr uint8_t status_computer = 2; ///< a computer player this machine plays
inline constexpr uint8_t status_remote = 3;   ///< a player of another machine
inline constexpr uint8_t status_closed = 4;   ///< no player can take the seat

/// The rules every lookup of a Kingdoms seat follows.
inline constexpr oa::sim::match_records::SeatRules seat_rules{
    status_free, status_local, status_computer, status_closed, UINT32_MAX
};

/// Reads a seat for the shared lookups.
struct SeatAccess {
    /// Returns the seat's network id.
    static uint32_t id(const KingdomsPlayer& seat) noexcept { return seat.directplay_id; }

    /// Returns the seat's status.
    static uint8_t status(const KingdomsPlayer& seat) noexcept { return seat.status; }

    /// Returns the seat's occupied word, whatever its status is.
    static uint32_t in_use(const KingdomsPlayer& seat) noexcept { return seat.occupied; }
};

/// Reads the host mark of the seats that have a status. The occupied word does not count.
struct HostAccess {
    /// Returns the seat's status, so that a free seat is passed over.
    static uint8_t in_use(const KingdomsPlayer& seat) noexcept { return seat.status; }

    /// Returns the whole mark byte of the seat's setup.
    static uint8_t mark(const KingdomsPlayerInfo& info) noexcept { return info.host; }
};

/// Reads the host mark of every seat, a free one too.
struct AnyHostAccess {
    /// Passes over no seat.
    static bool in_use(const KingdomsPlayer&) noexcept { return true; }

    /// Returns the whole mark byte of the seat's setup.
    static uint8_t mark(const KingdomsPlayerInfo& info) noexcept { return info.host; }
};

} // namespace oa::kingdoms::sim::core::seats

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A read-only notice of each order a seat gives a unit. The match reports
// the order after it is on the unit's queue, to Match::order_hooks. The
// listener reads the copy it is given and nothing else: it never writes
// match state, draws from the match's random streams or calls back into
// the match. A match with no listener plays out exactly as one with one.
#pragma once

#include <cstdint>
#include <string>

namespace oa::sim::match_runtime {

/// One order a seat gave a unit. The strings are copies, so the listener
/// may keep the notice after the call returns.
struct IssuedOrder {
    uint32_t tick{};   ///< Game tick the order was given
    int seat{};        ///< Seat, the engine's player index plus one
    uint16_t unit{};   ///< The unit's id
    char type[32]{};   ///< The unit's type name
    char order[32]{};  ///< Short order name, or the engine's own name
    int32_t x{};       ///< Signed 16.16 map point, across
    int32_t z{};       ///< Signed 16.16 map point, down
    bool has_target{}; ///< False when the order names no unit
    uint16_t target{}; ///< That unit's id, when has_target is set
    bool has_build{};  ///< False when the order names no type to build
    char build[32]{};  ///< The type to build, when has_build is set
    bool queued{};     ///< True when the order was added behind the others
};

/// The match's order hook. A null order_given reports nothing, and setting
/// the hook changes nothing the match computes.
struct OrderHooks {
    void* context{};

    /// Reports one order a seat gave. Null reports none.
    ///
    /// @param context OrderHooks::context
    /// @param order the order; valid for the call, and safe to copy
    void (*order_given)(void* context, const IssuedOrder& order){};
};

/// Writes one order as a single JSON line, including the trailing newline.
///
/// Keys stay in the order kind, tick, seat, unit, type, order, x, z, target,
/// build, queued. A missing target or build is null. queued is true or false.
///
/// @param order The order to write.
/// @return The line.
[[nodiscard]] std::string order_log_line(const IssuedOrder& order);

} // namespace oa::sim::match_runtime

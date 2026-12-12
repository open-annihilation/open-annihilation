// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A notice before and after one computer seat's turn, or one replay seat's
// turn. The listener may read a clock and the seat's instruction count. It
// must not write match state, draw from the match's random streams or give
// an order. A null bound leaves the turn as it is.
#pragma once

#include <cstdint>

namespace oa::sim::match_runtime {

/// The match's turn-time watch. A null `bound` is not called.
struct SeatTurnWatch {
    void* context{};

    /// Called with `after` false before the seat's turn and true after it.
    ///
    /// @param context SeatTurnWatch::context
    /// @param player the engine's player index
    /// @param after false before the turn, true once it has returned
    void (*bound)(void* context, uint8_t player, bool after){};
};

} // namespace oa::sim::match_runtime

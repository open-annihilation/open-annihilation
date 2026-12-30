// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A point turned as a draw of the frame (oa/present/scene/frame.hpp) says.
#pragma once

#include "oa/present/scene/frame.hpp"
#include "oa/sim/piece_query.hpp"

namespace oa::app::full {

/// Turns a point as the simulation turns a piece's.
///
/// @param point the point
/// @param turn the draw's turn
/// @return the point turned about the origin
[[nodiscard]] inline oa::present::scene::FixedPoint
turned(const oa::present::scene::FixedPoint& point, const oa::present::scene::Turn& turn) noexcept {
    oa::sim::piece_query::Vec3 placed{point.x, point.y, point.z};
    oa::sim::piece_query::turn_point(
        placed, oa::sim::piece_query::Turns{turn.xy, turn.xz, turn.yz}
    );
    return {placed.x, placed.y, placed.z};
}

} // namespace oa::app::full

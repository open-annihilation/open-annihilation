// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The random start of a seat whose start marker the map lacks.
#pragma once

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::scenario {

/// Draws a point at least 80 map pixels inside each edge, across before down.
///
/// @param game match whose map size bounds the point
/// @param[in,out] minstd_state generator, stepped twice
/// @return the point in 16.16 world units with zero height
[[nodiscard]] inline map::CellPoint
scattered_point(const KingdomsGame& game, uint32_t& minstd_state) {
    constexpr uint32_t margin = 80;
    constexpr int32_t fraction_bits = 16;
    const auto draw = [&minstd_state](int32_t pixels) {
        const uint32_t inside = oa::base::game_math::random_bounded(
            minstd_state, static_cast<uint32_t>(pixels) - 2 * margin
        );
        return static_cast<int32_t>((inside + margin) << fraction_bits);
    };
    const int32_t across = draw(game.map_pixels_x);
    const int32_t down = draw(game.map_pixels_y);
    return {across, 0, down};
}

} // namespace oa::kingdoms::sim::scenario

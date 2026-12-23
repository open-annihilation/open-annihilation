// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The view a battle plays by, which no player moves.
#pragma once

#include "picture_pace.hpp"

#include "oa/kingdoms/sim/map/terrain.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace oa::kingdoms::app {

/// What is in view takes part in a battle. A shot aims at its target as the
/// target was last drawn, a nearby blast shakes the view with the battle's own
/// rolls, and a feature in view counts down to its next sound with them.
///
/// So that no player's camera, window or renderer changes the battle, it is
/// played by a view of its own. This one has the size of the original's
/// smallest screen, starts where the battle's own script or a loaded save puts
/// the player's, and moves only when that script moves it or a blast shakes it.
/// It is taken up every second tick, the original's pace, whether or not a
/// picture is drawn.
struct FixedView {
    static constexpr int32_t columns = 512; ///< width of the map in view, pixels
    static constexpr int32_t rows = 432;    ///< its height
    static constexpr std::size_t ticks_a_picture = 2;

    int32_t x{}; ///< left edge on the map, pixels
    int32_t y{};
    int32_t target_x{}; ///< where it glides to
    int32_t target_y{};
    int32_t shake_duration{};
    int32_t shake_remaining{};
    int32_t shake_amplitude{};
    uint8_t shake_enabled{};

    std::vector<uint16_t> units{}; ///< the slots of the units in view
    int32_t unit_count{};

    /// Decides how many sparks a new unit's construction has.
    FixedPace pace{};
    /// The tick a bounded run stops at. Its last frame ends there, whole or not.
    std::size_t last_tick{};
    /// Where the blast fell whose shake follows.
    sim::map::CellPoint blast{};
};

} // namespace oa::kingdoms::app

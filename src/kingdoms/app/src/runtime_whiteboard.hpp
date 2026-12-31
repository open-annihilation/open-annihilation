// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a battle keeps for ui.whiteboard.
#pragma once

#include "oa/ui/whiteboard.hpp"

#include <cstdint>

namespace oa::kingdoms::app {

/// The allied whiteboard of one battle.
struct WhiteboardState {
    bool enabled{};                              ///< the hack is on
    oa::ui::whiteboard::Whiteboard marks{};      ///< everything drawn, and what waits to be sent
    oa::ui::whiteboard::WhiteboardInput input{}; ///< the stroke and the text being written
    /// The key that gives the pointer to the whiteboard, while it is down; zero for none.
    uint16_t held{};
};

} // namespace oa::kingdoms::app

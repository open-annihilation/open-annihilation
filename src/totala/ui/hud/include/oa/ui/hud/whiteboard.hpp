// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ui.whiteboard among Total Annihilation's players. The marks, their records
// and the pointer's strokes are oa/ui/whiteboard.hpp's.
#pragma once

#include "oa/core/world.h"
#include "oa/ui/whiteboard.hpp"

#include <cstdint>
#include <string>

namespace oa::ui::hud {

using namespace oa::ui::whiteboard;

/// Formats a received marker's chat line: "*<player>: <text>", or
/// "*<player> added a new marker" for a dot, the player found by the game's
/// own dot index; no line when no player has the colour.
///
/// @param world players
/// @param color the marker's colour
/// @param text its text
/// @return the line, or empty
[[nodiscard]] std::string
whiteboard_echo_line(const World& world, uint8_t color, const std::string& text);

} // namespace oa::ui::hud

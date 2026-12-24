// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where the running game's window shows its canvas, as the MCP server and
// the screen reader place a control.
#pragma once

#include "device_events.hpp"

namespace oa::app {
struct CheckHost;
}

namespace oa::app::automation {

/// Returns where the game's window shows the canvas now.
///
/// @param check the check host
/// @return the placement
[[nodiscard]] WindowPlacement window_placement(const CheckHost& check);

} // namespace oa::app::automation

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The starting view.
#pragma once

#include "oa/kingdoms/sim/scenario/scenario_script.hpp"

#include <cstdint>

namespace oa::kingdoms::present::view {

/// Centers the view on the first player start, leaving it alone when absent.
/// @param game supplies the visible dimensions
/// @param markers mission marker table, in file order
/// @param count signed number of markers to search
/// @param hooks supplies the same immediate view placement used by the map script
void render_set_camera_to_start_entry(
    const KingdomsGame& game,
    const sim::scenario::ScenarioMarker* markers,
    int32_t count,
    const sim::scenario::map_script::MapScriptHooks& hooks
);

} // namespace oa::kingdoms::present::view

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game.h"

#include <string>

namespace oa::kingdoms::ui::ingame_menus {

/// Visits Game Settings in display order. The caller supplies the map title,
/// the language table and the destination for each pair of captions.
template <class Map, class Text, class Row>
void settings_rows(const KingdomsMatchSettings& options, bool single, Map map, Text text, Row row) {
    row("Line of Sight:", text(options.los_on ? "On" : "Off"));
    row("Map Revealed:", text(options.mapping_on ? "No" : "Yes"));
    if (!single) {
        if (options.monarch_death == OA_KINGDOMS_MONARCH_DEATH_OFF)
            row("Monarch Expendable:", text("Yes"));
        else if (options.monarch_death == OA_KINGDOMS_MONARCH_DEATH_ON)
            row("Monarch Expendable:", text("No"));
        row("Start Locations:", text(options.random_start_locations ? "Random" : "Fixed"));
    }
    row("Map:", text(map()));
    const auto units = std::to_string(options.unit_modulus);
    row("Max Units:", units.c_str());
}

} // namespace oa::kingdoms::ui::ingame_menus

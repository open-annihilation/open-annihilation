// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/surface.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::app {

/// Checks a map and optionally draws the ground around StartPos1, in the
/// colours of the map's kingdom (`palettes/<kingdom>.pcx`).
///
/// @param store the installation with its archives mounted
/// @param name the map name under maps, without an extension
/// @param snapshot whether to draw the ground
/// @param match_ticks ticks requested for a skirmish, empty for the ground alone
/// @param[out] frame the terrain picture or the last load screen when no snapshot was requested
/// @param[out] report the map and view coordinates on success
/// @return the reason the view could not be drawn, empty on success
[[nodiscard]] std::string check_terrain(
    AssetStore& store,
    const std::string& name,
    bool snapshot,
    std::optional<std::size_t> match_ticks,
    std::optional<present::surface::Frame>& frame,
    std::string& report
);

} // namespace oa::kingdoms::app

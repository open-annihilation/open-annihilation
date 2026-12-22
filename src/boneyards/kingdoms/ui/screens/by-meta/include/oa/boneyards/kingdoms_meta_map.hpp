// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The meta console's window on the painted territory map, and the small map
// beside it that moves the window.
#pragma once

#include "oa/boneyards/kingdoms_crusades_markers.hpp"

#include <cstdint>

namespace oa::boneyards::kingdoms_ui_screens_by_meta {

/// Draws a marker set over fresh copies of the two map pictures.
///
/// @param data the territory answers and pictures
/// @param view the window, selection, tick and marker set
/// @param[in,out] window the tinted map window
/// @param[in,out] small the small map
void draw_markers(
    const kingdoms_crusades::CrusadesData& data,
    kingdoms_crusades::MarkerView view,
    kingdoms_crusades::ColourPicture& window,
    kingdoms_crusades::ColourPicture& small
);

/// A place on a map: a column and a row.
struct MapPlace {
    int32_t x{};
    int32_t y{};
    friend bool operator==(const MapPlace&, const MapPlace&) = default;
};

/// Returns where a place of the painted map lies on the small map.
///
/// @param map the painted map
/// @param at the place
/// @return its coordinates on the small map
[[nodiscard]] MapPlace on_small_map(const kingdoms_crusades::PaintedMap& map, MapPlace at) noexcept;

} // namespace oa::boneyards::kingdoms_ui_screens_by_meta

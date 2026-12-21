// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The meta console's window on the painted territory map, and the small map
// beside it that moves the window.
#pragma once

#include "oa/boneyards/kingdoms_crusades.hpp"

#include <cstdint>
#include <optional>

namespace oa::boneyards::kingdoms_ui_screens_by_meta {

/// Columns and rows of the painted map the console shows at once.
inline constexpr int32_t kMapWindowWidth = 412;
inline constexpr int32_t kMapWindowHeight = 262;
/// Columns and rows of the small map.
inline constexpr int32_t kSmallMapWidth = 160;
inline constexpr int32_t kSmallMapHeight = 103;

/// A place on a map: a column and a row.
struct MapPlace {
    int32_t x{};
    int32_t y{};
    friend bool operator==(const MapPlace&, const MapPlace&) = default;
};

/// Returns the territory under a place of the map window. The window's right
/// and bottom edges count as inside.
///
/// @param map the painted map
/// @param view the map's place at the window's corner
/// @param at the place, from the window's corner
/// @return the territory's place in the map; nothing outside the window or
///     where no territory was painted
[[nodiscard]] std::optional<uint16_t>
territory_at(const kingdoms_crusades::PaintedMap& map, MapPlace view, MapPlace at) noexcept;

/// Moves the map window to a press on the small map, whose place becomes the
/// middle of the window's frame. The frame stays on the small map; at the
/// right the window reaches the map's edge, and at the bottom it stops five
/// rows short of it.
///
/// @param map the painted map
/// @param frame columns and rows of the window's frame on the small map
/// @param at the press, from the small map's corner
/// @return the map's place at the window's corner; nothing for a press off
///     the small map, or a map smaller than the window
[[nodiscard]] std::optional<MapPlace>
aim_view(const kingdoms_crusades::PaintedMap& map, MapPlace frame, MapPlace at) noexcept;

/// Returns where a place of the painted map lies on the small map.
///
/// @param map the painted map
/// @param at the place
[[nodiscard]] MapPlace on_small_map(const kingdoms_crusades::PaintedMap& map, MapPlace at) noexcept;

/// Returns the part of the painted map the window shows.
///
/// @param map the painted map
/// @param view the map's place at the window's corner
[[nodiscard]] kingdoms_crusades::ColourPicture
map_window(const kingdoms_crusades::PaintedMap& map, MapPlace view);

/// Makes the small map: each pixel is the mean of the painted pixels it
/// stands for, and those of the selected territory are tinted.
///
/// @param map the painted map
/// @param selected the selected territory's place in the map; negative for none
/// @param width columns of the small map
/// @param height rows of the small map
/// @return the small map; empty when the painted map is smaller
[[nodiscard]] kingdoms_crusades::ColourPicture small_map(
    const kingdoms_crusades::PaintedMap& map, int32_t selected, int32_t width, int32_t height
);

} // namespace oa::boneyards::kingdoms_ui_screens_by_meta

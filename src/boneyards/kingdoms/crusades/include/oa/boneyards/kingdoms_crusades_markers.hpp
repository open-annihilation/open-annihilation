// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The signs of battle, capture and strategic importance on the two maps.
#pragma once

#include "oa/boneyards/kingdoms_crusades.hpp"

namespace oa::boneyards::kingdoms_crusades {

/// Columns and rows of the Crusades map window and each capture bar.
inline constexpr int32_t marker_window_width = 412, marker_window_height = 262;
inline constexpr int32_t bar_width = 25, bar_height = 7;
/// Distance from a marker's corner to the fire anchor.
inline constexpr int32_t marker_radius = 16;

enum class MarkerMode { fires = 0, bars = 3, points = 5 };
enum class MarkerKind { fire, badge, bar, point, small_point, caption, highlight };

/// One position or size in pixels.
struct MarkerPoint {
    int32_t x{}, y{};
};

/// The window on the map and the two measurements supplied by the console.
struct MarkerView {
    int32_t x{}, y{};
    int32_t selected{-1};
    uint32_t tick{1};
    MarkerMode mode{MarkerMode::fires};
    /// Projects a fire anchor to the small map.
    std::function<MarkerPoint(MarkerPoint)> project{};
    /// Measures a territory name in the map font.
    std::function<MarkerPoint(std::string_view)> measure{};
};

/// One picture at its upper left in the window or, for badges and small
/// points, on the small map. The clip is relative to that corner.
struct MapMarker {
    MarkerKind kind{};
    int32_t territory{};
    int32_t x{}, y{};
    MarkerClip clip{};
    uint32_t frame{};
    uint32_t level{}; ///< activity sequence for a fire
    Owner side{};     ///< side needing the point or leading on the scale
    int32_t count{};  ///< strength on the scale
    float fraction{}; ///< share of the scale
    friend bool operator==(const MapMarker&, const MapMarker&) = default;
};

/// Places the markers of one view in drawing order, ending with the selection.
///
/// @param data current territory answers and picture sets
/// @param view window, selection, clock and measurements
/// @return the markers for both maps
[[nodiscard]] std::vector<MapMarker> map_markers(const CrusadesData& data, const MarkerView& view);

} // namespace oa::boneyards::kingdoms_crusades

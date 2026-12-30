// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Health-bar notches, and the player markers both games draw.
// The markers live in the shared shape-marks module. These names stay so a
// Total Annihilation caller keeps the spellings it already uses.
#pragma once

#include "oa/present/shape_marks.hpp"
#include "oa/ui/hud/health_bar.hpp"

#include <array>
#include <cstdint>

namespace oa::ui::hud {

using oa::present::shape_marks::CompactMarkerPlace;
using oa::present::shape_marks::MarkerPixel;
using oa::present::shape_marks::compact_marker_pixel;
using oa::present::shape_marks::compact_marker_place;
using oa::present::shape_marks::kCompactMarkerCentre;
using oa::present::shape_marks::kCompactMarkerSide;
using oa::present::shape_marks::kPlayerMarkerCentreColumn;
using oa::present::shape_marks::kPlayerMarkerCentreRow;
using oa::present::shape_marks::kPlayerMarkerHeight;
using oa::present::shape_marks::kPlayerMarkerWidth;
using oa::present::shape_marks::numeral_ink;
using oa::present::shape_marks::player_marker_pixel;
using oa::present::shape_marks::stamp_compact_marker;
using oa::present::shape_marks::stamp_player_marker;

/// One notch in a bar: a one-pixel column, or empty when width is 0.
struct BarNotch {
    int32_t x{};      ///< left column
    int32_t y{};      ///< top row
    int32_t width{};  ///< columns; 0 draws nothing
    int32_t height{}; ///< rows
};

/// The one-third and two-thirds notches of a health or build bar.
struct BarNotches {
    BarNotch one_third{};  ///< a third of the way across the trough's inside
    BarNotch two_thirds{}; ///< two thirds of the way across the trough's inside
};

/// Places notches at one third and two thirds of a bar's trough.
///
/// The trough's inside is the rectangle one pixel in from its edges. Each
/// notch is one column of that inside, as tall as the inside. A trough whose
/// inside is under three pixels across, or no pixel tall, has empty notches.
/// The bar itself is not changed.
///
/// @param bar the bar's trough and fill
/// @return the two notches; empty when the inside is too small
[[nodiscard]] BarNotches health_bar_notches(const HealthBar& bar) noexcept;

} // namespace oa::ui::hud

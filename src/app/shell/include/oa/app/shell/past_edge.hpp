// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How much of the battlefield is black when the view is asked to sit past
// the map. The ground ends at the map. What was asked beyond that edge is
// black, on that side alone, and the ground moves away from that side by as
// much. A view the map already holds has no margin.
#pragma once

#include <cmath>
#include <cstdint>

namespace oa::app {

/// Black pixels past one edge of the map, in screen pixels.
struct PastEdgeMargin {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};

    /// True when the picture shows black past an edge.
    [[nodiscard]] bool any() const noexcept {
        return left != 0 || top != 0 || right != 0 || bottom != 0;
    }

    /// Screen pixels the ground moves right; to the left when negative.
    [[nodiscard]] int32_t across() const noexcept { return left - right; }

    /// Screen pixels the ground moves down; up when negative.
    [[nodiscard]] int32_t down() const noexcept { return top - bottom; }
};

/// Returns the black margin between the view that was asked for and the view
/// the map can draw.
///
/// `drawn` is the map pixel the picture starts at, held on the map. `asked`
/// is the map pixel the camera asked for, which may lie past the map. The
/// difference, times `zoom` screen pixels per map pixel, is black on that
/// side. A view the map holds has a margin of zero.
///
/// @param asked_x the map column the camera asked to show at the left
/// @param asked_y the map row the camera asked to show at the top
/// @param drawn_x the map column the picture starts at
/// @param drawn_y the map row the picture starts at
/// @param zoom screen pixels per map pixel; zero is read as one
/// @return the black margin, in screen pixels
[[nodiscard]] inline PastEdgeMargin past_edge_margin(
    int32_t asked_x, int32_t asked_y, int32_t drawn_x, int32_t drawn_y, float zoom
) noexcept {
    const float scale = zoom > 0.0F ? zoom : 1.0F;
    const auto gap = [scale](int32_t drawn, int32_t asked) {
        return static_cast<int32_t>(std::lround(static_cast<float>(drawn - asked) * scale));
    };
    PastEdgeMargin margin;
    const int32_t across = gap(drawn_x, asked_x);
    const int32_t down = gap(drawn_y, asked_y);
    if (across > 0)
        margin.left = across;
    else
        margin.right = -across;
    if (down > 0)
        margin.top = down;
    else
        margin.bottom = -down;
    return margin;
}

} // namespace oa::app

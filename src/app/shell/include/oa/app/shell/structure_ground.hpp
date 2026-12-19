// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground under a structure's base, shared by both games' turned pictures.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>

namespace oa::app::structure_ground {

/// How far below a structure's height, in map pixels, the ground under it
/// goes to keep its base in view. A base reaching deeper is sunk into the
/// ground by design, and the ground still covers what lies deeper.
inline constexpr float deepest_base = 1.F;

/// How far above a structure's height, in map pixels, a base corner still
/// counts as standing on the ground. Higher parts may overhang without
/// levelling the ground around them.
inline constexpr float base_reach = 2.F;

/// Where a structure's base meets the ground. Empty when left is above right.
struct BasePiece {
    float depth{};
    float left{std::numeric_limits<float>::infinity()};
    float right{-std::numeric_limits<float>::infinity()};
    float top{std::numeric_limits<float>::infinity()};
    float bottom{-std::numeric_limits<float>::infinity()};
};

/// One structure's levelled plot, in the same plane as the ground vertices.
struct Plot {
    float left{};
    float right{};
    float top{};
    float bottom{};
    float height{};
};

/// Height after levelling, and whether any plot reached the vertex.
struct Levelled {
    float height{};
    bool applied{};
};

/// Folds one base corner into the piece. `below` is how far the corner sits
/// under the structure's height, negative when the corner is above it.
/// Corners more than `reach` above the structure do not widen the plot.
inline void note_base_corner(
    BasePiece& piece, float below, float corner_x, float corner_z, float depth_limit, float reach
) noexcept {
    piece.depth = std::max(piece.depth, std::min(depth_limit, below));
    if (-below > reach)
        return;
    piece.left = std::min(piece.left, corner_x);
    piece.right = std::max(piece.right, corner_x);
    piece.top = std::min(piece.top, corner_z);
    piece.bottom = std::max(piece.bottom, corner_z);
}

/// The shared base cap: one map pixel down, two map pixels of overhang.
inline void
note_base_corner(BasePiece& piece, float below, float corner_x, float corner_z) noexcept {
    note_base_corner(piece, below, corner_x, corner_z, deepest_base, base_reach);
}

/// Lowers a ground vertex toward the plots around it.
/// An interior wins outright. Tied skirts keep the lower height.
/// `separation` drops the plot a little under the base. `lift` raises a
/// decal back toward the surface. An empty candidate list leaves `height`.
template <class PlotLike>
[[nodiscard]] inline Levelled levelled_ground(
    float x,
    float y,
    float centre_x,
    float centre_y,
    float height,
    std::span<const PlotLike> plots,
    std::span<const std::size_t> candidates,
    float blend_width,
    float separation,
    float lift
) noexcept {
    float strongest{};
    float target{};
    for (const auto plot_index : candidates) {
        const auto& plot = plots[plot_index];
        if (centre_x > plot.left && centre_x < plot.right && centre_y > plot.top &&
            centre_y < plot.bottom) {
            strongest = 1;
            target = plot.height;
            break;
        }
        const float distance =
            std::max({plot.left - x, x - plot.right, plot.top - y, y - plot.bottom, 0.0F});
        const float blend = std::clamp(1 - distance / blend_width, 0.0F, 1.0F);
        if (blend > strongest || (blend == strongest && plot.height < target)) {
            strongest = blend;
            target = plot.height;
        }
    }
    if (strongest == 0)
        return {height, false};
    target -= separation;
    target += lift;
    return {std::lerp(height, target, strongest), true};
}

/// Terrain height for a painted row.
/// The classic picture shows world row z at painted row z minus half the
/// height, so a taller row behind this one can cover it. The search starts
/// at the far side and keeps the first row whose height still reaches the
/// painted row; that row hides the ones behind it.
template <class Sample>
[[nodiscard]] inline float painted_row_height(float x, float painted_y, float cell, Sample sample) {
    const float pace = cell * 0.5F;
    if (!(pace > 0.0F) || !std::isfinite(x) || !std::isfinite(painted_y))
        return sample(x, painted_y);
    constexpr float tallest = 255.F;
    const float start = (std::floor(tallest * 0.5F / pace) + 1.F) * pace;
    for (float shift = start; shift > 0.0F; shift -= pace) {
        const float height = sample(x, painted_y + shift);
        if (height * 0.5F >= shift)
            return height;
    }
    return sample(x, painted_y);
}

} // namespace oa::app::structure_ground

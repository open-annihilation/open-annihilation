// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Units drawn as dots once the view is farther out than After zoom.
#pragma once

#include "oa/app/shell/live_picture.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/sight.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>

namespace oa::kingdoms::app {

/// True when a pixel lies on the five-pixel square a far unit is drawn as.
/// The square is centred on the unit, the same five pixels the picture draws.
///
/// @param centre_x the unit's screen column
/// @param centre_y its screen row
/// @param x the pixel's column
/// @param y its row
/// @return true when the square covers the pixel
[[nodiscard]] constexpr bool
marker_square_covers(int32_t centre_x, int32_t centre_y, int32_t x, int32_t y) noexcept {
    constexpr int32_t side = 5;
    const int32_t left = centre_x - side / 2;
    const int32_t top = centre_y - side / 2;
    return x >= left && x < left + side && y >= top && y < top + side;
}

/// Lists each unit the player may see as a dot, and leaves its model out.
///
/// A carried unit is not listed: its carrier's dot is the one drawn. A unit
/// in black fog is listed neither, and its model is left out too. Scenery,
/// a feature and a piece in the air stay models. A health plate, the colour
/// picture with no indexed frame, and a unit's shadow are left out. A selected unit gains a box
/// seven screen pixels across, one pixel outside the five-pixel square.
/// With no marker size, or a zoom that is not positive, the frame's models,
/// pictures and lines stay as they are and any dots already listed are cleared.
///
/// @param[in,out] frame the frame the match just walked
/// @param sight what the player sees of the map
/// @param marker_pixels 5 when dots apply at this zoom, otherwise 0
/// @param zoom screen pixels to a map pixel
/// @param selected the unit numbers that are selected
inline void lay_unit_markers(
    oa::present::scene::Frame& frame,
    const oa::app::LiveSight& sight,
    float marker_pixels,
    float zoom,
    std::span<const uint32_t> selected
) {
    namespace scene = oa::present::scene;
    frame.unit_markers.clear();
    if (!(marker_pixels > 0.0F) || !(zoom > 0.0F))
        return;
    for (auto& sprite : frame.sprites) {
        if (sprite.packed != nullptr && sprite.frame == nullptr &&
            sprite.use == oa::present::PictureUse::effect)
            sprite.packed = nullptr;
        if (sprite.under_unit) {
            sprite.frame = nullptr;
            sprite.packed = nullptr;
        }
    }
    const auto black = [&](const scene::FixedPoint& position) {
        if (!sight.mapping && !sight.line_of_sight)
            return false;
        constexpr float fixed_one = 65536.0F;
        constexpr float lift = 0.5F;
        const float east = static_cast<float>(position.x) / fixed_one;
        const float height = static_cast<float>(position.y) / fixed_one;
        const float south = static_cast<float>(position.z) / fixed_one;
        const int32_t x = static_cast<int32_t>(east);
        const int32_t z = static_cast<int32_t>(south - height * lift);
        constexpr int32_t edge = scene::fog_tile_pixels;
        const int32_t column = x / edge;
        const int32_t row = z / edge;
        if (x < 0 || z < 0 || column >= sight.width || row >= sight.height)
            return sight.mapping;
        const auto index = static_cast<std::size_t>(row) * static_cast<std::size_t>(sight.width) +
                           static_cast<std::size_t>(column);
        if (sight.mapping && (index >= sight.player_bits.size() ||
                              (sight.player_bits[index] & sight.mapped_bits) == 0))
            return true;
        const scene::FogOptions options{sight.line_of_sight, sight.mapping, 0};
        const bool shown = scene::cell_shown_in_sight(
            index < sight.coverage.size() ? sight.coverage[index] : uint16_t{0},
            index < sight.player_bits.size() ? sight.player_bits[index] : uint16_t{0},
            sight.mapped_bits,
            options
        );
        // Explored ground out of sight is grey. A dot is only for what is seen now.
        return !shown;
    };
    // Seven screen pixels, one outside the five-pixel square, as 16.16 map pixels.
    const double across = 3.5 / static_cast<double>(zoom);
    const auto half = static_cast<int32_t>(std::lround(across * 65536.0));
    const auto chosen = [&](uint32_t id) {
        return std::ranges::find(selected, id) != selected.end();
    };
    for (auto& mesh : frame.meshes) {
        if (mesh.id == 0 || mesh.scenery || !mesh.drawn || mesh.model == nullptr)
            continue;
        const bool hidden = black(mesh.position);
        const bool again =
            std::ranges::any_of(frame.unit_markers, [&](const scene::MarkerDraw& marker) {
                return marker.id == mesh.id;
            });
        if (!hidden && !again) {
            frame.unit_markers.push_back({mesh.id, mesh.owner, mesh.position});
            if (chosen(mesh.id)) {
                const auto& at = mesh.position;
                const scene::FixedPoint corners[4] = {
                    {at.x - half, at.y, at.z - half},
                    {at.x + half, at.y, at.z - half},
                    {at.x + half, at.y, at.z + half},
                    {at.x - half, at.y, at.z + half},
                };
                for (int side = 0; side < 4; ++side) {
                    scene::LineDraw edge{};
                    edge.color = {0, 255, 0};
                    edge.world = {corners[side], corners[(side + 1) % 4]};
                    frame.lines.push_back(edge);
                }
            }
        }
        mesh.drawn = false;
        mesh.model = nullptr;
    }
}

} // namespace oa::kingdoms::app

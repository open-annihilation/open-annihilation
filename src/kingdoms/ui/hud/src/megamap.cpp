// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/megamap.hpp"

#include "oa/present/drawing/rings.hpp"

#include <algorithm>
#include <cstdlib>
#include <iterator>

namespace oa::kingdoms::ui::hud {

bool megamap_draws_feature(const KingdomsFeature& feature) noexcept {
    if (feature.sacred_site > 0.0F)
        return true;
    return (feature.flags & OA_KINGDOMS_FEATURE_INDESTRUCTIBLE) != 0 &&
           (feature.flags & OA_KINGDOMS_FEATURE_RECLAIMABLE) == 0;
}

void megamap_dot(MegamapCanvas& canvas, int32_t x, int32_t y, uint8_t ink) noexcept {
    const auto& map = canvas.map;
    if (x < map.inset_x || y < map.inset_y || x >= map.inset_x + map.width ||
        y >= map.inset_y + map.height)
        return;
    const auto at = static_cast<std::size_t>(y) * static_cast<std::size_t>(canvas.pitch) +
                    static_cast<std::size_t>(x);
    if (x < canvas.pitch && at < canvas.pixels.size())
        canvas.pixels[at] = ink;
}

void megamap_line(
    MegamapCanvas& canvas,
    std::array<int32_t, 2> from,
    std::array<int32_t, 2> to,
    uint8_t ink,
    int32_t dashes,
    int32_t phase
) noexcept {
    const int32_t across = to[0] - from[0];
    const int32_t down = to[1] - from[1];
    const int32_t steps = std::max(std::abs(across), std::abs(down));
    for (int32_t step = 0; step <= steps; ++step) {
        if (dashes > 0 && (step + phase) / dashes % 2 != 0)
            continue;
        const int32_t whole = std::max(steps, 1);
        megamap_dot(canvas, from[0] + across * step / whole, from[1] + down * step / whole, ink);
    }
}

void megamap_ring(
    MegamapCanvas& canvas, std::array<int32_t, 2> centre, int32_t radius, uint8_t ink
) noexcept {
    const auto& map = canvas.map;
    if (map.pixels_x <= 0)
        return;
    const auto drawn =
        static_cast<int32_t>(static_cast<int64_t>(radius) * map.width / map.pixels_x);
    if (drawn <= 0)
        return;
    oa::present::drawing::ring_chords(
        centre[0], centre[1], drawn, [&](int32_t x, int32_t y, int32_t u, int32_t v) {
            megamap_line(canvas, {x, y}, {u, v}, ink);
        }
    );
}

void megamap_site(
    MegamapCanvas& canvas, std::array<int32_t, 2> centre, int32_t columns, int32_t rows, uint8_t ink
) noexcept {
    constexpr int32_t cell_pixels = 16;
    const auto& map = canvas.map;
    if (map.pixels_x <= 0 || map.pixels_y <= 0)
        return;
    const int32_t width = std::max(1, columns * cell_pixels * map.width / map.pixels_x);
    const int32_t height = std::max(1, rows * cell_pixels * map.height / map.pixels_y);
    const int32_t left = centre[0] - width / 2;
    const int32_t top = centre[1] - height / 2;
    const std::array<int32_t, 2> corners[]{
        {left, top}, {left + width, top}, {left + width, top + height}, {left, top + height}
    };
    for (std::size_t corner = 0; corner < std::size(corners); ++corner)
        megamap_line(canvas, corners[corner], corners[(corner + 1) % std::size(corners)], ink);
}

std::size_t megamap_weapon_reach(
    const KingdomsUnit& unit, std::span<const KingdomsWeapon> weapons, std::array<int32_t, 3>& reach
) noexcept {
    std::size_t count = 0;
    for (const auto& slot : unit.weapons) {
        if (slot.weapon == 0 || slot.weapon >= weapons.size() || count >= reach.size())
            continue;
        if (const int32_t range = weapons[slot.weapon].range; range > 0)
            reach[count++] = range;
    }
    return count;
}

} // namespace oa::kingdoms::ui::hud

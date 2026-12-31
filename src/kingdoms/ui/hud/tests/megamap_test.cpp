// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The marks of the full map: which features it shows, and lines, rings,
// footprints and dots cut to the map's rectangle in its picture.

#include "oa/kingdoms/ui/hud/megamap.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>

namespace {

using namespace oa::kingdoms;

constexpr int32_t side = 20;

/// A 20-pixel picture whose map, 160 map pixels a side, fills its middle 10.
struct Picture {
    std::vector<uint8_t> pixels = std::vector<uint8_t>(side * side);
    ui::hud::MegamapCanvas canvas{pixels, side, {10, 10, 160, 160, 5, 5, 0, 0}};

    [[nodiscard]] int count(uint8_t ink) const {
        return static_cast<int>(std::ranges::count(pixels, ink));
    }

    [[nodiscard]] uint8_t at(int32_t x, int32_t y) const {
        return pixels[static_cast<std::size_t>(y * side + x)];
    }
};

void features() {
    KingdomsFeature rock{};
    rock.flags = OA_KINGDOMS_FEATURE_INDESTRUCTIBLE;
    OA_CHECK(ui::hud::megamap_draws_feature(rock));
    rock.flags |= OA_KINGDOMS_FEATURE_RECLAIMABLE;
    OA_CHECK(!ui::hud::megamap_draws_feature(rock));
    const KingdomsFeature tree{};
    OA_CHECK(!ui::hud::megamap_draws_feature(tree));
    KingdomsFeature sacred{};
    sacred.sacred_site = 1.0F;
    OA_CHECK(ui::hud::megamap_draws_feature(sacred));
}

void lines() {
    Picture whole;
    // Only the ten pixels on the map are drawn.
    ui::hud::megamap_line(whole.canvas, {0, 8}, {19, 8}, 7);
    OA_CHECK(whole.count(7) == 10);
    OA_CHECK(whole.at(4, 8) == 0 && whole.at(5, 8) == 7);
    Picture dashed;
    ui::hud::megamap_line(dashed.canvas, {5, 8}, {14, 8}, 7, 2);
    OA_CHECK(dashed.at(6, 8) == 7 && dashed.at(7, 8) == 0 && dashed.at(9, 8) == 7);
    Picture moved;
    ui::hud::megamap_line(moved.canvas, {5, 8}, {14, 8}, 7, 2, 2);
    OA_CHECK(moved.at(5, 8) == 0 && moved.at(7, 8) == 7);
}

void rings() {
    Picture ring;
    // 48 map pixels are 3 of the picture's.
    ui::hud::megamap_ring(ring.canvas, {10, 10}, 48, 3);
    OA_CHECK(ring.at(13, 10) == 3 && ring.at(7, 10) == 3 && ring.at(10, 13) == 3);
    OA_CHECK(ring.at(10, 10) == 0);
    Picture none;
    ui::hud::megamap_ring(none.canvas, {10, 10}, 15, 3);
    OA_CHECK(none.count(3) == 0);
}

void sites() {
    Picture site;
    // Four cells by two are 4 pixels by 2.
    ui::hud::megamap_site(site.canvas, {10, 10}, 4, 2, 6);
    OA_CHECK(site.at(8, 9) == 6 && site.at(12, 11) == 6 && site.at(10, 10) == 0);
    OA_CHECK(site.count(6) == 12);
}

void reach() {
    std::array<KingdomsWeapon, 3> weapons{};
    weapons[1].range = 300;
    weapons[2].range = 90;
    KingdomsUnit unit{};
    unit.weapons[0].weapon = 2;
    unit.weapons[2].weapon = 1;
    std::array<int32_t, 3> found{};
    OA_CHECK(ui::hud::megamap_weapon_reach(unit, weapons, found) == 2);
    OA_CHECK(found[0] == 90 && found[1] == 300);
}

} // namespace

int main() {
    features();
    lines();
    rings();
    sites();
    reach();
    std::puts("kingdoms-ui-hud-megamap-test: ok");
    return oa::test::check_exit_status();
}

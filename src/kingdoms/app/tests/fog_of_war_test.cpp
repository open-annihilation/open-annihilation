// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' Fog of war. Classic, the default, leaves a hard step between a
// seen cell and a hidden one. Smooth is the turned picture's edge: the ground
// fades from the middle of one sight cell to the middle of the next, and past
// the last known cell it is black. A choice stored for Total Annihilation
// does not smooth Kingdoms' fog.

#include "flat_map.hpp"
#include "renderer_live_scene.hpp"

#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace {

namespace scene = oa::present::scene;
namespace live = oa::app::renderer_live_scene;
namespace settings = oa::ui::engine_settings;
using oa::kingdoms::app::test::FlatMap;

constexpr int32_t cells = 3;
constexpr float row = 16;
constexpr float tolerance = 0.001F;

/// The ground's brightness along the middle of the cells. -1 where no corner
/// lies at that column.
float brightness_at(const live::Scene& built, float x) {
    for (const auto& vertex : built.vertices) {
        if (vertex.x == x && std::abs(vertex.z - vertex.height * 0.5F - row) < tolerance)
            return vertex.brightness;
    }
    return -1;
}

/// Draws the shared picture of one seen cell, one explored cell and one that
/// was never mapped.
bool draw_edge(live::Scene& built, std::string& error) {
    FlatMap level(cells, 1, 1);
    scene::Frame frame;
    std::array<uint16_t, cells> coverage{1, 0, 0};
    std::array<uint16_t, cells> mapped{1, 1, 0};
    oa::PaletteBytes palette{};
    palette[4] = 255;
    live::Inputs inputs;
    inputs.terrain = &level.source;
    inputs.palette = &palette;
    inputs.frame = &frame;
    inputs.nanolathe_lighting = false;
    inputs.models_on_card = false;
    inputs.sight.coverage = coverage;
    inputs.sight.player_bits = mapped;
    inputs.sight.width = cells;
    inputs.sight.height = 1;
    inputs.sight.mapped_bits = 1;
    inputs.sight.line_of_sight = true;
    inputs.sight.mapping = true;
    inputs.left = 0;
    inputs.top = 0;
    inputs.right = scene::terrain_cell_edge * cells;
    inputs.bottom = scene::terrain_cell_edge;
    return live::build(inputs, built, error);
}

} // namespace

int main() {
    settings::Inputs kingdoms{};
    kingdoms.own_keys = "open-annihilation.kingdoms.";
    const auto defaults = settings::default_settings(kingdoms);
    OA_CHECK(defaults.fog_of_war == settings::FogOfWar::classic);
    OA_CHECK(settings::default_settings({}).fog_of_war == settings::FogOfWar::smooth);

    oa::platform::preferences::Values totala;
    totala[std::string{settings::key::fog_of_war}] = "smooth";
    OA_CHECK(
        settings::read_settings(totala, kingdoms, false).fog_of_war == settings::FogOfWar::classic
    );

    oa::platform::preferences::Values own;
    own["open-annihilation.kingdoms.fog-of-war"] = "smooth";
    const auto chosen = settings::read_settings(own, kingdoms, false);
    OA_CHECK(chosen.fog_of_war == settings::FogOfWar::smooth);

    live::Scene built;
    std::string error;
    OA_CHECK(draw_edge(built, error));
    const float seen = brightness_at(built, 16);
    const float between = brightness_at(built, 32);
    const float explored = brightness_at(built, 48);
    const float fading = brightness_at(built, 64);
    const float unknown = brightness_at(built, 80);
    OA_CHECK(seen > between);
    OA_CHECK(between > explored);
    OA_CHECK(explored > fading);
    OA_CHECK(fading > unknown);
    OA_CHECK(unknown == 0);
    // The fade runs across the cells, not along a single picture pixel.
    OA_CHECK(between > 0);
    OA_CHECK(between < seen);
    OA_CHECK(fading > unknown);
    OA_CHECK(seen - unknown > 0.5F);
    return oa::test::check_exit_status();
}

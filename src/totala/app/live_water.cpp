// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "live_water.hpp"

#include "renderer_live_gpu.hpp"
#include "renderer_live_scene.hpp"
#include "renderer_water.hpp"
#include "renderer_water_surface.hpp"

#include "oa/present/card_scene/renderer_water_shading.hpp"

#include "oa/formats/tnt.hpp"

#include <algorithm>
#include <cstdint>

namespace oa::app {

namespace {

renderer_water::Kind stir_kind(uint8_t kind) noexcept {
    if (kind == 0)
        return renderer_water::Kind::firing;
    if (kind == 1)
        return renderer_water::Kind::hit;
    return renderer_water::Kind::water_impact;
}

} // namespace

void tint_shown_shimmer(
    const renderer_live_gpu::WaterEffects* water, renderer_live_gpu::Vertex& vertex
) noexcept {
    if (water == nullptr || !(water->shimmer > 0) || !(water->detail > 0))
        return;
    const float depth = water->sea_level - vertex.height;
    if (!(depth > 0.5F) || !(vertex.water_art > 0))
        return;
    const float kind = vertex.terrain_size;
    if (kind == -2 || kind == -3 || kind == -4 || kind == -6 || kind == -7)
        return;
    oa::present::card::Vertex shaded{};
    shaded.colour.red = vertex.red;
    shaded.colour.green = vertex.green;
    shaded.colour.blue = vertex.blue;
    renderer_water_shading::apply(
        shaded,
        vertex.x,
        vertex.z,
        depth,
        static_cast<double>(water->seconds),
        water->shimmer * water->detail,
        0
    );
    vertex.red = shaded.colour.red;
    vertex.green = shaded.colour.green;
    vertex.blue = shaded.colour.blue;
}

void apply_live_water(
    const LiveView& view,
    renderer_live_scene::Inputs& inputs,
    renderer_water::SurfaceCache& cache,
    renderer_water::WindState& wind,
    const void*& sampled,
    std::vector<renderer_water::Disturbance>& stirs
) {
    const auto& asked = view.water;
    const renderer_water::Sea sea{asked.lava, asked.swallows_shots};
    const auto shown = renderer_water::shown_levels(
        sea, {asked.ripples, asked.coastal_waves, asked.shimmer, asked.reflections}
    );
    const bool shown_any =
        shown.ripples > 0 || shown.coast > 0 || shown.shimmer > 0 || shown.reflections > 0;
    stirs.clear();
    // None shown is the picture drawn with the scene's water left at none,
    // including its surface. A surface with every strength at 0 would still
    // mark the ground's water art.
    if (!shown_any || inputs.frame == nullptr)
        return;
    const float zoom = view.zoom;
    auto& water = inputs.water;
    water.ripples = shown.ripples;
    water.coastal_waves = shown.coast;
    water.shimmer = shown.shimmer;
    water.reflections = shown.reflections;
    water.sea_level = static_cast<float>(inputs.frame->view.sea_level);
    water.seconds = static_cast<float>(view.tick % 108000U) / 30.0F;
    water.detail = std::clamp((zoom - 0.25F) / 0.25F, 0.0F, 1.0F);
    water.fine_detail = renderer_water_surface::fine_detail(zoom);
    const auto* const map = static_cast<const formats::tnt::Map*>(asked.map);
    if (map == nullptr)
        sampled = nullptr;
    else if (sampled != asked.map) {
        cache.reset(*map, asked.palette);
        wind.reset(*map);
        sampled = asked.map;
    }
    wind.advance(view.tick);
    water.wind = wind.value;
    if (map != nullptr)
        inputs.water_surface = &cache;
    if (!asked.stirs.empty() && renderer_water::stirred_by_shots(sea)) {
        stirs.reserve(asked.stirs.size());
        for (const LiveStir& stir : asked.stirs) {
            renderer_water::Disturbance event;
            event.x = stir.x;
            event.z = stir.z;
            event.birth = stir.birth;
            event.strength = stir.strength;
            event.kind = stir_kind(stir.kind);
            stirs.push_back(event);
        }
    }
    inputs.water_disturbances = stirs;
}

} // namespace oa::app

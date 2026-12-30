// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The water a live picture asks for, copied onto the scene both games draw.
#pragma once

#include "oa/app/shell/live_picture.hpp"

#include <vector>

namespace oa::app::renderer_live_gpu {
struct Vertex;
struct WaterEffects;
} // namespace oa::app::renderer_live_gpu

namespace oa::app::renderer_live_scene {
struct Inputs;
}

namespace oa::app::renderer_water {
class SurfaceCache;
struct WindState;
struct Disturbance;
} // namespace oa::app::renderer_water

namespace oa::app {

/// Tints one corner the way Underwater shimmer tints a picture, for a drawer
/// that has no fragment shader. Foam, reflections, rings and map features are
/// left as they stand, and so is anything out of the water or off the map's
/// water art. The corner does not move.
///
/// @param water the picture's water, or null for none
/// @param[in,out] vertex the corner
void tint_shown_shimmer(
    const renderer_live_gpu::WaterEffects* water, renderer_live_gpu::Vertex& vertex
) noexcept;

/// Copies the water a picture asks for onto the scene the live drawer builds.
///
/// Every shown strength at 0 leaves that scene's water untouched, so the
/// picture is the one drawn with no water asked for. A map is sampled once
/// for each map the picture names, and only while a strength is shown.
///
/// @param view the picture, whose water names the strengths, the sea and the map
/// @param[in,out] inputs the scene; its frame gives the sea's height
/// @param[in,out] cache the sampled sea, kept across pictures of one match
/// @param[in,out] wind the map's flow, kept with the cache
/// @param[in,out] sampled the map last sampled; null before any
/// @param[in,out] stirs the rings the picture's stirs became, emptied when
///     none are shown
void apply_live_water(
    const LiveView& view,
    renderer_live_scene::Inputs& inputs,
    renderer_water::SurfaceCache& cache,
    renderer_water::WindState& wind,
    const void*& sampled,
    std::vector<renderer_water::Disturbance>& stirs
);

} // namespace oa::app

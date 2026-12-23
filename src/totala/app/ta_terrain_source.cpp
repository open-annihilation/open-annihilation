// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "ta_render_profile.hpp"

namespace oa::app {

void bind_match_terrain(
    TaRenderProfile& profile,
    const oa::formats::tnt::Map* map,
    uint64_t revision,
    const oa::present::materials::MapLight* light
) noexcept {
    profile.terrain_binding.map = map;
    profile.terrain_binding.revision = revision;
    if (light != nullptr && light->enabled) {
        profile.terrain_light = *light;
        profile.terrain_binding.light = &profile.terrain_light;
    } else {
        profile.terrain_light = {};
        profile.terrain_binding.light = nullptr;
    }
    oa::present::gpu_world::bind_tile_source(profile.terrain_source, profile.terrain_binding);
}

} // namespace oa::app

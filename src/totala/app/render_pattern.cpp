// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The processor's picture of the start-up function test's known pattern.
// The shell asks for it so the shared renderer host does not include the
// world renderer's headers.

#include "oa/present/world_renderer/scene_filter.hpp"

#include <cstdint>

namespace oa::app {

void processor_pattern_reference(
    const uint8_t* pattern,
    uint32_t pattern_side,
    const uint32_t* overlay,
    uint32_t reduced_side,
    uint32_t prescale_factor,
    double pattern_scale,
    uint8_t* reference
) {
    namespace world_renderer = oa::present::world_renderer;
    const world_renderer::RgbSource scene{pattern, pattern_side, pattern_side, pattern_side};
    const world_renderer::RgbTarget picture{reference, reduced_side, reduced_side, reduced_side};
    world_renderer::ScenePlacement placement{};
    placement.scale_x = pattern_scale;
    placement.scale_y = pattern_scale;
    world_renderer::sharp_bilinear_rgb24(scene, placement, prescale_factor, picture);
    world_renderer::overlay_rgb24(picture, overlay, reduced_side);
}

} // namespace oa::app

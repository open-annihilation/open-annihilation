// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The device operations recording and replaying a picture share.
#pragma once

#include "oa/kingdoms/present/core/picture_tiles.hpp"
#include "oa/kingdoms/present/core/software_backend.hpp"

namespace oa::kingdoms::present::scene {

/// Binds a picture's walk to a device: its state and key changes are made at
/// once. The caller adds the draws.
///
/// @tparam Walk a record holding `backend` and a `holder` of its own
/// @param[in,out] walk the walk, which outlives the result
/// @return the walk's operations
template <class Walk>
[[nodiscard]] core::ScenePictures device_scene(Walk& walk) {
    core::ScenePictures scene{};
    scene.access = walk.backend.hooks.pixels;
    scene.key = [](void* context, oa_ref32, uint32_t colour) {
        static_cast<Walk*>(context)->backend.set_color16(colour);
    };
    auto& draw = scene.draw;
    draw.context = &walk;
    draw.holder = [](void* context) -> KingdomsDrawHolder& {
        return static_cast<Walk*>(context)->holder;
    };
    draw.acquire = [](void*, KingdomsDrawHolder& holder) { return holder.backend; };
    draw.leave = [](void*, KingdomsDrawHolder&) {};
    draw.set_state = [](void* context, oa_ref32, int32_t state) {
        static_cast<Walk*>(context)->backend.set_state(state);
    };
    return scene;
}

} // namespace oa::kingdoms::present::scene

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The 16-bit device's drawing of a recorded frame.
#pragma once

#include "oa/kingdoms/present/scene/blend_map.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"

#include "oa/kingdoms/present/core/software_backend.hpp"

#include <cstddef>
#include <span>

namespace oa::kingdoms::present::scene {

/// How much of a frame the device has drawn.
struct ReplayMark {
    std::size_t ground{};
    std::size_t draws{};
    std::size_t shroud{};
};

/// The match's drawing, on the device a frame is drawn on, of the meshes an
/// installed graphics pack gives the model of
/// (oa::present::scene::MeshModel::from_pack). A frame holds no rectangle
/// for the body or the shadow of such a mesh: each is drawn here, at its
/// place among the draws. Both operations are required.
struct PackDraws {
    void* context{};
    /// Draws a mesh's body.
    ///
    /// @param context the match's own
    /// @param frame the frame being drawn
    /// @param mesh the mesh's place in the frame's meshes
    /// @param[in,out] backend the device, whose blend and keys it may change
    /// @param covers draw it without its mix, over whatever lies under it
    void (*body)(
        void* context,
        const KingdomsFrame& frame,
        uint32_t mesh,
        core::SoftwareBackend& backend,
        bool covers
    ){};
    /// Draws the shadow a mesh casts (oa::present::scene::MeshShadow), with
    /// the same arguments.
    void (*shadow)(
        void* context,
        const KingdomsFrame& frame,
        uint32_t mesh,
        core::SoftwareBackend& backend,
        bool covers
    ){};
};

/// Draws rectangles, each in its own state. The device's state is put back.
///
/// @param quads the rectangles, in order
/// @param[in,out] backend the device
/// @param pictures the match's textures
/// @param[in,out] map takes what each rectangle mixes on each pixel; null for a frame
///     that is only drawn, since finding it draws every rectangle twice more
void replay_quads(
    std::span<const DeviceQuad> quads,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures,
    BlendMap* map = nullptr
);

/// Draws some of a frame's draws, in order. The device's state is put back.
///
/// @param frame the frame
/// @param first the first draw
/// @param last the draw after the last
/// @param[in,out] backend the device
/// @param pictures the match's textures
/// @param[in,out] map takes what each draw mixes on each pixel, as replay_quads fills it
/// @param pack draws the meshes a graphics pack gives the model of; null
///     leaves them out, as every mesh without rectangles is
void replay_draws(
    const KingdomsFrame& frame,
    std::size_t first,
    std::size_t last,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures,
    BlendMap* map = nullptr,
    const PackDraws* pack = nullptr
);

/// Draws what the frame holds and the mark has not passed: the terrain, the
/// draws under the fog, the fog and the draws over it.
///
/// @param frame the frame
/// @param[in,out] mark how far the device has got
/// @param[in,out] backend the device
/// @param pictures the match's textures
/// @param pack as replay_draws takes it
/// @param[in,out] map receives the pixel blends for a renderer comparison, or null
void replay_pending(
    const KingdomsFrame& frame,
    ReplayMark& mark,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures,
    const PackDraws* pack = nullptr,
    BlendMap* map = nullptr
);

} // namespace oa::kingdoms::present::scene

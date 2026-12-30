// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/core/picture_tiles.hpp"
#include "oa/kingdoms/present/model/model_cache.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"

namespace oa::kingdoms::present::model {

/// A projectile draws into the upper left quarter of the shared picture.
/// Each deferred draw retains its own plane until the frame is consumed.
struct ShotPicture {
    core::PictureSurface surface{};
    oa_ref32 texture{};
    std::vector<sim::core::battle::AxisVector> rotated{};
    std::vector<core::PicturePoint> projected{};
};

/// The same device lock and sprite submission used by other world pictures.
struct ShotDisplay {
    core::HandlerDrawHooks draw{};
    void* context{};
    void (*clear)(void*, core::PictureSurface&, uint8_t){};
    oa_ref32 (*current)(void*, const KingdomsFeatureCursor&){};
    void (*textured)(
        void*, const core::PictureSurface&, std::span<const core::PicturePoint>, oa_ref32
    ){};
    void (*solid)(
        void*, const core::PictureSurface&, std::span<const core::PicturePoint>, uint8_t
    ){};
    void (*palette)(void*, oa_ref32, oa_ref32){};
    void (*changed)(void*, oa_ref32){};
};

/// Draws the root faces at the projectile's live orientation without a depth test.
/// @param game camera origin
/// @param point live world position
/// @param geometry loaded model with bound materials
/// @param angles roll, heading and pitch
/// @param palette side palette
/// @param[in,out] picture retained workspace and texture
/// @param display renderer and face operations
void render_project_shot(
    const KingdomsGame& game,
    KingdomsPoint point,
    LoadedGeometry& geometry,
    sim::core::battle::AxisAngles angles,
    oa_ref32 palette,
    ShotPicture& picture,
    const ShotDisplay& display
);

} // namespace oa::kingdoms::present::model

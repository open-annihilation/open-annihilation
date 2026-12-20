// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/geometry.hpp"
#include "oa/kingdoms/present/core/polygon.hpp"
#include "oa/kingdoms/present/model/model_cache.hpp"
#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/present/scene/render_profile.hpp"

namespace oa::kingdoms::present::model {

/// Direction of the incoming light and the two contributions to a shade row.
struct ModelLight {
    base::geometry::Vec3f direction{-0.464991f, 0.813733f, -0.348743f};
    int32_t ambient{5}, diffuse{19};
};

/// Fill and transparent index of every model image of this game.
inline constexpr uint8_t model_image_key = 9;

/// The game's model policy in the shared profile's shape, from its light.
/// A render profile of this game takes its model policy from here.
///
/// @param light the game's model light
/// @return the policy
[[nodiscard]] oa::present::ModelPolicy model_policy(const ModelLight& light) noexcept;

/// Side tables, geometry and texture frames borrowed during a model draw.
struct ModelMesh {
    ModelView state;
    LoadedGeometry& geometry;
    const core::PictureAccess& pixels;
    uint32_t traits{};
    uint8_t team{}, key{};
    ModelLight light{};
    std::span<const uint8_t> shades{};
    void* context{};
    /// Resolves a bound texture or a temporary material to its indexed frame.
    core::Picture (*texture)(void*, oa_ref32, uint16_t){};
    bool double_size{};
    /// The two planes keep their allocated stride between draws of different sizes.
    core::Picture* composite{};
    std::span<uint8_t> workspace{};
    std::span<const uint8_t> alpha{};
};

/// Receives posed corners in face order, including faces away from the classic camera.
/// A null texture denotes a solid colour. References last until the callback returns.
struct PosedFaces {
    void* context{};
    void (*face)(
        void*, std::span<const KingdomsPoint>, const core::Picture*, uint8_t colour, uint8_t level
    ){};
};

/// Visits one layer with the same piece selection, shading and frame lookup as its picture.
/// @param model live posed geometry and side tables
/// @param lighting enables the model light
/// @param cached first layer if true, moving layer otherwise
/// @param destination consumes the visible pieces before camera culling
void visit_posed_faces(
    const ModelMesh& model, bool lighting, bool cached, const PosedFaces& destination
);

/// Projects a posed vertex relative to the picture origin for both sizing and drawing.
/// Depth stays in whole model units regardless of picture resolution.
[[nodiscard]] core::DepthVertex project_model_vertex(
    const KingdomsPoint& point, int32_t detail, bool shadow, bool double_size
) noexcept;

/// Copies the top left depth of each double-size sample group into the cached layer.
void render_copy_sparse_depth(
    const core::Picture& source, const core::Picture& target, const core::PictureAccess& pixels
);

/// Paints one layer into its colour and depth planes.
/// @param picture sized destination
/// @param model current unit pose, texture bindings and lighting
/// @param lighting enables shade lookup even on pieces using a constant level
/// @param cached selects the first layer and freezes animated textures at frame zero
void ui_hud_build_overlay_mesh(
    core::Picture& picture, const ModelMesh& model, bool lighting, bool cached
);

/// Projects the shadow casters and clears the covered pixels to the shadow index.
void ui_hud_project_overlay_point(core::Picture& picture, const ModelMesh& model);

} // namespace oa::kingdoms::present::model

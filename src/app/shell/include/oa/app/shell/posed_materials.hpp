// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The faces of a recorded frame's models, as the turned ground picture takes
// them: a texture for each picture and shade, with the triangles it covers.
#pragma once

#include "oa/app/shell/ground_picture.hpp"
#include "oa/base/geometry.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace oa::app {

/// One drawn face of a posed model.
struct PosedFace {
    /// Its corners in outline order, with the texels they show. They last
    /// until the visit returns.
    std::span<const GroundVertex> corners{};
    /// The classic picture's pixels its corners lie between, those included.
    oa::Rect32 box{};
    const oa::present::scene::FacePicture* picture{}; ///< null for one colour
    uint8_t colour{};                                 ///< the palette index of such a face
    uint8_t row{}; ///< the shade row it takes, if the mesh is lit
};

/// Visits the faces of one layer of a model, those away from the classic
/// camera too: the pieces from the last to the first, each piece's faces in
/// the order they draw. The plate a model is picked by and a face under three
/// corners are left out.
///
/// @param frame the recorded frame
/// @param profile the game's rules, for its models' light
/// @param layer which of the frame's models, and which of its pieces
/// @param visit receives each face
void visit_posed_layer(
    const oa::present::scene::Frame& frame,
    const oa::present::GameRenderProfile& profile,
    const PosedLayer& layer,
    const std::function<void(const PosedFace&)>& visit
);

/// Measures where the base of a structure's layer meets the ground.
///
/// @param frame the recorded frame
/// @param profile the game's rules
/// @param layer which of the frame's models, and which of its pieces
/// @return the plot in the window; none for another model, or a layer above the ground
[[nodiscard]] std::optional<GroundPlot> posed_footprint(
    const oa::present::scene::Frame& frame,
    const oa::present::GameRenderProfile& profile,
    const PosedLayer& layer
);

/// The posed models of one picture.
struct PosedModels {
    std::vector<GroundMaterial> materials{}; ///< each with its triangles
    std::vector<GroundPlot> foundations{};   ///< the structures' plots, in the window
};

/// Builds the textures and triangles of the layers a picture shows posed.
///
/// @param frame the recorded frame
/// @param profile the game's rules: its colours, its light and the texture key
/// @param layers the chosen layers, in the order they draw
/// @return their materials and plots
[[nodiscard]] PosedModels posed_materials(
    const oa::present::scene::Frame& frame,
    const oa::present::GameRenderProfile& profile,
    std::span<const PosedLayer> layers
);

} // namespace oa::app

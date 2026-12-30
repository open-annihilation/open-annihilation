// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pixels a model's ground shadow darkens, read from the pictures its game
// drew, for a renderer that draws the shadow itself.
#pragma once

#include "oa/present/scene/frame.hpp"

#include <cstdint>
#include <vector>

namespace oa::present::model_pipeline {

/// The ground shadow a model drawn from its cached image casts, as the game
/// draws it: the pixels it darkens and where they lie, in game pixels.
struct GroundShadow {
    /// The shadow's left column and top row, in game pixels from the
    /// camera's corner of the battlefield; the renderer's origin is not
    /// added.
    int32_t left{};
    int32_t top{};
    int32_t width{};
    int32_t height{};
    /// width by height bytes, rows top to bottom: 1 where the shadow darkens
    /// what is under it, 0 elsewhere.
    std::vector<uint8_t> coverage;
};

/// Works out the ground shadow a game draws for a model drawn from its cached
/// image at one sample a game pixel, without drawing it.
///
/// A building casts its sheared shadow image; any
/// other model with shadows on casts its image's silhouette, without the
/// part a digger has below the ground and, where the image has a depth
/// plane, without the part under the water. The shadow lies scene::shadow_offset_x
/// right of the model, at the ground's height under it. The model's images
/// are read as the mesh names them; nothing is built.
///
/// @param mesh the model
/// @param camera_x camera x in 16.16 map pixels
/// @param camera_z camera z in 16.16 map pixels
/// @param[out] shadow the shadow; its coverage keeps its memory from call to call
/// @return false where the draw casts none: no cached image, no shadow of
///     its own (MeshShadow::shape), or a building's image not built
bool ground_shadow(
    const scene::MeshDraw& mesh, int32_t camera_x, int32_t camera_z, GroundShadow& shadow
);

} // namespace oa::present::model_pipeline

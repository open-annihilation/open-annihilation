// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// TA's planned frame as the live scene takes it: the shared frame, and beside
// it what TA plans for the card alone.
#pragma once

#include "renderer_live_scene.hpp"
#include "world_draws.hpp"

#include "oa/core/world.h"
#include "oa/present/model/model_draw.hpp"
#include "oa/present/scene/render_profile.hpp"

namespace oa::app {

/// Names a planned frame to the live scene, with its camera and its sea. Its
/// meshes are described afterwards (describe_meshes), once no model of it is
/// planned again.
///
/// @param[in,out] inputs the scene's inputs, which borrow the list
/// @param[in,out] list the planned frame, whose view is set
/// @param renderer the drawing context its models were planned with
inline void name_planned_frame(
    renderer_live_scene::Inputs& inputs,
    WorldDrawList& list,
    const oa::present::model::ModelRenderer& renderer
) {
    list.view.camera_x = renderer.camera_x;
    list.view.camera_y = renderer.camera_y;
    list.view.sea_level = renderer.world->game.sea_level;
    inputs.frame = &list;
    inputs.planned = list.models;
    inputs.planned_shadows = (renderer.graphics_flags & oa::present::model::graphics_shadows) != 0;
    inputs.policy = renderer.policy;
    inputs.moving_pieces_once_built = renderer.moving_pieces_once_built;
}

/// Gives the live scene the ground and the drawing rules of the game played,
/// so that the turned view mixes and colours pictures as the unturned one does.
///
/// @param[in,out] inputs the scene's inputs, which borrow the profile
/// @param profile the game's rules
inline void name_game_rules(
    renderer_live_scene::Inputs& inputs, const oa::present::GameRenderProfile& profile
) {
    inputs.terrain = profile.terrain;
    inputs.profile = &profile;
}

} // namespace oa::app

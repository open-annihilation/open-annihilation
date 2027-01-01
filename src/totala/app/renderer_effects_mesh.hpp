// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The lights and the heat renderer_effects::compose() draws over a
// battlefield, laid out as triangles any renderer on a graphics card draws
// without a shader of its own: the heat as rows that sample the battlefield
// moved along the row, the lights as quads of one falloff picture added to it.
#pragma once

#include "oa/present/card_scene/full_effects.hpp"
#include "renderer_effects.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace oa::app::renderer_effects_mesh {

/// The part of a render target the effects are laid over, in its pixels.
struct View {
    int width{};  ///< the part's size
    int height{}; ///< the part's size
    float left{}; ///< where the part's first pixel lies in the target
    float top{};
    float target_width{}; ///< the target's size, which the battlefield's copy shares
    float target_height{};
    /// Where sight changes, in the part's pixels: lines this far apart,
    /// one of them through grid_x and grid_y. Light over ground that is not
    /// seen whole is laid out between them.
    float grid_pixels{};
    float grid_x{};
    float grid_y{};
};

/// Which of the ground an effect reaches may show it.
struct Sight {
    const void* context{};
    /// Says whether all the ground under a rectangle of the part's pixels is
    /// seen, out to where unseen ground beside it would dim it; null for
    /// ground all seen.
    bool (*open)(const void* context, float left, float top, float right, float bottom){};
    /// Gives the share of an effect the ground under a point lets through,
    /// in [0,1]; null only where open is.
    float (*share)(const void* context, float x, float y){};
};

/// The heat's displacements, kept between frames for their memory.
struct Scratch {
    std::vector<float> moves{}; ///< pixels a node's sample moves, row after row of nodes
    std::vector<uint32_t> first{};
    std::vector<uint32_t> last{}; ///< one past each row's last node moved
};

/// The most heat moves a sample where sources overlap, in pixels: as far as
/// one source at its greatest strength does.
inline constexpr float most_moved = 2 * renderer_effects::max_displacement;

/// Lays out the effects compose() would draw: the same sources, switches,
/// energies, reach and ripple.
///
/// A pixel several sources heat takes one sample moved by their sum, where
/// compose() adds each one's own difference.
///
/// @param sources the projected sources, as compose() takes them, in the part's pixels
/// @param settings compose()'s switches
/// @param simulation_seconds compose()'s clock
/// @param view the part of the target drawn over
/// @param sight which ground shows the effects
/// @param[in,out] scratch the heat's memory
/// @param[out] mesh the triangles; empty where nothing is drawn
void lay_out(
    std::span<const renderer_effects::Source> sources,
    renderer_effects::Settings settings,
    double simulation_seconds,
    const View& view,
    const Sight& sight,
    Scratch& scratch,
    full_effects::CardMesh& mesh
);

} // namespace oa::app::renderer_effects_mesh

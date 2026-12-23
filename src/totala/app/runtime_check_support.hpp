// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// What several of the game's self-checks need and none of them owns: places on
// the map to set a scene in, the models of a frame drawn alone, and pictures
// written for a report. The steps that work the running game itself (its tier,
// window, captures and units) are Runtime's own, beside these in
// runtime_check_support.cpp.

#include "oa/core/world.h"
#include "oa/ui/frontend_renderer.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace oa::app {

struct MatchModels;

namespace check_support {

/// A map cell in the middle of open water.
struct OpenWaterSite {
    int32_t depth{}; ///< the least depth of the cells around it, in map heights
    int32_t x{};     ///< the cell's column
    int32_t z{};     ///< the cell's row
};

/// Finds the cells with deep water and no feature on every cell around them.
///
/// @param world the match's world
/// @param margin_x cells left out at the map's left and right edges
/// @param margin_z cells left out at its top and bottom edges
/// @param cells_around cells looked at each way from the middle one
/// @param least_depth the least depth of the sea bed below the sea
/// @return the sites, the deepest first, those of one depth in map order
[[nodiscard]] std::vector<OpenWaterSite> open_water_sites(
    const World& world,
    int32_t margin_x,
    int32_t margin_z,
    int32_t cells_around,
    int32_t least_depth
);

/// Returns a colour no entry of the models' palette has, whose nearest entry a
/// shadow darkens to another, so that a shadow drawn over it shows.
///
/// @param models the match's models, whose display is set
/// @return the colour's red, green and blue
[[nodiscard]] std::array<uint8_t, 3> colour_outside_palette(const MatchModels& models);

/// Draws the models of the last frame's list alone, as the Software bands draw
/// them at zoom 1, over one colour: units, 3D features, projectiles, debris
/// and fragments.
///
/// @param[in,out] models the match's models; only their drawing buffers change
/// @param palette the match's palette, 4 bytes a colour
/// @param width the battlefield's columns
/// @param height its rows
/// @param key the colour of the pixels no model draws
/// @param shadows false leaves the models' shadows out
/// @return the picture
[[nodiscard]] ui::frontend_renderer::Surface draw_models_alone(
    MatchModels& models,
    const PaletteBytes& palette,
    uint32_t width,
    uint32_t height,
    const std::array<uint8_t, 3>& key,
    bool shadows
);

/// Writes a frame as a PNG file. Throws std::runtime_error when it cannot.
///
/// @param path the file
/// @param frame the frame
void write_png(const std::filesystem::path& path, const ui::frontend_renderer::Surface& frame);

} // namespace check_support
} // namespace oa::app

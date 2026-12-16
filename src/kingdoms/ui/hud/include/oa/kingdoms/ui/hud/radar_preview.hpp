// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/hud/radar_setup.hpp"

#include <memory>

namespace oa::kingdoms::ui::hud {

/// Captures the compact battle map for the saved game chooser.
/// @param game camera and map extents for refitting the panel
/// @param[in,out] radar restored to its current mode after the capture
/// @param layout operations for switching between panel sizes
/// @param display live surface and pixel storage
/// @param terrain software ramp of the current kingdom
/// @param effects software ramp for unit and shot markers
/// @param[out] width compact surface width, including the border
/// @param[out] height compact surface height
/// @return consecutive little-endian opaque 1-5-5-5 samples
[[nodiscard]] std::unique_ptr<uint8_t[]> render_load_effect_palette(
    const KingdomsGame& game,
    Radar& radar,
    const RadarLayout& layout,
    const RadarDisplay& display,
    const present::palette::Ramp& terrain,
    const present::palette::Ramp& effects,
    uint32_t& width,
    uint32_t& height
);

} // namespace oa::kingdoms::ui::hud

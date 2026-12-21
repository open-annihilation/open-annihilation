// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The scale under the selected territory's labels: how near each side is to
// taking the territory, as two flames that meet.
#pragma once

#include "oa/boneyards/kingdoms_crusades.hpp"

#include <cstdint>

namespace oa::boneyards::kingdoms_ui_screens_by_meta {

/// Columns and rows of the scale.
inline constexpr int32_t kScaleWidth = 156;
inline constexpr int32_t kScaleHeight = 13;

/// The scale of one territory.
struct CaptureScale {
    kingdoms_crusades::ColourPicture flame{}; ///< the flames, which feed on themselves
    kingdoms_crusades::ColourPicture shown{}; ///< the frame, and the flames under their mask
};

/// Makes a territory's scale: its frame, and each side's part in that side's colour.
///
/// @param territory the territory, with the activity last heard of it
/// @param width columns of the scale
/// @param height rows of the scale
[[nodiscard]] CaptureScale
scale_picture(const kingdoms_crusades::Territory& territory, int32_t width, int32_t height);

/// Draws one number of a random sequence, from 0 to 0x7fff.
using DrawNumber = int32_t (*)(void* user);

/// Burns a scale's flames for one tick.
///
/// Each pixel becomes a mean of itself and its four neighbours, weighted at
/// random, so the flames flicker. Where the two sides meet the border stays black
/// between a line of each side's colour.
///
/// @param[in,out] scale the scale
/// @param territory the territory it was made for
/// @param mask the picture laid over the flames, of the scale's size; empty for none
/// @param draw gives the random numbers, eight for a pixel
/// @param user passed to `draw`
void burn_scale(
    CaptureScale& scale,
    const kingdoms_crusades::Territory& territory,
    const kingdoms_crusades::IndexedPicture& mask,
    DrawNumber draw,
    void* user
);

} // namespace oa::boneyards::kingdoms_ui_screens_by_meta

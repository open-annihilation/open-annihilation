// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The fixture's own rasteriser: a frame's draws on 32-bit pixels.
#pragma once

#include "oa/present/drawing/copy.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"

#include <cstdint>

namespace oa::fixture_game {

/// A picture of opaque red, green and blue words.
using Picture = oa::present::drawing::Plane<uint32_t>;

/// Reads a palette entry as a word of a Picture.
///
/// @param colours the tables
/// @param index the entry
/// @return the word, opaque
[[nodiscard]] uint32_t word_of(const oa::present::ColourTables& colours, uint8_t index) noexcept;

/// Draws the unturned view of a frame: the ground, the models and lines at
/// the map's own scale, then fitted to the picture by its nearest pixels,
/// then the particles. A kind of draw the fixture never plans throws
/// std::logic_error.
///
/// @param frame the draws
/// @param rules the game's rules, whose terrain is the ground
/// @param[in,out] target the picture, of the frame's size
void fixture_replay_frame(
    const oa::present::scene::Frame& frame,
    const oa::present::GameRenderProfile& rules,
    Picture target
);

} // namespace oa::fixture_game

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What one game hands the shared radar compositor
// (oa/present/drawing/radar.hpp): its map picture and the palette indices
// drawn with it. The compositor asks for the picture, fits it to the panel
// and hands both to the game's own scaling step; it applies sight and plots
// contacts. Contact marks are the game's sprites, drawn by its draw step.
#pragma once

#include <cstdint>
#include <span>

namespace oa::present::scene {

/// The map's picture as palette indices, row by row. It stays valid until
/// the source is next asked.
struct MinimapPicture {
    std::span<const uint8_t> indices{}; ///< empty: the game has no picture at this size
    int32_t width{};                    ///< columns of the picture
    int32_t height{};                   ///< rows of the picture
    int32_t stride{};                   ///< bytes from one row to the next
};

/// One game's minimap picture and radar colours.
struct MinimapSource {
    void* context{}; ///< handed to `picture`

    /// Gives the map's picture for a panel of this size. Required. It may be
    /// larger or smaller than the panel: the game's scaling step takes it to
    /// the size the compositor fits.
    ///
    /// @param context MinimapSource::context
    /// @param width columns of the panel
    /// @param height rows of the panel
    /// @return the picture, or an empty one where the game has none
    MinimapPicture (*picture)(void* context, int32_t width, int32_t height){};

    uint8_t unexplored{}; ///< palette index of ground never seen
    /// Palette index of a pixel with nothing on it. Read by a game that keeps
    /// its contacts on a picture of their own, or fills round the fitted map;
    /// a game that composes over the mapped picture leaves it alone.
    uint8_t empty{};
    uint8_t shot{}; ///< palette index of a shot's dot
};

} // namespace oa::present::scene

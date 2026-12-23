// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What was mixed on each pixel of a replayed frame. The game's device mixes
// 5-bit channels and the card 8-bit ones, so how far their pictures may lie
// apart follows the mixes a pixel took since it was last covered.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace oa::kingdoms::present::scene {

/// The mixes on each pixel of a frame, filled by replay_draws and
/// replay_quads for a comparison of renderers.
struct BlendMap {
    /// One pixel, since something last covered it whole.
    struct Pixel {
        uint8_t half{};     ///< draws mixed half and half
        uint8_t weighted{}; ///< draws mixed by a strength of their own
        bool mesh{};        ///< what covered it, or was mixed over it, is a model's
        bool line{};        ///< a line covered it
        /// A tile of the shroud that fades from corner to corner lies on it.
        bool faded_tile{};
        /// It is the first of a pair the device shades together under such a
        /// tile, which costs its red the lowest bit.
        bool pair_first{};
    };

    int32_t width{};
    int32_t height{};
    std::vector<Pixel> pixels{}; ///< row by row

    /// Makes a map with nothing mixed.
    ///
    /// @param across the frame's width in pixels
    /// @param down the frame's height in pixels
    BlendMap(int32_t across, int32_t down)
        : width(across), height(down),
          pixels(static_cast<std::size_t>(across) * static_cast<std::size_t>(down)) {}
};

} // namespace oa::kingdoms::present::scene

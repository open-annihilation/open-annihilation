// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The card's picture of a battle with the packed frame over it, drawn by
// whatever shows a battle: the window, or a run that draws a player's frames
// with no window.
#pragma once

#include "oa/app/shell/scaled_world.hpp"

#include <SDL3/SDL_render.h>

#include <cstdint>
#include <vector>

namespace oa::kingdoms::present::surface {
class Frame;
} // namespace oa::kingdoms::present::surface

namespace oa::kingdoms::app {

struct BattleShown;

/// What the two layers are drawn with.
/// The packed frame as the card holds it between frames. Only the rows that
/// changed since the last one are sent again.
struct OverCard {
    oa::app::TiledTexture texture{};
    std::vector<uint16_t> sent{}; ///< the samples the texture was filled from
    int32_t card_width{};         ///< the battlefield's size in them
    int32_t card_height{};

    /// Gives up the texture, and what it held.
    void reset() {
        texture.reset();
        sent.clear();
    }
};

struct CardLayers {
    SDL_Renderer* renderer{};
    SDL_Texture* picture{};   ///< the battle's picture, the card's own
    OverCard* over{};         ///< the packed frame, kept between frames
    uint32_t texture_limit{}; ///< the largest texture edge; 0 for no limit
};

/// Fills a part of a texture the frame's size from the frame, through the
/// shell's frame conversion. A 5-6-5 texture takes the game's own 5-6-5
/// words; any other takes each channel widened.
///
/// @param frame the frame
/// @param format the texture's pixels
/// @param part the part's rectangle in the texture, inside the frame
/// @param[out] pixels the part's first row
/// @param pitch bytes from one row of `pixels` to the next
void fill_frame_part(
    const present::surface::Frame& frame,
    SDL_PixelFormat format,
    const SDL_Rect& part,
    uint8_t* pixels,
    int pitch
);

/// Draws the card's picture and the packed frame over it. Throws
/// oa::app::PresentError when a call fails.
///
/// @param layers the renderer and the two layers
/// @param frame the packed frame
/// @param battle the battlefield in it
/// @param scale_mode how both are scaled to what shows them
void draw_over_card(
    const CardLayers& layers,
    const present::surface::Frame& frame,
    const BattleShown& battle,
    SDL_ScaleMode scale_mode
);

} // namespace oa::kingdoms::app

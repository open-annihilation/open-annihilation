// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How a battle the graphics card drew (oa/app/battle_card.hpp) shows in
// Kingdoms' frame: through the frame's samples of 0, under what the panels
// blend over it.
#pragma once

#include "oa/app/battle_card.hpp"
#include "oa/app/shell/past_edge.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace oa::ui::engine_settings {
enum class Renderer : uint8_t;
} // namespace oa::ui::engine_settings

namespace oa::kingdoms::app {

using oa::app::BattleCard;
using oa::app::CardCounts;
using oa::app::CardMemory;
using oa::app::CardPort;
using oa::app::CardResult;
using oa::app::CardStop;
using oa::app::CardView;
using oa::app::offscreen_port;
using oa::app::report_card;
using oa::app::through_texture;
using oa::app::windowless_texture_name;

/// A translucent colour over a rectangle of the card's picture. It shows where
/// the picture does: through the frame's samples of 0.
struct CardShade {
    int32_t x{};                     ///< the left edge, in the frame's pixels
    int32_t y{};                     ///< the top edge
    int32_t width{};                 ///< pixels across
    int32_t height{};                ///< pixels down
    std::array<uint8_t, 3> colour{}; ///< red, green and blue
    uint8_t opacity{};               ///< 0 leaves the picture, 255 hides it
};

/// A picture mixed in equal parts with the card's. The frame's samples are 0
/// there, and one drawn later hides both.
struct CardFade {
    int32_t x{};                     ///< the left edge, in the frame's pixels
    int32_t y{};                     ///< the top edge
    int32_t width{};                 ///< pixels across
    int32_t height{};                ///< pixels down
    std::vector<uint16_t> samples{}; ///< `width` in a row; 0 leaves the card's picture
};

/// How the battle in a frame was drawn.
struct BattleShown {
    oa::ui::engine_settings::Renderer drawn{}; ///< the renderer that drew it
    /// The battlefield's size in the frame, from its top left corner, where
    /// the card's picture shows through every sample of 0; zero by zero when
    /// the frame holds the whole battle.
    int32_t card_width{};
    int32_t card_height{};
    /// Black pixels past the map, in battlefield pixels. Zero leaves the card
    /// where it was drawn. A live window clears that rectangle, clips to it,
    /// and draws the card's picture moved by this margin.
    oa::app::PastEdgeMargin past{};
    bool dimmed{}; ///< the card's picture shows at half its light, behind a dialog
    /// What the panels blend over the card's picture, in the order they drew it.
    std::vector<CardShade> shades{};
    /// The panels' pictures that show it at half strength, over the shades.
    std::vector<CardFade> fades{};
};

} // namespace oa::kingdoms::app

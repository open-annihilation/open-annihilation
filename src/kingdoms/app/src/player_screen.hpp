// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a player's window does with each frame of a battle, done with no window:
// SDL's renderer on the graphics device draws the frame into a picture of its
// own size. The frame bench measures a player's frames with it.
#pragma once

#include "match_card.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace oa::kingdoms::present::surface {
class Frame;
} // namespace oa::kingdoms::present::surface

namespace oa::kingdoms::app {

/// The screen of a run that shows nothing.
class PlayerScreen {
  public:

    PlayerScreen() = default;
    PlayerScreen(const PlayerScreen&) = delete;
    PlayerScreen& operator=(const PlayerScreen&) = delete;
    virtual ~PlayerScreen() = default;

    /// Returns the card of the screen's renderer, as Window::card does. It
    /// must not outlive the screen.
    [[nodiscard]] virtual CardPort card() = 0;

    /// Draws one frame as the window does and hands it to the device.
    ///
    /// @param frame the packed frame
    /// @param battle how the battle in it was drawn
    virtual void present(const present::surface::Frame& frame, const BattleShown& battle) = 0;

    /// Waits until the device has drawn every frame it was handed.
    virtual void finish() = 0;

    /// Reads the last frame back and folds its pixels into a number.
    ///
    /// @return the number, the same for the same picture
    [[nodiscard]] virtual uint64_t digest() = 0;
};

/// Opens a screen on the machine's graphics device.
///
/// @param[out] error why there is none
/// @return the screen; null on a machine or a video driver without a device
[[nodiscard]] std::unique_ptr<PlayerScreen> open_player_screen(std::string& error);

} // namespace oa::kingdoms::app

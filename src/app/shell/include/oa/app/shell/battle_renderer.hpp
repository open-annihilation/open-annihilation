// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The renderer a game's start draws its battle with, as the command line and
// the stored settings chose it. A game that opens its own window reads it
// before each battle frame, since Settings may change it during a match.
#pragma once

#include "oa/app/shell/live_picture.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace oa::ui::engine_settings {
enum class Renderer : uint8_t;
} // namespace oa::ui::engine_settings

namespace oa::app {

/// A fixed number of battle pictures measured through the live renderer.
struct BattleBench {
    std::string label{};
    uint32_t warmup_ticks{};
    uint32_t warmup_frames{};
    uint32_t frames{};
    double yaw{}, pitch{}, zoom{}, turn_rate{}; ///< degrees, scale and degrees per second
    /// Starts or clears the shared scene timers.
    void (*reset)(bool on){};
    /// Returns the stage lines including the desktop walk and the live draw, in nanoseconds.
    std::string (*report)(uint32_t frames, uint64_t walk, uint64_t live){};
};

/// What the shell asks of the renderer that draws a battle.
struct BattleRendererChoice {
    /// The renderer asked for; empty draws with the game's own default.
    std::optional<oa::ui::engine_settings::Renderer> renderer{};
    /// The command line named the renderer, so a record of an earlier
    /// failure does not keep it away.
    bool named{};
    /// Compare each renderer's picture with Software's (--check-renderer-ladder).
    bool check_ladder{};
    /// Let the card draw the battle fail once in play, as a driver would
    /// (--fail-full-3d-check).
    bool fail_card{};
    /// Take SDL's software renderer for a card that can draw the battle.
    bool force_capable{};
    /// Turn the battle's view for the picture of a check that moves no camera
    /// (--check-live-renderer).
    bool check_turned{};
    /// Draws the battle's turned view; a null table refuses the turn.
    LivePictureHooks live{};
    /// Present only for a measured run of a scripted battle.
    std::optional<BattleBench> bench{};
};

} // namespace oa::app

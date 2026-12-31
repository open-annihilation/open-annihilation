// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a battle keeps for ui.camera-sharing and ui.resource-panel.
#pragma once

#include "oa/kingdoms/core/game.h"

#include <array>
#include <cstdint>
#include <optional>

namespace oa::kingdoms::app {

/// A camera's centre on the map, in map pixels.
struct SharedCamera {
    uint16_t x{};
    uint16_t y{};

    bool operator==(const SharedCamera&) const = default;
};

/// The cameras the players of one battle show each other.
struct SharedCameras {
    bool withheld{};                    ///< the player typed .sharemappos to stop
    std::optional<SharedCamera> sent{}; ///< the last camera told, while it is shared
    uint32_t frames_since{};            ///< frames drawn since then
    /// Where each seat last said it looks.
    std::array<std::optional<SharedCamera>, OA_KINGDOMS_PLAYER_COUNT> seats{};
};

/// A seat's mana as the resource panel shows it.
struct SharedMana {
    float level{};  ///< mana stored
    float cap{};    ///< the most it can store
    float income{}; ///< mana made a second
};

/// The mana the machines of one battle tell each other.
struct SharedManaFigures {
    uint32_t frames_since{}; ///< frames drawn since the last were told
    /// What each seat of another machine last had.
    std::array<std::optional<SharedMana>, OA_KINGDOMS_PLAYER_COUNT> seats{};
    /// Seats the panel listed in the last frame, one bit each.
    uint32_t listed{};
};

} // namespace oa::kingdoms::app

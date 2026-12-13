// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The frame layer, with this game's player records as the id table.

#include "oa/netgame/transport/frame.hpp"

#include "oa/core/player.h"

#include <cstddef>

namespace oa::netgame {

/// The ten player records, read at each record's player id.
///
/// @param players The game's player table, or null.
/// @return An empty view when players is null.
[[nodiscard]] inline PlayerIdView player_ids_of(const Player* players) noexcept {
    if (players == nullptr)
        return {};
    return PlayerIdView{
        reinterpret_cast<const uint8_t*>(players),
        OA_PLAYER_COUNT,
        sizeof(Player),
        offsetof(Player, player_id),
    };
}

} // namespace oa::netgame

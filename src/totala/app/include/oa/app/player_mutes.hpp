// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutes of ui.player-mute for each player slot of a match.
#pragma once

#include "oa/core/player.h"
#include "oa/ui/player_mutes.hpp"

#include <array>
#include <cstdint>

namespace oa::app::player_mutes {

using oa::ui::player_mutes::mute_all;
using oa::ui::player_mutes::mute_chat;
using oa::ui::player_mutes::mute_drawings;
using oa::ui::player_mutes::mute_pings;
using oa::ui::player_mutes::run_mute_line;

/// Each player slot's mutes, as mute_ bits.
using Mutes = std::array<uint8_t, OA_PLAYER_COUNT>;

} // namespace oa::app::player_mutes

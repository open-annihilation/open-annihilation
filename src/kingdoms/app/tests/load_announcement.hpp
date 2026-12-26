// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The loaded announcement and start assignments of a room that has no match of its own.
#pragma once

#include "lan.hpp"
#include "oa/kingdoms/netgame/records.hpp"

#include <cstdint>

namespace oa::kingdoms::app::tests {

/// Sends what a machine announces once its mission is loaded.
///
/// @param owner the machine's room
/// @return nonzero once every player has loaded and has its start
inline uint32_t send_loaded(void* owner) {
    auto& room = *static_cast<LanRoom*>(owner);
    uint32_t seed = 1;
    const netgame::records::RosterHooks hooks{
        .context = owner,
        .player_info = [](void* context, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return LoadProbe::info(*static_cast<LanRoom*>(context), static_cast<uint8_t>(ref - 1));
        }
    };
    return netgame::records::net_send_loaded_and_roster(
        LoadProbe::delivery(room), LoadProbe::roster(room), seed, hooks
    );
}

} // namespace oa::kingdoms::app::tests

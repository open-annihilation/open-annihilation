// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Construction of an empty seat and the player data it owns.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/netgame/transport/condenser.hpp"
#include "oa/kingdoms/netgame/transport/receive.hpp"

#include <bit>
#include <cstdint>
#include <cstring>

namespace oa::kingdoms::app {

/// Clears a seat's membership and sight grid and sets up its player data.
///
/// @param[in,out] seat one of the ten seats or the missing-player record
/// @param[out] info fresh player data from this match's store
/// @param reference the store's reference to info
/// @return the prepared seat
inline KingdomsPlayer&
prepare_seat(KingdomsPlayer& seat, KingdomsPlayerInfo& info, oa_ref32 reference) noexcept {
    constexpr char join_label[] = "4.0BB";
    static_assert(sizeof join_label == sizeof info.stored_text);

    seat.occupied = 0;
    seat.squads = 0;
    seat.los_pitch = 0;
    seat.los_rows = 0;
    seat.los_size = 0;
    seat.los_bytes = 0;
    seat.status = 0;
    seat.index = OA_KINGDOMS_PLAYER_COUNT;
    seat.player_info = reference;

    info = {};
    info.stored_mark = netgame::transport::net_player_data_size();
    info.version = static_cast<uint16_t>(netgame::transport::net_join_version_word());
    std::memcpy(info.stored_text, join_label, sizeof join_label);
    return seat;
}

/// Applies the solo room's unit set when the local seat is created.
/// @param[in,out] info the local player's settings
/// @param rules choices kept by the room across restarts
inline void
set_solo_balance(KingdomsPlayerInfo& info, const KingdomsMatchSettings& rules) noexcept {
    if (rules.crusades_balance)
        info.flags_hi |= OA_KINGDOMS_INFO_HI_CRUSADES;
    else
        info.flags_hi &= static_cast<uint8_t>(~OA_KINGDOMS_INFO_HI_CRUSADES);
}

/// A remote controller retains the role announced by its owner.
///
/// @tparam InfoFor resolves the seat's player data in this match
/// @param context match that owns the seat
/// @param[in,out] player seat receiving the new status
/// @param controller controller number from the roster or saved game
template <KingdomsPlayerInfo* (*InfoFor)(void*, oa_ref32)>
void set_status(void* context, KingdomsPlayer& player, int32_t controller) {
    constexpr int32_t remote_controller = 3;
    player.status = static_cast<uint8_t>(controller);
    if (controller != remote_controller) {
        auto& info = *InfoFor(context, player.player_info);
        auto setup = std::bit_cast<KingdomsNetPlayerSetup>(info);
        setup.role = player.status;
        info = std::bit_cast<KingdomsPlayerInfo>(setup);
    }
}

} // namespace oa::kingdoms::app

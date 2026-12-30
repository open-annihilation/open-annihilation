// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle room colour ownership and requests.
#include "oa/kingdoms/netgame/lobby/seats.hpp"

#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/sim/core/seats.hpp"
#include "oa/netgame/match_records/seats.hpp"

#include <algorithm>

namespace oa::kingdoms::netgame::lobby {
namespace shared = oa::netgame::match_records;

uint8_t net_allocate_colour(
    const ColourOwners& owners, const KingdomsPlayer& seat, int32_t preferred
) noexcept {
    return static_cast<uint8_t>(shared::choose_colour(
        static_cast<uint32_t>(preferred),
        OA_KINGDOMS_PLAYER_COUNT,
        shared::FullPalette::first_choice,
        [&](uint32_t colour) {
            return owners[colour] == colour_free_mark || owners[colour] == seat.index;
        }
    ));
}

void net_release_player_colour(ColourOwners& owners, const KingdomsPlayer& seat) noexcept {
    std::ranges::replace(owners, seat.index, colour_free_mark);
}

void net_resolve_player_colour(
    ColourOwners& owners,
    records::Session& match,
    records::RecordSession& delivery,
    KingdomsPlayer& seat,
    int32_t preferred
) {
    if (!match.info[match.game.local_seat].host) {
        records::StatusSession status{delivery, match.info.first<OA_KINGDOMS_PLAYER_COUNT>()};
        records::net_send_colour_request(
            status, seat.directplay_id, static_cast<uint8_t>(preferred)
        );
        return;
    }
    const auto colour = net_allocate_colour(owners, seat, preferred);
    net_release_player_colour(owners, seat);
    owners[colour] = seat.index;
    if (shared::simulated_here<KingdomsPlayer, sim::core::seats::SeatAccess>(
            seat, sim::core::seats::seat_rules
        )) {
        match.info[&seat - match.game.players].colour = colour;
        records::net_send_player_setup(match);
    } else {
        records::net_send_colour(delivery, &seat, colour);
    }
}

} // namespace oa::kingdoms::netgame::lobby

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/player_slots.hpp"

namespace oa::netgame {
namespace {

uint8_t slot_or_none(std::size_t slot, std::size_t count) noexcept {
    return slot >= count ? no_player_slot : static_cast<uint8_t>(slot);
}

} // namespace

uint32_t player_slot_id(const Game& game, uint8_t slot) noexcept {
    const auto seats = player_seat_span(game);
    return match_records::seat_id<Player, PlayerSeatAccess>(seats, slot, totala_seat_rules());
}

uint8_t player_slot_of(const Game& game, uint32_t player_id) noexcept {
    const auto seats = player_seat_span(game);
    const auto slot = match_records::seat_index_of<Player, PlayerSeatAccess>(
        seats, player_id, totala_seat_rules()
    );
    return slot_or_none(slot, seats.size());
}

const Player* player_of_id(const Game& game, uint32_t player_id) noexcept {
    const auto seats = player_seat_span(game);
    return match_records::seat_of_id<const Player, PlayerSeatAccess>(
        seats, player_id, totala_seat_rules()
    );
}

Player* player_of_id(Game& game, uint32_t player_id) noexcept {
    auto seats = player_seat_span(game);
    return match_records::seat_of_id<Player, PlayerSeatAccess>(
        seats, player_id, totala_seat_rules()
    );
}

uint32_t first_local_player_id(const Game& game) noexcept {
    return match_records::first_id_with_status<Player, PlayerSeatAccess>(
        player_seat_span(game), OA_PLAYER_STATUS_LOCAL, totala_seat_rules()
    );
}

uint8_t free_player_slot(const Game& game) noexcept {
    const auto seats = player_seat_span(game);
    const auto slot =
        match_records::free_seat_index<Player, PlayerSeatAccess>(seats, totala_seat_rules());
    return slot_or_none(slot, seats.size());
}

} // namespace oa::netgame

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A seat that is not the computer player does not pump its squad countdown.
#include "oa/kingdoms/sim/ai/knowledge.hpp"

#include "oa/test/check.hpp"

#include <memory>

namespace {

oa::kingdoms::KingdomsPlayer* seat_at(void* context, oa::kingdoms::oa_ref32) {
    return static_cast<oa::kingdoms::KingdomsPlayer*>(context);
}

} // namespace

int main() {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    auto& player = game->players[0];
    player.occupied = 1;
    player.status = 1;
    player.units_live = 1;
    player.index = 0;

    oa::kingdoms::sim::orders::BuildSquadTable roster{};
    roster.order_countdown = 5;
    oa::kingdoms::sim::ai::knowledge::SeatHooks hooks{};
    hooks.units_per_player = -30;
    hooks.enabled = 1;
    hooks.orders.sites.links.context = &player;
    hooks.orders.sites.links.seat_at = seat_at;
    oa::kingdoms::sim::map::UnitWindow window{};
    uint32_t random_state = 1;
    oa::kingdoms::sim::ai::knowledge::sim_step_ai_seat(roster, *game, window, random_state, hooks);
    OA_CHECK(roster.order_countdown == 5);
    OA_CHECK(player.units_live == 1);
    OA_CHECK(roster.opening_done == 0);
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Compiled as C++20. Both games' core headers are included together. Kingdoms
// records live in namespace oa::kingdoms and keep their prefixed tags.
#include "oa/base/layout/types.h"
#include "oa/core/cob.h"
#include "oa/core/feature_def.h"
#include "oa/core/game_state.h"
#include "oa/core/map_plot.h"
#include "oa/core/move_class.h"
#include "oa/core/player.h"
#include "oa/core/player_setup.h"
#include "oa/core/projectile.h"
#include "oa/core/side.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/weapon_def.h"
#include "oa/core/world.h"
#include "oa/kingdoms/core/net.hpp"

#include <cstdio>
#include <cstring>
#include <type_traits>

static_assert(!std::is_same_v<oa::Game, oa::kingdoms::KingdomsGame>);
static_assert(!std::is_same_v<oa::Player, oa::kingdoms::KingdomsPlayer>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsNetSession>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsSendQueue>);
static_assert(std::is_trivially_copyable_v<oa::kingdoms::KingdomsNetPacket>);
static_assert(std::is_trivially_copyable_v<oa::kingdoms::KingdomsUnitList>);
static_assert(sizeof(oa::kingdoms::KingdomsNetSession) == 0x58c);
static_assert(sizeof(oa::kingdoms::KingdomsSendQueue) == 0xb53c);
static_assert(sizeof(oa::kingdoms::KingdomsNetChannel) == 0x1044);
static_assert(sizeof(oa::kingdoms::KingdomsFrameReceiver) == 0x23c);
static_assert(sizeof(oa::kingdoms::KingdomsRecordRing) == 0x180c);
static_assert(
    sizeof(oa::kingdoms::KingdomsNetPlayerSetup) == sizeof(oa::kingdoms::KingdomsPlayerInfo)
);
static_assert(offsetof(oa::kingdoms::KingdomsNetSession, receive_from) == 0x554);
static_assert(offsetof(oa::kingdoms::KingdomsSendQueue, receiver) == 0xb300);
static_assert(offsetof(oa::kingdoms::KingdomsNetPlayerSetup, role) == 0x84);
static_assert(offsetof(oa::kingdoms::KingdomsGame, ping_stamp) == 0x2400);
static_assert(offsetof(oa::kingdoms::KingdomsPlayer, clock_delta) == 0x14);
static_assert(offsetof(oa::Game, local_player_index) == 0x2a42);
static_assert(sizeof(oa::Game) == 0x3924d);

int main() {
    oa::kingdoms::KingdomsNetSession session{};
    oa::Game game{};
    int failures = 0;

    session.receive_to = 0x04030201;
    session.max_players = OA_KINGDOMS_NET_MAX_PLAYERS;
    const auto* raw = reinterpret_cast<const unsigned char*>(&session);
    if (raw[0x558] != 0x01 || raw[0x57c] != 16) {
        std::fprintf(stderr, "KingdomsNetSession field bytes misplaced\n");
        ++failures;
    }
    game.local_player_index = 6;
    const auto* game_bytes = reinterpret_cast<const unsigned char*>(&game);
    if (game_bytes[0x2a42] != 6) {
        std::fprintf(stderr, "Game.local_player_index misplaced\n");
        ++failures;
    }
    return failures == 0 ? 0 : 1;
}

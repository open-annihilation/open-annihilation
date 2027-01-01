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
#include "oa/kingdoms/core/game.hpp"

#include <cstdio>
#include <cstring>
#include <type_traits>

static_assert(!std::is_same_v<oa::Game, oa::kingdoms::KingdomsGame>);
static_assert(!std::is_same_v<oa::Player, oa::kingdoms::KingdomsPlayer>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsGame>);
static_assert(std::is_trivially_copyable_v<oa::kingdoms::KingdomsPlayer>);
static_assert(sizeof(oa::kingdoms::KingdomsGame) == 0x19f98);
static_assert(sizeof(oa::Game) == 0x3924d);
static_assert(sizeof(oa::Player) == 0x14b);
static_assert(offsetof(oa::kingdoms::KingdomsGame, local_seat) == 0x306e);
static_assert(offsetof(oa::kingdoms::KingdomsGame, wind_y) == 0x19f68);
static_assert(offsetof(oa::kingdoms::KingdomsGame, phase_timer.phase_marks) == 0x19c70);
static_assert(sizeof(oa::kingdoms::KingdomsSide) == 0xe0);
static_assert(offsetof(oa::kingdoms::KingdomsSide, nimbus) == 0xdc);
static_assert(offsetof(oa::kingdoms::KingdomsGame, session) == 0x17668);
static_assert(offsetof(oa::kingdoms::KingdomsGame, sides) == 0x3078);
static_assert(offsetof(oa::kingdoms::KingdomsGame, side_count) == 0x3074);
static_assert(offsetof(oa::kingdoms::KingdomsGame, sound_count) == 0x3e78);
static_assert(offsetof(oa::kingdoms::KingdomsGame, music_track) == 0x14f88);
static_assert(offsetof(oa::kingdoms::KingdomsGame, unit_defs) == 0x175c4);
static_assert(offsetof(oa::kingdoms::KingdomsPlayer, clock_delta) == 0x14);
static_assert(offsetof(oa::kingdoms::KingdomsPlayer, apply_block) == 0xcd);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsSide>);
static_assert(offsetof(oa::Game, local_player_index) == 0x2a42);
static_assert(offsetof(oa::Player, index) == 0x146);

int main() {
    static oa::kingdoms::KingdomsGame match{};
    static oa::Game game{};
    int failures = 0;

    match.local_seat = 4;
    match.wind_y = 0x11223344;
    match.players[1].index = 9;
    const auto* raw = reinterpret_cast<const unsigned char*>(&match);
    if (raw[0x306e] != 4 || raw[0x19f68] != 0x44 || raw[0x2404 + 0x110 + 0xeb] != 9) {
        std::fprintf(stderr, "KingdomsGame field bytes misplaced\n");
        ++failures;
    }
    // A seat counts another as an ally only when both its rows mark it.
    oa::kingdoms::KingdomsPlayer seat{};
    seat.index = 2;
    seat.allied[2] = 1;
    seat.allied[5] = 1;
    if (oa::kingdoms::seat_counts_ally(seat, 5) || !oa::kingdoms::seat_counts_ally(seat, 2)) {
        std::fprintf(stderr, "a one-way alliance counted, or the seat's own did not\n");
        ++failures;
    }
    seat.block_after_allied[5] = 1;
    if (!oa::kingdoms::seat_counts_ally(seat, 5) ||
        oa::kingdoms::seat_counts_ally(seat, OA_KINGDOMS_PLAYER_RECORD_COUNT)) {
        std::fprintf(stderr, "a returned alliance did not count, or a seat past the records did\n");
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

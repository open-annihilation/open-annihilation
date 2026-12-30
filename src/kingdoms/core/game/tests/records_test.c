// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/* Compiled as C11. Both games' core headers are included together. The
 * Kingdoms tags are prefixed, so they do not collide with the other game. */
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
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/game/terrain.h"

#include <stdio.h>
#include <string.h>

static int failures;

static void check_size(const char* name, size_t actual, size_t expected) {
    if (actual != expected) {
        fprintf(stderr, "%s: size %zu, expected %zu\n", name, actual, expected);
        ++failures;
    }
}

static void check_byte(const char* name, const void* base, size_t at, unsigned expected) {
    const unsigned char* bytes = base;
    if (bytes[at] != expected) {
        fprintf(stderr, "%s: byte %zu is %u, expected %u\n", name, at, bytes[at], expected);
        ++failures;
    }
}

int main(void) {
    static KingdomsGame match;
    static Game game;
    static Player player;
    KingdomsMatchSettings settings;
    KingdomsPlayerInfo info;
    KingdomsPlayerPool pool;

    check_size("KingdomsGame", sizeof(KingdomsGame), 0x19f98);
    check_size("KingdomsSide", sizeof(KingdomsSide), 0xe0);
    check_size("KingdomsPlayer", sizeof(KingdomsPlayer), 0x110);
    check_size("KingdomsPlayerInfo", sizeof(KingdomsPlayerInfo), 0x9c);
    check_size("KingdomsPlayerPool", sizeof(KingdomsPlayerPool), 0x190);
    check_size("KingdomsMatchSettings", sizeof(KingdomsMatchSettings), 0x25);
    check_size("KingdomsMessage", sizeof(KingdomsMessage), 0x132);
    check_size("KingdomsPhaseTimer", sizeof(KingdomsPhaseTimer), 0x1f0c);
    check_size("Game", sizeof(Game), 0x3924d);
    check_size("Player", sizeof(Player), 0x14b);

    memset(&match, 0, sizeof match);
    match.local_seat = 4;
    match.send_enable = OA_KINGDOMS_SEND_ENABLE;
    match.loaded_gate = OA_KINGDOMS_LOADED_GATE_BIT;
    match.sim_tick = 0x01020304;
    match.wind_y = 0x11223344;
    match.players[1].index = 9;
    match.players[1].status = 2;
    match.players[1].name[0] = 'Q';
    match.players[OA_KINGDOMS_PLAYER_COUNT].float_object = 0x04030201;
    match.messages[0].seat = 7;
    match.messages[0].tick = 0xaabbccdd;
    match.messages[1].seat = 3;
    match.phase_timer.phase_marks = 1;
    match.loaded_ack[3] = 1;
    match.roster_ack[9] = 1;
    match.ping_stamp = 0x04030201;
    match.side_count = 3;
    match.sides[1].side_index = 4;
    match.units_per_player = 0x0102;
    match.restart = 1;
    match.players[0].send_block = 1;
    match.players[0].allied[10] = 1;
    match.session[0] = 0xab;
    check_byte("local_seat", &match, 0x306e, 4);
    check_byte("send_enable", &match, 0x3070, 0x01);
    check_byte("loaded_gate", &match, 0x175db, 0x04);
    check_byte("sim_tick", &match, 0x19f44, 0x04);
    check_byte("wind_y", &match, 0x19f68, 0x44);
    check_byte("players[1].index", &match, 0x2404 + 0x110 + 0xeb, 9);
    check_byte("players[1].status", &match, 0x2404 + 0x110 + 0xea, 2);
    check_byte("players[1].name", &match, 0x2404 + 0x110 + 0x54, 'Q');
    check_byte("players[10].float_object", &match, 0x2404 + 10 * 0x110 + 0x10c, 0x01);
    check_byte("messages[0].seat", &match, 0x24 + 0x130, 7);
    check_byte("messages[0].tick", &match, 0x24 + 0x12a, 0xdd);
    check_byte("messages[1].seat", &match, 0x24 + 0x132 + 0x130, 3);
    check_byte("phase_marks", &match, 0x19c70, 1);
    check_byte("loaded_ack[3]", &match, 0x2fb8 + 3 * 4, 1);
    check_byte("roster_ack[9]", &match, 0x2fe0 + 9 * 4, 1);
    check_byte("ping_stamp", &match, 0x2400, 0x01);
    check_byte("side_count", &match, 0x3074, 3);
    check_byte("sides[1].side_index", &match, 0x3078 + 0xe0 + 0xbc, 4);
    check_byte("units_per_player", &match, 0x14e7c, 0x02);
    check_byte("restart", &match, 0x19f96, 1);
    check_byte("players[0].send_block", &match, 0x2404 + 0x4d, 1);
    check_byte("players[0].allied[10]", &match, 0x2404 + 0xac + 10, 1);
    check_byte("session", &match, 0x17668, 0xab);

    memset(&settings, 0, sizeof settings);
    settings.favorite_units = 20;
    settings.side = 7;
    check_byte("favorite_units", &settings, 0x21, 20);
    check_byte("side", &settings, 0x4, 7);

    memset(&info, 0, sizeof info);
    info.flags = OA_KINGDOMS_INFO_LINE_OF_SIGHT;
    info.flags_hi = OA_KINGDOMS_INFO_HI_CRUSADES;
    info.colour = 5;
    check_byte("info.flags", &info, 0x9a, 0x04);
    check_byte("info.flags_hi", &info, 0x9b, 0x10);
    check_byte("info.colour", &info, 0x86, 5);

    memset(&pool, 0, sizeof pool);
    pool.cap = 1.0f;
    check_byte("pool.cap", &pool, 0x4, 0x00);
    check_byte("pool.cap high", &pool, 0x7, 0x3f);

    memset(&game, 0, sizeof game);
    game.local_player_index = 6;
    check_byte("Game.local_player_index", &game, 0x2a42, 6);

    memset(&player, 0, sizeof player);
    player.index = 3;
    check_byte("Player.index", &player, 0x146, 3);

    if (OA_KINGDOMS_PLAYER_COUNT != 10 || OA_KINGDOMS_MESSAGE_COUNT != 30 ||
        OA_KINGDOMS_PHASE_SLOT_COUNT != 0x2b || OA_KINGDOMS_SEND_ENABLE != 0x01u ||
        OA_KINGDOMS_PAUSE_BIT != 0x0001u || OA_KINGDOMS_INFO_MAPPING != 0x02u ||
        OA_KINGDOMS_INFO_HI_HOST != 0x02u || OA_KINGDOMS_LINK_LOCAL_LOST != 0x0002u) {
        fprintf(stderr, "Kingdoms record constants\n");
        ++failures;
    }
    return failures == 0 ? 0 : 1;
}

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
#include "oa/kingdoms/core/net.h"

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
    static KingdomsSendQueue queue;
    static Game game;
    KingdomsNetSession session;
    KingdomsNetChannel channel;
    KingdomsNetPacket packet;
    KingdomsUnitList names;
    KingdomsNetPlayerSetup setup;
    KingdomsFrameReceiver receiver;
    KingdomsRecordRing ring;
    KingdomsPlayerFrame frame;
    Player player;

    check_size("KingdomsNetSession", sizeof(KingdomsNetSession), 0x58c);
    check_size("KingdomsNetPlayerSetup", sizeof(KingdomsNetPlayerSetup), 0x9c);
    check_size("KingdomsUnitList", sizeof(KingdomsUnitList), 0xc0);
    check_size("KingdomsSendQueue", sizeof(KingdomsSendQueue), 0xb53c);
    check_size("KingdomsNetChannel", sizeof(KingdomsNetChannel), 0x1044);
    check_size("KingdomsSendBuffer", sizeof(KingdomsSendBuffer), 0x43e);
    check_size("KingdomsNetPacket", sizeof(KingdomsNetPacket), 0x20);
    check_size("KingdomsFrameReceiver", sizeof(KingdomsFrameReceiver), 0x23c);
    check_size("KingdomsPlayerFrame", sizeof(KingdomsPlayerFrame), 0x34);
    check_size("KingdomsRecordQueue", sizeof(KingdomsRecordQueue), 0x1c);
    check_size("KingdomsRecordRing", sizeof(KingdomsRecordRing), 0x180c);
    check_size("Game", sizeof(Game), 0x3924d);
    check_size("Player", sizeof(Player), 0x14b);

    memset(&match, 0, sizeof match);
    memset(&session, 0, sizeof session);
    session.receive_from = 0x04030201;
    session.desc_flags = OA_KINGDOMS_NET_DESC_FLAGS;
    session.session_name[0] = 'N';
    memcpy(match.session, &session, sizeof session);
    check_byte("receive_from", &match, 0x17bbc, 0x01);
    check_byte("desc_flags", &match, 0x17668 + 0x504, 0x04);
    check_byte("session_name", &match, 0x17668, 'N');

    memset(&channel, 0, sizeof channel);
    channel.ring_write = OA_KINGDOMS_NET_NO_ID;
    channel.player_id = 0;
    check_byte("ring_write", &channel, 0x40, 0xff);
    check_byte("player_id", &channel, 0x14, 0x00);

    memset(&packet, 0, sizeof packet);
    packet.sequence = OA_KINGDOMS_NET_NO_ID;
    packet.kind = 3;
    check_byte("sequence", &packet, 0x10, 0xff);
    check_byte("kind", &packet, 0x00, 3);

    memset(&names, 0, sizeof names);
    names.finished[3] = 1;
    names.checksum_ack[9] = 1;
    names.names[1].slot_lead = 0x7e;
    check_byte("finished", &names, 0xa3, 1);
    check_byte("checksum_ack", &names, 0xaa + 9, 1);
    check_byte("slot_lead", &names, 0x10 + 0x00, 0x7e);

    memset(&setup, 0, sizeof setup);
    setup.role = OA_KINGDOMS_NET_ROLE_NAMES;
    setup.colour_index = 4;
    setup.colour = 5;
    setup.host = 1;
    setup.flags = OA_KINGDOMS_INFO_HI_HOST;
    check_byte("role", &setup, 0x84, 1);
    check_byte("colour_index", &setup, 0x85, 4);
    check_byte("colour", &setup, 0x86, 5);
    check_byte("host", &setup, 0x87, 1);
    check_byte("flags", &setup, 0x9b, 0x02);

    memset(&queue, 0, sizeof queue);
    queue.default_rate = OA_KINGDOMS_NET_DEFAULT_RATE;
    queue.channels[1].frame_number = OA_KINGDOMS_NET_NO_FRAME;
    queue.receiver.players[0].peer_id = OA_KINGDOMS_NET_NO_ID;
    check_byte("default_rate", &queue, 0x04, 200);
    check_byte("frame_number", &queue, 0x08 + 0x1044 + 0x10, 0xfe);
    check_byte("peer_id", &queue, 0xb300 + 0x20, 0xff);

    memset(&receiver, 0, sizeof receiver);
    receiver.held_to = 0xffffffffu;
    receiver.length = 0x04030201;
    check_byte("held_to", &receiver, 0x238, 0xff);
    check_byte("length", &receiver, 0x22c, 0x01);

    memset(&ring, 0, sizeof ring);
    ring.write_index = OA_KINGDOMS_NET_NO_ID;
    ring.slots[1].length = 0x04030201;
    check_byte("write_index", &ring, 0x08, 0xff);
    check_byte("slots[1].length", &ring, 0x0c + 0x0c + 0x08, 0x01);

    memset(&frame, 0, sizeof frame);
    frame.queue.from_id = OA_KINGDOMS_NET_NO_ID;
    frame.saved_capacity = OA_KINGDOMS_NET_NO_ID;
    check_byte("from_id", &frame, 0x18 + 0x14, 0xff);
    check_byte("saved_capacity", &frame, 0x10, 0xff);

    memset(&game, 0, sizeof game);
    game.local_player_index = 6;
    check_byte("Game.local_player_index", &game, 0x2a42, 6);

    memset(&player, 0, sizeof player);
    player.index = 3;
    check_byte("Player.index", &player, 0x146, 3);

    if (OA_KINGDOMS_NET_CHANNEL_COUNT != 11 || OA_KINGDOMS_NET_RING_CAP != 0x400 ||
        OA_KINGDOMS_NET_PAYLOAD_BYTES != 0x42a || OA_KINGDOMS_NET_RECORD_CAP != 0x200 ||
        OA_KINGDOMS_NET_DEFAULT_INTERVAL != 6 || OA_KINGDOMS_NET_DEFAULT_REUSE_TICKS != 120 ||
        OA_KINGDOMS_NET_MAX_PLAYERS != 16 || OA_KINGDOMS_NET_ENUM_TIMEOUT_MS != 1500 ||
        OA_KINGDOMS_NET_CLOCK_SCALE != 1000 || OA_KINGDOMS_NET_PING_STEP != 60 ||
        OA_KINGDOMS_NET_SETUP_REJECT != 3 || OA_KINGDOMS_PLAYER_COUNT != 10) {
        fprintf(stderr, "Kingdoms network constants\n");
        ++failures;
    }
    return failures == 0 ? 0 : 1;
}

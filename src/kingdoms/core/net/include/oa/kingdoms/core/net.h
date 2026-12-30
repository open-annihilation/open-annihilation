// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/* Kingdoms network records: the session embedded in the match, the block a
 * seat's player info points at, the unit-name exchange, and the send queue
 * with its channels, packets and receive side.
 *
 * Every record is packed. Each record's size and each field's offset are
 * pinned. The header compiles as C11 and as C++20. In C++ the types live in
 * namespace oa::kingdoms, beside the match records. The struct tags carry a
 * Kingdoms prefix, so one program can include both games' records. Fields
 * hold the stored little-endian values. A reference to another record is a
 * 32-bit slot. A block between named fields is bytes the engine carries
 * with the record.
 *
 * The session slice and the seat are KingdomsGame and KingdomsPlayer. This
 * header pins the network fields of those records and does not declare them
 * again. KingdomsGame.session is the byte block KingdomsNetSession lays out;
 * the two are the same size.
 */
#ifndef OA_KINGDOMS_CORE_NET_H
#define OA_KINGDOMS_CORE_NET_H

#include "oa/kingdoms/core/game.h"

/* Sends per second stored on a new send queue. Each channel turns it into
 * interval ticks. */
#define OA_KINGDOMS_NET_DEFAULT_RATE 200

/* interval_ticks is (rate * this + OA_KINGDOMS_NET_RATE_ROUND) / 1000.
 * The default rate stores OA_KINGDOMS_NET_DEFAULT_INTERVAL. */
#define OA_KINGDOMS_NET_RATE_NUMERATOR 30
#define OA_KINGDOMS_NET_RATE_ROUND 999
#define OA_KINGDOMS_NET_DEFAULT_INTERVAL 6

/* A packet may be reused while it is younger than this window, in
 * milliseconds. The stored reuse_ticks uses the same quotient as the
 * interval. The default window stores OA_KINGDOMS_NET_DEFAULT_REUSE_TICKS. */
#define OA_KINGDOMS_NET_REUSE_MS_MIN 4000
#define OA_KINGDOMS_NET_REUSE_MS_MAX 60000
#define OA_KINGDOMS_NET_DEFAULT_REUSE_TICKS 120

/* Channels on the send queue. Not one per seat. */
#define OA_KINGDOMS_NET_CHANNEL_COUNT 11

/* Datagrams one channel can hold waiting to send. The first push lands in
 * slot 0. */
#define OA_KINGDOMS_NET_RING_CAP 0x400

/* Bytes of payload in one send buffer, and the size of a fresh receive
 * buffer. A copy that would pass this is refused. */
#define OA_KINGDOMS_NET_PAYLOAD_BYTES 0x42a

/* Packets in a channel's first pool, and the count past which growth stops
 * and a packet is reused. Buffers start at the start count and are reused
 * once the count passes the reuse threshold. */
#define OA_KINGDOMS_NET_PACKET_POOL 100
#define OA_KINGDOMS_NET_PACKET_POOL_LIMIT 0x6a3
#define OA_KINGDOMS_NET_BUFFER_START 2
#define OA_KINGDOMS_NET_BUFFER_REUSE_AFTER 0x21

/* How far the outgoing frame's capacity grows, and the leading sequence
 * word that frame_used returns to after a send. */
#define OA_KINGDOMS_NET_FRAME_GROW 0x200
#define OA_KINGDOMS_NET_FRAME_SEQUENCE_BYTES 4

/* An empty frame number, and an empty id, index or packet sequence. A
 * leading sequence of OA_KINGDOMS_NET_UNICAST is one player, not a
 * broadcast. */
#define OA_KINGDOMS_NET_NO_FRAME (-2)
#define OA_KINGDOMS_NET_NO_ID (-1)
#define OA_KINGDOMS_NET_UNICAST (-1)

/* Records one player frame can queue. The first record is slot 0. */
#define OA_KINGDOMS_NET_RECORD_CAP 0x200

/* The spread from the previous queued tick is kept inside this range. The
 * copy grows by the record's size plus this slack when it is too small. */
#define OA_KINGDOMS_NET_SPREAD_MIN 1
#define OA_KINGDOMS_NET_SPREAD_MAX 30
#define OA_KINGDOMS_NET_COPY_SLACK 0x100

/* Session descriptor stored when a session is opened, and the flags stored
 * with it. max_players and the enumerate timeout are the creation values.
 * The timeout is milliseconds. */
#define OA_KINGDOMS_NET_DESC_BYTES 0x50
#define OA_KINGDOMS_NET_DESC_FLAGS 0x00008004u
#define OA_KINGDOMS_NET_MAX_PLAYERS 16
#define OA_KINGDOMS_NET_ENUM_TIMEOUT_MS 1500

/* Bytes of one enumerated session, one enumerated pair, and one name-table
 * row. Those rows are not records of this header. */
#define OA_KINGDOMS_NET_ENUM_SESSION_BYTES 16
#define OA_KINGDOMS_NET_ENUM_PAIR_BYTES 8
#define OA_KINGDOMS_NET_NAME_ROW_BYTES 0x188

/* Bytes of the session name, including the terminator. */
#define OA_KINGDOMS_NET_SESSION_NAME_BYTES 0xb4

/* Player-setup role. ROLE_NAMES exchanges unit names. Any role other than
 * ROLE_NO_LOBBY sends the lobby setup. */
#define OA_KINGDOMS_NET_ROLE_NAMES 1
#define OA_KINGDOMS_NET_ROLE_NO_LOBBY 2

/* Reject reason when OA_KINGDOMS_INFO_HI_HOST is set on the player setup. */
#define OA_KINGDOMS_NET_SETUP_REJECT 3

/* clock_delta is the local clock times this scale, minus the other
 * machine's clock, in milliseconds. ping_stamp advances by the ping step. */
#define OA_KINGDOMS_NET_CLOCK_SCALE 1000
#define OA_KINGDOMS_NET_PING_STEP 60

OA_KINGDOMS_BEGIN

#pragma pack(push, 1)

/* Carry links travel with the slot words in little-endian order. */
#define OA_KINGDOMS_NET_CARRY_LINK 7

typedef struct KingdomsCarryRecord {
    uint8_t type;
    uint8_t child[2];
    uint8_t parent[2]; /* zero sets the child down */
    int8_t piece;
    uint8_t mode;
} KingdomsCarryRecord;

/* Sixteen bytes of a session id: four words, copied as four words. */
typedef struct KingdomsNetGuid {
    uint32_t words[4];
} KingdomsNetGuid;

/* One packet in a channel's pool. Stride is the record size. */
typedef struct KingdomsNetPacket {
    uint32_t kind; /* groups packets that share a kind; the pool leaves this unset */
    uint32_t
        payload_offset; /* where this packet's bytes start in its buffer, past the buffer header */
    uint32_t size;      /* bytes copied into the buffer */
    oa_ref32 buffer;    /* KingdomsSendBuffer; 0 means the packet is free */
    int32_t sequence;   /* OA_KINGDOMS_NET_NO_ID in the pool and after release; 0 once queued;
                            the channel frame number once sent */
    uint32_t send_tick; /* clock when the packet was sent; compared with the reuse window */
    oa_ref32 previous;  /* KingdomsNetPacket */
    oa_ref32 next;      /* KingdomsNetPacket; 0 at the tail */
} KingdomsNetPacket;

/* One send buffer. The payload cap is OA_KINGDOMS_NET_PAYLOAD_BYTES. */
typedef struct KingdomsSendBuffer {
    oa_ref32 owner;       /* KingdomsNetChannel this buffer belongs to */
    int32_t first_packet; /* index of the first packet; OA_KINGDOMS_NET_NO_ID when the buffer is
                             empty */
    uint32_t packet_count;
    uint32_t payload_used; /* a copy that would pass the payload cap is refused */
    oa_ref32 first;        /* KingdomsNetPacket, the first packet in this buffer */
    uint8_t payload[OA_KINGDOMS_NET_PAYLOAD_BYTES];
} KingdomsSendBuffer;

/* One send channel. Eleven sit inline in the send queue. */
typedef struct KingdomsNetChannel {
    int32_t buffer_index;    /* OA_KINGDOMS_NET_NO_ID at creation */
    uint32_t interval_ticks; /* ticks between sends; see OA_KINGDOMS_NET_RATE_NUMERATOR */
    oa_ref32 buffers;        /* KingdomsSendBuffer slots; the array grows */
    uint32_t buffer_count;   /* OA_KINGDOMS_NET_BUFFER_START on a started channel; past
                                OA_KINGDOMS_NET_BUFFER_REUSE_AFTER a buffer is reused */
    int32_t frame_number;    /* OA_KINGDOMS_NET_NO_FRAME when the frame is empty; stamped into each
                                packet sequence */
    int32_t player_id;       /* OA_KINGDOMS_NET_NO_ID while the channel is idle */
    uint32_t reuse_ticks;    /* reuse window in ticks; the default stores
                                OA_KINGDOMS_NET_DEFAULT_REUSE_TICKS */
    int32_t packet_index;    /* OA_KINGDOMS_NET_NO_ID at creation; walks the packet pool */
    uint32_t pending_bytes;  /* cleared after a group is sent */
    uint32_t next_send_tick; /* the channel sends once the clock reaches this, then adds
                                interval_ticks */
    oa_ref32 packets;        /* KingdomsNetPacket pool. The first pool holds
                         OA_KINGDOMS_NET_PACKET_POOL packets; growth stops past
                         OA_KINGDOMS_NET_PACKET_POOL_LIMIT */
    uint32_t packet_count;
    oa_ref32 queue_head; /* KingdomsNetPacket waiting to be copied into a buffer */
    oa_ref32 queue_tail;
    int32_t ring_count; /* datagrams waiting; a push is refused at OA_KINGDOMS_NET_RING_CAP */
    int32_t ring_read;  /* starts at 0; advanced after the pop and wrapped at the cap */
    int32_t ring_write; /* starts at OA_KINGDOMS_NET_NO_ID; advanced before the store */
    oa_ref32 ring[OA_KINGDOMS_NET_RING_CAP]; /* KingdomsNetPacket; the first item is slot 0 */
} KingdomsNetChannel;

/* One queued record in a player frame's ring. */
typedef struct KingdomsRecordSlot {
    int32_t tick;    /* simulation step stored with the record */
    oa_ref32 record; /* points into the queue's copy */
    uint32_t length;
} KingdomsRecordSlot;

/* The ring a record queue points at. The first record is slot 0. */
typedef struct KingdomsRecordRing {
    int32_t count;       /* a push is refused at OA_KINGDOMS_NET_RECORD_CAP */
    int32_t read_index;  /* advanced before the read; wrapped to 0 past the last slot */
    int32_t write_index; /* starts at OA_KINGDOMS_NET_NO_ID; advanced before the store */
    KingdomsRecordSlot slots[OA_KINGDOMS_NET_RECORD_CAP];
} KingdomsRecordRing;

/* Records held for one player frame. Embedded in that frame. */
typedef struct KingdomsRecordQueue {
    int32_t last_tick;      /* previous frame tick; the spread is kept to OA_KINGDOMS_NET_SPREAD_MIN
                          through OA_KINGDOMS_NET_SPREAD_MAX */
    uint32_t copy_capacity; /* bytes allocated for the copy */
    uint32_t requeue_count; /* records copied forward from the previous ring */
    oa_ref32 copy;          /* bytes the queued records point into */
    oa_ref32 ring;          /* KingdomsRecordRing; empty until the first queued record */
    int32_t from_id;        /* copied into the session when a queued record is handed back;
                        OA_KINGDOMS_NET_NO_ID when empty */
    int32_t to_id;          /* the other id of that hand-back; OA_KINGDOMS_NET_NO_ID when empty */
} KingdomsRecordQueue;

/* One seat's place in the frame receiver. Ten sit inline. */
typedef struct KingdomsPlayerFrame {
    int32_t peer_id;  /* network id; OA_KINGDOMS_NET_NO_ID is empty, and the scan stops there */
    int32_t saved_to; /* OA_KINGDOMS_NET_NO_ID at creation */
    int32_t last_sequence;  /* leading word of the receive buffer; OA_KINGDOMS_NET_UNICAST is not a
                               broadcast sequence */
    uint32_t saved_length;  /* bytes in use in saved_frame */
    int32_t saved_capacity; /* bytes allocated for saved_frame; OA_KINGDOMS_NET_NO_ID means there is
                               none. A longer frame replaces the buffer. */
    oa_ref32 saved_frame;   /* parked into the receiver while a saved frame is restored */
    KingdomsRecordQueue queue;
} KingdomsPlayerFrame;

/* The receive side of the send queue. Embedded at the end of that queue. */
typedef struct KingdomsFrameReceiver {
    oa_ref32 operations; /* operation table of the receiver */
    uint32_t zero;       /* creation stores 0; a later step does not read it */
    oa_ref32 parent;     /* KingdomsSendQueue */
    uint32_t from_id; /* copied from the session while a datagram is taken; empty is all bits set */
    uint32_t to_id;   /* the other id of that datagram; empty is all bits set */
    oa_ref32 held;    /* KingdomsPlayerFrame whose datagram is parked */
    oa_ref32 receive_buffer; /* datagram being read. A fresh buffer is the payload size.
                                The first word is the frame sequence. */
    oa_ref32 held_buffer;    /* the receive buffer while a frame is parked */
    KingdomsPlayerFrame players[OA_KINGDOMS_PLAYER_COUNT];
    uint32_t capacity;    /* bytes the receive buffer can hold; starts at the payload size */
    uint32_t length;      /* bytes in use in the receive buffer */
    uint32_t held_length; /* length saved with a parked buffer */
    uint32_t held_from;   /* from-id saved with a parked buffer; empty is all bits set */
    uint32_t held_to;     /* to-id saved with a parked buffer; empty is all bits set */
} KingdomsFrameReceiver;

/* The send queue: eleven channels, the outgoing frame, then the receiver. */
typedef struct KingdomsSendQueue {
    oa_ref32 operations;   /* operation table of the send queue */
    uint32_t default_rate; /* OA_KINGDOMS_NET_DEFAULT_RATE; each channel stores the tick interval */
    KingdomsNetChannel channels[OA_KINGDOMS_NET_CHANNEL_COUNT];
    oa_ref32 frame_bytes; /* outgoing datagram. The first word is the sequence, starting at
                             OA_KINGDOMS_NET_NO_FRAME. Player id 0 stamps the channel frame number;
                             any other id stamps OA_KINGDOMS_NET_NO_ID. */
    uint32_t frame_used;  /* after a send, OA_KINGDOMS_NET_FRAME_SEQUENCE_BYTES when frame_bytes is
                             set, otherwise 0 */
    uint32_t frame_capacity; /* grows by at least OA_KINGDOMS_NET_FRAME_GROW */
    KingdomsFrameReceiver receiver;
} KingdomsSendQueue;

/* The network session embedded in the match, at KingdomsGame.session. */
typedef struct KingdomsNetSession {
    char session_name[OA_KINGDOMS_NET_SESSION_NAME_BYTES];
    uint8_t block_after_session_name[0x420]; /* carried with the session */
    oa_ref32 enum_sessions;                  /* each entry is OA_KINGDOMS_NET_ENUM_SESSION_BYTES */
    oa_ref32 enum_pairs;                     /* each entry is OA_KINGDOMS_NET_ENUM_PAIR_BYTES */
    oa_ref32 enum_names;
    KingdomsNetGuid application_guid;           /* copied into the descriptor's application id */
    uint8_t block_after_application_guid[0x10]; /* carried with the session */
    uint32_t desc_size;            /* OA_KINGDOMS_NET_DESC_BYTES, stored when a session is opened */
    uint32_t desc_flags;           /* OA_KINGDOMS_NET_DESC_FLAGS, stored when a session is opened */
    KingdomsNetGuid instance_guid; /* the session's own id */
    KingdomsNetGuid desc_application;          /* copied from application_guid */
    uint32_t desc_max_players;                 /* copied from max_players */
    uint8_t block_after_desc_max_players[0x4]; /* carried with the descriptor */
    oa_ref32 desc_name; /* points at the session name; not a second copy of those bytes */
    oa_ref32 desc_password;
    uint8_t block_after_desc_password[0x8]; /* carried with the descriptor */
    uint32_t desc_user1;                    /* caller word stored with the session */
    uint32_t desc_user2;                    /* caller word stored with the session */
    uint32_t desc_user3;                    /* caller word stored with the session */
    uint32_t desc_user4;                    /* caller word stored with the session */
    uint8_t block_after_desc_user4[0x4];    /* carried with the session */
    uint32_t receive_from;  /* id the receive call reports; the ping echo reads this word */
    uint32_t receive_to;    /* the other id of that call */
    oa_ref32 name_table;    /* rows of OA_KINGDOMS_NET_NAME_ROW_BYTES; a row is not this record */
    oa_ref32 aux_interface; /* released with the session */
    oa_ref32 directplay;    /* the session's network interface */
    oa_ref32 aux_a;         /* released with the session */
    oa_ref32 aux_b;         /* released with the session */
    oa_ref32 aux_c;         /* the object whose flags are read while joining */
    oa_ref32 aux_d;         /* cleared together with aux_c */
    uint8_t block_after_aux_d[0x4]; /* carried with the session */
    uint32_t max_players;           /* OA_KINGDOMS_NET_MAX_PLAYERS at creation */
    uint32_t enumerate_timeout;     /* OA_KINGDOMS_NET_ENUM_TIMEOUT_MS at creation */
    uint32_t enum_index; /* selected enumerated session; cleared when enumeration restarts */
    uint32_t name_count; /* rows in the name table */
} KingdomsNetSession;

/* One seat's unit names inside the unit-name exchange. */
typedef struct KingdomsUnitListSlot {
    uint8_t slot_lead;                  /* stored when the list is created; not a fixed value */
    uint8_t block_after_slot_lead[0x3]; /* carried with the slot */
    oa_ref32 names_begin;
    oa_ref32 names_end;
    oa_ref32 names_capacity;
} KingdomsUnitListSlot;

/* Unit names exchanged before the match starts. One record, not a seat. */
typedef struct KingdomsUnitList {
    KingdomsUnitListSlot names[OA_KINGDOMS_PLAYER_COUNT];
    uint8_t finished[OA_KINGDOMS_PLAYER_COUNT]; /* set for a seat that has finished sending names */
    uint8_t checksum_ack[OA_KINGDOMS_PLAYER_COUNT]; /* set when that seat's name checksum matched */
    uint32_t local_seat; /* this machine's seat, or 0 when the match is not in play */
    uint32_t local_id;   /* this machine's network id, or 0 */
    uint32_t zero;       /* creation stores 0; a later step does not read it */
} KingdomsUnitList;

/* The block a seat's player_info slot points at, for the network fields.
 * The same span is KingdomsPlayerInfo. colour, host and the flag byte line
 * up; this record also names the role and the colour index. */
typedef struct KingdomsNetPlayerSetup {
    uint8_t block_before_role[0x84]; /* carried with the player setup */
    uint8_t role; /* OA_KINGDOMS_NET_ROLE_NAMES or OA_KINGDOMS_NET_ROLE_NO_LOBBY, among others */
    uint8_t colour_index; /* scaled when the colour is applied; not the colour byte */
    uint8_t colour;
    uint8_t host;                   /* nonzero: colour and machine-group updates are applied */
    uint8_t block_after_host[0x13]; /* carried with the player setup */
    uint8_t flags; /* OA_KINGDOMS_INFO_HI_OPEN and OA_KINGDOMS_INFO_HI_HOST. The host bit rejects a
                      setup, reason OA_KINGDOMS_NET_SETUP_REJECT. */
} KingdomsNetPlayerSetup;

#pragma pack(pop)

OA_ASSERT_SIZE(KingdomsCarryRecord, 7);
OA_ASSERT_OFFSET(KingdomsCarryRecord, type, 0);
OA_ASSERT_OFFSET(KingdomsCarryRecord, child, 1);
OA_ASSERT_OFFSET(KingdomsCarryRecord, parent, 3);
OA_ASSERT_OFFSET(KingdomsCarryRecord, piece, 5);
OA_ASSERT_OFFSET(KingdomsCarryRecord, mode, 6);

OA_ASSERT_SIZE(KingdomsNetGuid, 0x10);
OA_ASSERT_OFFSET(KingdomsNetGuid, words, 0x0);

OA_ASSERT_SIZE(KingdomsNetPacket, 0x20);
OA_ASSERT_OFFSET(KingdomsNetPacket, kind, 0x0);
OA_ASSERT_OFFSET(KingdomsNetPacket, payload_offset, 0x4);
OA_ASSERT_OFFSET(KingdomsNetPacket, size, 0x8);
OA_ASSERT_OFFSET(KingdomsNetPacket, buffer, 0xc);
OA_ASSERT_OFFSET(KingdomsNetPacket, sequence, 0x10);
OA_ASSERT_OFFSET(KingdomsNetPacket, send_tick, 0x14);
OA_ASSERT_OFFSET(KingdomsNetPacket, previous, 0x18);
OA_ASSERT_OFFSET(KingdomsNetPacket, next, 0x1c);

OA_ASSERT_SIZE(KingdomsSendBuffer, 0x43e);
OA_ASSERT_OFFSET(KingdomsSendBuffer, owner, 0x0);
OA_ASSERT_OFFSET(KingdomsSendBuffer, first_packet, 0x4);
OA_ASSERT_OFFSET(KingdomsSendBuffer, packet_count, 0x8);
OA_ASSERT_OFFSET(KingdomsSendBuffer, payload_used, 0xc);
OA_ASSERT_OFFSET(KingdomsSendBuffer, first, 0x10);
OA_ASSERT_OFFSET(KingdomsSendBuffer, payload, 0x14);

OA_ASSERT_SIZE(KingdomsNetChannel, 0x1044);
OA_ASSERT_OFFSET(KingdomsNetChannel, buffer_index, 0x0);
OA_ASSERT_OFFSET(KingdomsNetChannel, interval_ticks, 0x4);
OA_ASSERT_OFFSET(KingdomsNetChannel, buffers, 0x8);
OA_ASSERT_OFFSET(KingdomsNetChannel, buffer_count, 0xc);
OA_ASSERT_OFFSET(KingdomsNetChannel, frame_number, 0x10);
OA_ASSERT_OFFSET(KingdomsNetChannel, player_id, 0x14);
OA_ASSERT_OFFSET(KingdomsNetChannel, reuse_ticks, 0x18);
OA_ASSERT_OFFSET(KingdomsNetChannel, packet_index, 0x1c);
OA_ASSERT_OFFSET(KingdomsNetChannel, pending_bytes, 0x20);
OA_ASSERT_OFFSET(KingdomsNetChannel, next_send_tick, 0x24);
OA_ASSERT_OFFSET(KingdomsNetChannel, packets, 0x28);
OA_ASSERT_OFFSET(KingdomsNetChannel, packet_count, 0x2c);
OA_ASSERT_OFFSET(KingdomsNetChannel, queue_head, 0x30);
OA_ASSERT_OFFSET(KingdomsNetChannel, queue_tail, 0x34);
OA_ASSERT_OFFSET(KingdomsNetChannel, ring_count, 0x38);
OA_ASSERT_OFFSET(KingdomsNetChannel, ring_read, 0x3c);
OA_ASSERT_OFFSET(KingdomsNetChannel, ring_write, 0x40);
OA_ASSERT_OFFSET(KingdomsNetChannel, ring, 0x44);

OA_ASSERT_SIZE(KingdomsRecordSlot, 0xc);
OA_ASSERT_OFFSET(KingdomsRecordSlot, tick, 0x0);
OA_ASSERT_OFFSET(KingdomsRecordSlot, record, 0x4);
OA_ASSERT_OFFSET(KingdomsRecordSlot, length, 0x8);

OA_ASSERT_SIZE(KingdomsRecordRing, 0x180c);
OA_ASSERT_OFFSET(KingdomsRecordRing, count, 0x0);
OA_ASSERT_OFFSET(KingdomsRecordRing, read_index, 0x4);
OA_ASSERT_OFFSET(KingdomsRecordRing, write_index, 0x8);
OA_ASSERT_OFFSET(KingdomsRecordRing, slots, 0xc);

OA_ASSERT_SIZE(KingdomsRecordQueue, 0x1c);
OA_ASSERT_OFFSET(KingdomsRecordQueue, last_tick, 0x0);
OA_ASSERT_OFFSET(KingdomsRecordQueue, copy_capacity, 0x4);
OA_ASSERT_OFFSET(KingdomsRecordQueue, requeue_count, 0x8);
OA_ASSERT_OFFSET(KingdomsRecordQueue, copy, 0xc);
OA_ASSERT_OFFSET(KingdomsRecordQueue, ring, 0x10);
OA_ASSERT_OFFSET(KingdomsRecordQueue, from_id, 0x14);
OA_ASSERT_OFFSET(KingdomsRecordQueue, to_id, 0x18);

OA_ASSERT_SIZE(KingdomsPlayerFrame, 0x34);
OA_ASSERT_OFFSET(KingdomsPlayerFrame, peer_id, 0x0);
OA_ASSERT_OFFSET(KingdomsPlayerFrame, saved_to, 0x4);
OA_ASSERT_OFFSET(KingdomsPlayerFrame, last_sequence, 0x8);
OA_ASSERT_OFFSET(KingdomsPlayerFrame, saved_length, 0xc);
OA_ASSERT_OFFSET(KingdomsPlayerFrame, saved_capacity, 0x10);
OA_ASSERT_OFFSET(KingdomsPlayerFrame, saved_frame, 0x14);
OA_ASSERT_OFFSET(KingdomsPlayerFrame, queue, 0x18);

OA_ASSERT_SIZE(KingdomsFrameReceiver, 0x23c);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, zero, 0x4);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, parent, 0x8);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, from_id, 0xc);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, to_id, 0x10);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, held, 0x14);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, receive_buffer, 0x18);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, held_buffer, 0x1c);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, players, 0x20);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, capacity, 0x228);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, length, 0x22c);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, held_length, 0x230);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, held_from, 0x234);
OA_ASSERT_OFFSET(KingdomsFrameReceiver, held_to, 0x238);

OA_ASSERT_SIZE(KingdomsSendQueue, 0xb53c);
OA_ASSERT_OFFSET(KingdomsSendQueue, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsSendQueue, default_rate, 0x4);
OA_ASSERT_OFFSET(KingdomsSendQueue, channels, 0x8);
OA_ASSERT_OFFSET(KingdomsSendQueue, frame_bytes, 0xb2f4);
OA_ASSERT_OFFSET(KingdomsSendQueue, frame_used, 0xb2f8);
OA_ASSERT_OFFSET(KingdomsSendQueue, frame_capacity, 0xb2fc);
OA_ASSERT_OFFSET(KingdomsSendQueue, receiver, 0xb300);

OA_ASSERT_SIZE(KingdomsNetSession, 0x58c);
OA_ASSERT_OFFSET(KingdomsNetSession, session_name, 0x0);
OA_ASSERT_OFFSET(KingdomsNetSession, block_after_session_name, 0xb4);
OA_ASSERT_OFFSET(KingdomsNetSession, enum_sessions, 0x4d4);
OA_ASSERT_OFFSET(KingdomsNetSession, enum_pairs, 0x4d8);
OA_ASSERT_OFFSET(KingdomsNetSession, enum_names, 0x4dc);
OA_ASSERT_OFFSET(KingdomsNetSession, application_guid, 0x4e0);
OA_ASSERT_OFFSET(KingdomsNetSession, block_after_application_guid, 0x4f0);
OA_ASSERT_OFFSET(KingdomsNetSession, desc_size, 0x500);
OA_ASSERT_OFFSET(KingdomsNetSession, desc_flags, 0x504);
OA_ASSERT_OFFSET(KingdomsNetSession, instance_guid, 0x508);
OA_ASSERT_OFFSET(KingdomsNetSession, desc_application, 0x518);
OA_ASSERT_OFFSET(KingdomsNetSession, desc_max_players, 0x528);
OA_ASSERT_OFFSET(KingdomsNetSession, block_after_desc_max_players, 0x52c);
OA_ASSERT_OFFSET(KingdomsNetSession, desc_name, 0x530);
OA_ASSERT_OFFSET(KingdomsNetSession, desc_password, 0x534);
OA_ASSERT_OFFSET(KingdomsNetSession, block_after_desc_password, 0x538);
OA_ASSERT_OFFSET(KingdomsNetSession, desc_user1, 0x540);
OA_ASSERT_OFFSET(KingdomsNetSession, desc_user2, 0x544);
OA_ASSERT_OFFSET(KingdomsNetSession, desc_user3, 0x548);
OA_ASSERT_OFFSET(KingdomsNetSession, desc_user4, 0x54c);
OA_ASSERT_OFFSET(KingdomsNetSession, block_after_desc_user4, 0x550);
OA_ASSERT_OFFSET(KingdomsNetSession, receive_from, 0x554);
OA_ASSERT_OFFSET(KingdomsNetSession, receive_to, 0x558);
OA_ASSERT_OFFSET(KingdomsNetSession, name_table, 0x55c);
OA_ASSERT_OFFSET(KingdomsNetSession, aux_interface, 0x560);
OA_ASSERT_OFFSET(KingdomsNetSession, directplay, 0x564);
OA_ASSERT_OFFSET(KingdomsNetSession, aux_a, 0x568);
OA_ASSERT_OFFSET(KingdomsNetSession, aux_b, 0x56c);
OA_ASSERT_OFFSET(KingdomsNetSession, aux_c, 0x570);
OA_ASSERT_OFFSET(KingdomsNetSession, aux_d, 0x574);
OA_ASSERT_OFFSET(KingdomsNetSession, block_after_aux_d, 0x578);
OA_ASSERT_OFFSET(KingdomsNetSession, max_players, 0x57c);
OA_ASSERT_OFFSET(KingdomsNetSession, enumerate_timeout, 0x580);
OA_ASSERT_OFFSET(KingdomsNetSession, enum_index, 0x584);
OA_ASSERT_OFFSET(KingdomsNetSession, name_count, 0x588);

OA_ASSERT_SIZE(KingdomsUnitListSlot, 0x10);
OA_ASSERT_OFFSET(KingdomsUnitListSlot, slot_lead, 0x0);
OA_ASSERT_OFFSET(KingdomsUnitListSlot, block_after_slot_lead, 0x1);
OA_ASSERT_OFFSET(KingdomsUnitListSlot, names_begin, 0x4);
OA_ASSERT_OFFSET(KingdomsUnitListSlot, names_end, 0x8);
OA_ASSERT_OFFSET(KingdomsUnitListSlot, names_capacity, 0xc);

OA_ASSERT_SIZE(KingdomsUnitList, 0xc0);
OA_ASSERT_OFFSET(KingdomsUnitList, names, 0x0);
OA_ASSERT_OFFSET(KingdomsUnitList, finished, 0xa0);
OA_ASSERT_OFFSET(KingdomsUnitList, checksum_ack, 0xaa);
OA_ASSERT_OFFSET(KingdomsUnitList, local_seat, 0xb4);
OA_ASSERT_OFFSET(KingdomsUnitList, local_id, 0xb8);
OA_ASSERT_OFFSET(KingdomsUnitList, zero, 0xbc);

OA_ASSERT_SIZE(KingdomsNetPlayerSetup, 0x9c);
OA_ASSERT_OFFSET(KingdomsNetPlayerSetup, block_before_role, 0x0);
OA_ASSERT_OFFSET(KingdomsNetPlayerSetup, role, 0x84);
OA_ASSERT_OFFSET(KingdomsNetPlayerSetup, colour_index, 0x85);
OA_ASSERT_OFFSET(KingdomsNetPlayerSetup, colour, 0x86);
OA_ASSERT_OFFSET(KingdomsNetPlayerSetup, host, 0x87);
OA_ASSERT_OFFSET(KingdomsNetPlayerSetup, block_after_host, 0x88);
OA_ASSERT_OFFSET(KingdomsNetPlayerSetup, flags, 0x9b);

/* The session block in the match is this record. */
OA_STATIC_ASSERT(sizeof(KingdomsNetSession) == OA_KINGDOMS_SESSION_BYTES, "session bytes");
OA_STATIC_ASSERT(sizeof(KingdomsNetPlayerSetup) == sizeof(KingdomsPlayerInfo), "player setup span");
OA_STATIC_ASSERT(
    offsetof(KingdomsNetPlayerSetup, colour) == offsetof(KingdomsPlayerInfo, colour),
    "player setup colour"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsNetPlayerSetup, host) == offsetof(KingdomsPlayerInfo, host),
    "player setup host"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsNetPlayerSetup, flags) == offsetof(KingdomsPlayerInfo, flags_hi),
    "player setup flags"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsSendQueue, frame_bytes) ==
        offsetof(KingdomsSendQueue, channels) +
            OA_KINGDOMS_NET_CHANNEL_COUNT * sizeof(KingdomsNetChannel),
    "send channels"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsSendQueue, receiver) + sizeof(KingdomsFrameReceiver) ==
        sizeof(KingdomsSendQueue),
    "frame receiver"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsFrameReceiver, capacity) ==
        offsetof(KingdomsFrameReceiver, players) +
            OA_KINGDOMS_PLAYER_COUNT * sizeof(KingdomsPlayerFrame),
    "player frames"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsPlayerFrame, queue) + sizeof(KingdomsRecordQueue) ==
        sizeof(KingdomsPlayerFrame),
    "player frame queue"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsRecordRing, slots) + OA_KINGDOMS_NET_RECORD_CAP * sizeof(KingdomsRecordSlot) ==
        sizeof(KingdomsRecordRing),
    "record ring"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsNetChannel, ring) + OA_KINGDOMS_NET_RING_CAP * sizeof(oa_ref32) ==
        sizeof(KingdomsNetChannel),
    "channel ring"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsSendBuffer, payload) + OA_KINGDOMS_NET_PAYLOAD_BYTES ==
        sizeof(KingdomsSendBuffer),
    "send payload"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsGame, session) + offsetof(KingdomsNetSession, receive_from) == 0x17bbc,
    "session receive_from"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsGame, session) + offsetof(KingdomsNetSession, receive_to) == 0x17bc0,
    "session receive_to"
);

/* Network fields of the match. The records are KingdomsGame and KingdomsPlayer. */
OA_ASSERT_OFFSET(KingdomsGame, ping_stamp, 0x2400);
OA_ASSERT_OFFSET(KingdomsGame, loaded_ack, 0x2fb8);
OA_ASSERT_OFFSET(KingdomsGame, roster_ack, 0x2fe0);
OA_ASSERT_OFFSET(KingdomsGame, receive_capacity, 0x3060);
OA_ASSERT_OFFSET(KingdomsGame, packet_buffer, 0x3064);
OA_ASSERT_OFFSET(KingdomsGame, local_seat, 0x306e);
OA_ASSERT_OFFSET(KingdomsGame, periodic_seat, 0x306f);
OA_ASSERT_OFFSET(KingdomsGame, send_enable, 0x3070);
OA_ASSERT_OFFSET(KingdomsGame, unit_array_begin, 0x14e84);
OA_ASSERT_OFFSET(KingdomsGame, unit_array_end, 0x14e88);
OA_ASSERT_OFFSET(KingdomsGame, type_id_bits, 0x175bc);
OA_ASSERT_OFFSET(KingdomsGame, loaded_gate, 0x175db);
OA_ASSERT_OFFSET(KingdomsGame, session, 0x17668);
OA_ASSERT_OFFSET(KingdomsGame, sim_tick, 0x19f44);
OA_ASSERT_OFFSET(KingdomsGame, pause_bit, 0x19f4a);

OA_ASSERT_OFFSET(KingdomsPlayer, occupied, 0x0);
OA_ASSERT_OFFSET(KingdomsPlayer, directplay_id, 0x4);
OA_ASSERT_OFFSET(KingdomsPlayer, group, 0xc);
OA_ASSERT_OFFSET(KingdomsPlayer, clock_delta, 0x14);
OA_ASSERT_OFFSET(KingdomsPlayer, body_tick, 0x18);
OA_ASSERT_OFFSET(KingdomsPlayer, load_state, 0x4c);
OA_ASSERT_OFFSET(KingdomsPlayer, send_block, 0x4d);
OA_ASSERT_OFFSET(KingdomsPlayer, load_flag, 0x4e);
/* The seat's player-setup pointer. The match record names it player_info. */
OA_ASSERT_OFFSET(KingdomsPlayer, player_info, 0x50);
OA_ASSERT_OFFSET(KingdomsPlayer, name, 0x54);
OA_ASSERT_OFFSET(KingdomsPlayer, units_begin, 0x74);
OA_ASSERT_OFFSET(KingdomsPlayer, units_end, 0x78);
OA_ASSERT_OFFSET(KingdomsPlayer, kills, 0xa0);
OA_ASSERT_OFFSET(KingdomsPlayer, losses, 0xa2);
OA_ASSERT_OFFSET(KingdomsPlayer, score, 0xa4);
OA_ASSERT_OFFSET(KingdomsPlayer, pos_tick, 0xa8);
OA_ASSERT_OFFSET(KingdomsPlayer, sync_flag, 0xc2);
OA_ASSERT_OFFSET(KingdomsPlayer, apply_block, 0xcd);
OA_ASSERT_OFFSET(KingdomsPlayer, sync_ack, 0xd8);
OA_ASSERT_OFFSET(KingdomsPlayer, units_built, 0xe4);
OA_ASSERT_OFFSET(KingdomsPlayer, unit_limit, 0xe8);
OA_ASSERT_OFFSET(KingdomsPlayer, status, 0xea);
OA_ASSERT_OFFSET(KingdomsPlayer, index, 0xeb);
OA_ASSERT_OFFSET(KingdomsPlayer, roster_flag, 0xec);
OA_ASSERT_OFFSET(KingdomsPlayer, float_object, 0x10c);

OA_KINGDOMS_END

#endif

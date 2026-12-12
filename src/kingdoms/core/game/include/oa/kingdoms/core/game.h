// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/* Kingdoms match records: the match state, its message ring and seats, the
 * match settings, and the per-seat blocks a seat points at.
 *
 * Every record is packed. Each record's size and each field's offset are
 * pinned. The header compiles as C11 and as C++20. In C++ the types live in
 * namespace oa::kingdoms. The struct tags carry a Kingdoms prefix, so one
 * program can include both games' records.
 *
 * A reference to another record is a 32-bit slot. A block between named
 * fields is bytes the engine carries with the record. A '?' at the start
 * of a comment marks a tentative name.
 */
#ifndef OA_KINGDOMS_CORE_GAME_H
#define OA_KINGDOMS_CORE_GAME_H

#include <stddef.h>
#include <stdint.h>

/* Size and offset checks. They live here so this module does not include the
 * other game. A translation unit that includes both games sees the same
 * macros. */
#ifdef __cplusplus
#define OA_STATIC_ASSERT(cond, msg) static_assert(cond, msg)
#define OA_KINGDOMS_BEGIN                                                                          \
    namespace oa {                                                                                 \
    namespace kingdoms {
#define OA_KINGDOMS_END                                                                            \
    }                                                                                              \
    }
#else
#define OA_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#define OA_KINGDOMS_BEGIN
#define OA_KINGDOMS_END
#endif

#define OA_ASSERT_SIZE(type, size) OA_STATIC_ASSERT(sizeof(type) == (size), #type " size")
#define OA_ASSERT_OFFSET(type, field, offset)                                                      \
    OA_STATIC_ASSERT(offsetof(type, field) == (offset), #type "." #field " offset")

OA_KINGDOMS_BEGIN

/* A 32-bit slot by which a record refers to another. */
typedef uint32_t oa_ref32;

OA_KINGDOMS_END

/* Seats the simulation walks, and the records the match holds: the walked
 * seats plus the record at index OA_KINGDOMS_PLAYER_COUNT, which a missing
 * player resolves to. */
#define OA_KINGDOMS_PLAYER_COUNT 10
#define OA_KINGDOMS_PLAYER_RECORD_COUNT (OA_KINGDOMS_PLAYER_COUNT + 1)
#define OA_KINGDOMS_PLAYER_NAME_BYTES 32

/* Message ring. The write and read cursors wrap at the slot count. */
#define OA_KINGDOMS_MESSAGE_COUNT 30
#define OA_KINGDOMS_MESSAGE_TEXT_BYTES 0x12a

/* Loaded and roster acknowledgements, one word per walked seat. */
#define OA_KINGDOMS_ACK_COUNT OA_KINGDOMS_PLAYER_COUNT

/* Phase-timer samples and the words that gate them. */
#define OA_KINGDOMS_PHASE_SLOT_COUNT 0x2b

/* Dwords copied from one packet into the match record. */
#define OA_KINGDOMS_PACKET_WORDS 20

/* Bytes of the short text stored in a seat's info block. */
#define OA_KINGDOMS_INFO_TEXT_BYTES 6

/* Dwords that follow the named floats of a seat's pool. */
#define OA_KINGDOMS_POOL_SPARE_DWORDS 90

/* Side is clamped to this domain. A value above the fold threshold is stored
 * as the folded value. EnemySide uses the same rule. */
#define OA_KINGDOMS_SIDE_MIN 0
#define OA_KINGDOMS_SIDE_MAX 7
#define OA_KINGDOMS_SIDE_FOLD_ABOVE 3
#define OA_KINGDOMS_SIDE_FOLDED 7

/* MonarchDeath. */
#define OA_KINGDOMS_MONARCH_DEATH_OFF 0
#define OA_KINGDOMS_MONARCH_DEATH_ON 1

/* Unit modulus and favorite units share a ceiling and a floor. The timeout
 * is in seconds. */
#define OA_KINGDOMS_UNIT_MODULUS_MIN 20
#define OA_KINGDOMS_UNIT_MODULUS_MAX 500
#define OA_KINGDOMS_FAVORITE_UNITS_MIN 20
#define OA_KINGDOMS_FAVORITE_UNITS_MAX 500
#define OA_KINGDOMS_TIMEOUT_SECS_MIN 30
#define OA_KINGDOMS_TIMEOUT_SECS_MAX 150

/* The plot countdown is stored back to this when it falls below 1. */
#define OA_KINGDOMS_PLOT_TIMER_RESET 90

/* A glide step is clamped to this many map units either way. */
#define OA_KINGDOMS_GLIDE_LIMIT 320

/* A seat's schedule advances by this many simulation steps. */
#define OA_KINGDOMS_SCHEDULE_STEP 30

/* Feature-animation records the match allocates. */
#define OA_KINGDOMS_FEATURE_ANIM_COUNT 2048

/* Game.send_enable bit: the match sends. */
#define OA_KINGDOMS_SEND_ENABLE 0x01u

/* Game.plot_flags bit: the plot countdown runs. */
#define OA_KINGDOMS_PLOT_TIMER_BIT 0x01u

/* Game.loaded_gate bit: a loaded acknowledgement may be stored. */
#define OA_KINGDOMS_LOADED_GATE_BIT 0x04u

/* Game.pause_bit bit: the match is paused. Other bits are kept. */
#define OA_KINGDOMS_PAUSE_BIT 0x0001u

/* Game.wind_changed bit: the wind components were just rewritten. The low
 * byte is also written on its own. */
#define OA_KINGDOMS_WIND_CHANGED_BIT 0x0001u

/* Game.link_flags. Bit 1 is set when the disconnected player is the local
 * player; bit 2 is cleared in the same update. The low byte and the word
 * are both written. */
#define OA_KINGDOMS_LINK_LOCAL_LOST 0x0002u
#define OA_KINGDOMS_LINK_CLEARED 0x0004u

/* Player.load_flag bit merged from the load record. Other bits are kept. */
#define OA_KINGDOMS_LOAD_MARK 0x0001u

/* PlayerInfo.flags bits, copied from the match settings unless noted. */
#define OA_KINGDOMS_INFO_LOW_OPTION 0x01u    /* low bit of the unnamed settings byte, merged */
#define OA_KINGDOMS_INFO_MAPPING 0x02u       /* mapping_on */
#define OA_KINGDOMS_INFO_LINE_OF_SIGHT 0x04u /* los_on */
#define OA_KINGDOMS_INFO_MONARCH_DEATH 0x08u /* monarch_death */
#define OA_KINGDOMS_INFO_RULE_BIT 0x10u      /* low bit of a further settings word */
#define OA_KINGDOMS_INFO_RANDOM_START 0x20u  /* random_start_locations */
#define OA_KINGDOMS_INFO_NO_MAP_SCRIPT 0x40u /* disable_map_script */
#define OA_KINGDOMS_INFO_HIGH_OPTION 0x80u   /* the other unnamed settings byte, shifted up */

/* PlayerInfo.flags_hi bits. */
#define OA_KINGDOMS_INFO_HI_OPEN 0x01u     /* tested before one record is applied */
#define OA_KINGDOMS_INFO_HI_HOST 0x02u     /* selects the host-setup path */
#define OA_KINGDOMS_INFO_HI_CRUSADES 0x10u /* crusades_balance */

OA_KINGDOMS_BEGIN

#pragma pack(push, 1)

/* One accumulated phase-timer sample: low half, then high half. */
typedef struct KingdomsPhaseSample {
    uint32_t low;
    uint32_t high;
} KingdomsPhaseSample;

/* One message-ring slot. */
typedef struct KingdomsMessage {
    char text[OA_KINGDOMS_MESSAGE_TEXT_BYTES];
    uint32_t tick; /* simulation step stored with the message */
    uint16_t code; /* ? stored with the message */
    int8_t seat;   /* ? seat the message names; compared with 10 and with the local seat */
    uint8_t tag;   /* low four bits replaced when the message is stored */
} KingdomsMessage;

/* Match settings. One record, not inside the match state. The last field
 * ends at the record's size. */
typedef struct KingdomsMatchSettings {
    oa_ref32 operations; /* operation table of the settings record */
    int32_t side; /* Side, clamped to OA_KINGDOMS_SIDE_MIN..MAX; above the fold stores FOLDED */
    int32_t monarch_death; /* MonarchDeath, OA_KINGDOMS_MONARCH_DEATH_OFF or ON */
    /* Clamped to the unit-modulus limits. Distinct from favorite_units. A
     * simulation step takes this as a modulus of the step count. */
    int32_t unit_modulus;
    int32_t multi_timeout_secs;     /* MultiTimeOutSecs, seconds, clamped to the timeout limits */
    uint8_t random_start_locations; /* RandomStartLocations, 0 or 1 */
    uint8_t los_on;                 /* LosOn, 0 or 1; nonzero selects the per-seat byte map */
    uint8_t mapping_on;             /* MappingOn, 0 or 1 */
    uint8_t can_drop_player;        /* CanDropPlayer */
    uint8_t allow_cheating;         /* AllowCheating, 0 or 1 */
    uint8_t disable_map_script;     /* DisableMapScript, 0 or 1 */
    uint8_t option_low;             /* ? 0 or 1, no key; the low bit merges into the info flags */
    uint8_t option_high;            /* ? 0 or 1, no key; shifted into the top info-flag bit */
    uint8_t crusades_balance; /* CrusadesBalance; the low bit is copied into the high info flags */
    int32_t enemy_side;       /* EnemySide; the same clamp and fold as side */
    int32_t favorite_units;   /* FavoriteUnitsPerPlayer, clamped to the favorite-unit limits */
} KingdomsMatchSettings;

/* The block a seat's player_info slot points at. */
typedef struct KingdomsPlayerInfo {
    uint8_t block_before_colour[0x86]; /* carried with the info block */
    uint8_t colour;
    uint8_t host;         /* nonzero: colour and machine-group updates are applied */
    uint16_t copied_word; /* ? stored from the match setup; a simulation step does not read it */
    uint8_t block_after_copied_word[0x2];          /* carried with the info block */
    uint16_t version;                              /* stored when the info block is created */
    uint8_t stored_mark;                           /* ? stored when the info block is created */
    char stored_text[OA_KINGDOMS_INFO_TEXT_BYTES]; /* ? copied when the info block is created */
    uint8_t block_after_stored_text[0x2];          /* carried with the info block */
    uint16_t unit_modulus_low;                     /* low half of the match's unit modulus */
    uint8_t block_after_unit_modulus_low[0x1];     /* carried with the info block */
    uint8_t flags;                                 /* OA_KINGDOMS_INFO_* */
    uint8_t flags_hi;                              /* OA_KINGDOMS_INFO_HI_* */
} KingdomsPlayerInfo;

/* The pool a seat's float_object slot points at. The first ten seats get
 * one. The absent seat does not. Creation zeroes every word, then stores 1
 * in cap. */
typedef struct KingdomsPlayerPool {
    float level; /* ? rises with production and is kept from passing cap */
    float cap;   /* 1 at creation; replaced by the production sum when that sum is above a small
                    threshold, otherwise left at 1 */
    float ratio; /* ? level over the scaled production, or 1 when level is at least that product */
    float produced;    /* ? accumulates the same term as level */
    float spare_rate;  /* creation stores 0; a simulation step does not read it */
    float gate;        /* ? when this is above a small threshold, the added term is zero */
    double total;      /* ? accumulates the same term as level */
    uint32_t spare_lo; /* creation stores 0 */
    uint32_t spare_hi; /* creation stores 0 */
    uint32_t
        spare[OA_KINGDOMS_POOL_SPARE_DWORDS]; /* creation zeroes these; a step does not read them */
} KingdomsPlayerPool;

/* One seat. Eleven are constructed. Ten are walked. Index 10 is the record
 * a missing player resolves to, and creation stores 10 in index. */
typedef struct KingdomsPlayer {
    uint32_t occupied;      /* nonzero while the seat is in use; creation stores 0 */
    uint32_t directplay_id; /* network identifier of the seat */
    uint8_t block_after_directplay_id[0x4]; /* carried with the seat */
    uint32_t group;                         /* stored from a byte */
    uint32_t
        records_applied; /* ? records accepted for the seat; the walked seats are cleared first */
    uint8_t block_after_records_applied[0x8]; /* carried with the seat */
    uint32_t clock_sample;                    /* ? a clock sample, in milliseconds */
    uint8_t block_after_clock_sample[0x2c];   /* carried with the seat */
    uint8_t load_state;                       /* stored from the load record */
    uint8_t block_after_load_state[0x1];      /* carried with the seat */
    uint16_t load_flag;                       /* OA_KINGDOMS_LOAD_MARK merged in; other bits kept */
    oa_ref32 player_info;                     /* KingdomsPlayerInfo */
    char name[OA_KINGDOMS_PLAYER_NAME_BYTES];
    oa_ref32 units_begin; /* inclusive range of the seat's units */
    oa_ref32 units_end;
    uint8_t block_after_units_end[0x4]; /* carried with the seat */
    oa_ref32 extra_object;              /* ? a call is made when this is nonzero */
    uint32_t cleared_mark;              /* creation stores 0; a simulation step does not read it */
    oa_ref32 los_bytes;                 /* ? per-cell bytes, used when line of sight is on */
    uint32_t los_pitch;         /* ? a cell is rejected when x or y is not below this or los_rows */
    uint32_t los_rows;          /* ? the other bound of that test */
    uint32_t cleared_after_los; /* creation stores 0; a simulation step does not read it */
    uint32_t schedule_tick;     /* ? while this is at or before the simulation step, it advances by
                               OA_KINGDOMS_SCHEDULE_STEP */
    uint8_t block_after_schedule_tick[0xc]; /* carried with the seat */
    int32_t pos_tick; /* simulation step stored for a seat that is placing, or that has no placement
                         word */
    uint8_t seat_mark[OA_KINGDOMS_PLAYER_COUNT]; /* ? a byte stored per pair of seat indexes */
    uint8_t block_after_seat_mark[0xc];          /* carried with the seat */
    uint8_t
        sync_flag[OA_KINGDOMS_PLAYER_COUNT]; /* 1 stored per sending seat when the packet asks */
    uint8_t block_after_sync_flag[0xc];      /* carried with the seat */
    uint8_t
        sync_ack[OA_KINGDOMS_PLAYER_COUNT]; /* 1 stored per sending seat when both packet bytes are
                                                   nonzero */
    uint8_t block_after_sync_ack[0x2];      /* carried with the seat */
    uint32_t pos_d;                         /* tested against zero */
    /* Compared signed with zero. A walk widens it and uses (value + 5) / 6
     * as a count. */
    uint16_t unit_limit;
    uint8_t status;      /* creation stores 0; the simulation compares it with 1, 2 and 3 */
    uint8_t index;       /* creation stores 10; compared with OA_KINGDOMS_PLAYER_COUNT */
    uint8_t roster_flag; /* one byte stored per seat */
    uint8_t share_with[OA_KINGDOMS_PLAYER_COUNT]; /* ? nonzero: this seat shares with that seat */
    uint8_t block_after_share_with[0x15];         /* carried with the seat */
    oa_ref32 float_object;                        /* KingdomsPlayerPool */
} KingdomsPlayer;

/* Samples taken around the simulation step. Embedded in the match state.
 * Creation stores 1 in the first word and 0 in the second, zeroes a run of
 * words up to the accumulators, then zeroes the held slots. */
typedef struct KingdomsPhaseTimer {
    uint8_t block_before_sample[0x8]; /* carried; creation writes the two words described above */
    uint32_t sample_lo;               /* low half of the previous time sample */
    uint32_t sample_hi; /* high half of the same sample; the new sample replaces both */
    uint8_t block_after_sample[0x1ce0];                      /* carried with the phase timer */
    KingdomsPhaseSample accum[OA_KINGDOMS_PHASE_SLOT_COUNT]; /* one total per slot */
    uint8_t block_after_accum[0x4];                          /* carried; creation stores 0 */
    uint32_t sampling;    /* the step returns at once when this is 0 */
    uint32_t phase_marks; /* nonzero lets the step take samples */
    uint8_t
        block_after_phase_marks[0xc]; /* carried; creation stores 1 and -1 in the last two words */
    uint32_t held[OA_KINGDOMS_PHASE_SLOT_COUNT]; /* nonzero: that slot's sample is not added */
} KingdomsPhaseTimer;

/* The match state. One record per running match. Messages and seats sit
 * inline. The larger tables are referenced from it. */
typedef struct KingdomsGame {
    oa_ref32 build_date; /* build-date text stored when the match record is created */
    oa_ref32
        build_time; /* build-time text stored with it; a simulation step does not read either */
    uint8_t block_after_build_time[0x1c]; /* carried with the match record */
    KingdomsMessage messages[OA_KINGDOMS_MESSAGE_COUNT];
    uint8_t block_after_messages[0x4]; /* carried with the match record */
    KingdomsPlayer players[OA_KINGDOMS_PLAYER_RECORD_COUNT];
    uint8_t block_after_players[0x4];           /* carried with the match record */
    uint32_t loaded_ack[OA_KINGDOMS_ACK_COUNT]; /* 1 per seat once that seat has loaded */
    uint32_t roster_ack[OA_KINGDOMS_ACK_COUNT]; /* 1 per seat index below the walked count */
    uint8_t block_after_roster_ack[0x5c];       /* carried with the match record */
    oa_ref32 packet_buffer;                     /* the record currently being read */
    uint8_t block_after_packet_buffer[0x2];     /* carried with the match record */
    uint16_t ring_write; /* message-ring write cursor; wraps at the message count */
    uint16_t ring_read;  /* message-ring read cursor; wraps the same way */
    uint8_t local_seat;
    uint8_t periodic_seat;                    /* seat index compared with the seat being walked */
    uint8_t send_enable;                      /* OA_KINGDOMS_SEND_ENABLE; other bits are not read */
    uint8_t block_after_send_enable[0x11e0f]; /* carried with the match record */
    uint32_t alive_count;                     /* units whose alive bit is set */
    oa_ref32 unit_array_begin;                /* a unit address below this is rejected */
    oa_ref32 unit_array_end; /* a unit address above this is rejected; the bound is inclusive */
    uint8_t block_after_unit_array_end[0x4]; /* carried with the match record */
    oa_ref32 plot_buffer;                    /* ten-byte plot elements */
    uint8_t block_after_plot_buffer[0x4];    /* carried with the match record */
    int32_t plot_count;                      /* cleared, then one per plotted unit */
    uint8_t block_after_plot_count[0x2];     /* carried with the match record */
    int16_t plot_timer; /* decremented; OA_KINGDOMS_PLOT_TIMER_RESET when it falls below 1 */
    uint8_t plot_flags; /* OA_KINGDOMS_PLOT_TIMER_BIT gates plot_timer; other bits are not read */
    uint8_t block_after_plot_flags[0x3]; /* carried with the match record */
    oa_ref32 focus_unit; /* ? when set, and the unit is alive, its position is used */
    oa_ref32
        focus_point; /* ? when set, the position is the word at the start of what this points at */
    uint8_t block_after_focus_point[0x24]; /* carried with the match record */
    int32_t
        glide_x; /* ? moves toward glide_target_x by half the gap, or by OA_KINGDOMS_GLIDE_LIMIT */
    int32_t glide_y; /* ? the same, toward glide_target_y */
    int32_t glide_target_x;
    int32_t glide_target_y;
    uint8_t block_after_glide_target_y[0xc]; /* carried with the match record */
    uint32_t sweep_x;    /* ? the high half is passed on while sweep_timer is nonzero */
    int32_t sweep_y;     /* ? the middle word of that triple */
    uint32_t sweep_z;    /* ? the high half of this word is passed on with sweep_x */
    int16_t sweep_timer; /* decremented while nonzero */
    uint8_t block_after_sweep_timer[0x26a6]; /* carried with the match record */
    int32_t pending_count;                   /* decremented; the walk stops when it falls below 0 */
    oa_ref32 pending_list;                   /* indexed by pending_count */
    uint8_t block_after_pending_list[0x33];  /* carried with the match record */
    uint8_t loaded_gate;                     /* OA_KINGDOMS_LOADED_GATE_BIT */
    oa_ref32 mission;                        /* called through while players step */
    uint8_t block_after_mission[0x588];      /* carried with the match record */
    uint32_t copied_words[OA_KINGDOMS_PACKET_WORDS]; /* copied from a packet */
    uint8_t block_after_copied_words[0x4];           /* carried with the match record */
    uint32_t lookup_a;                               /* ? passed to the seat lookup */
    uint32_t lookup_b;                               /* ? passed to the seat lookup */
    uint8_t block_after_lookup_b[0x25c];             /* carried with the match record */
    KingdomsPhaseTimer phase_timer;
    uint8_t block_after_phase_timer[0x130];  /* carried with the match record */
    oa_ref32 active_object;                  /* ? called through */
    uint8_t block_after_active_object[0x10]; /* carried with the match record */
    oa_ref32 search_object; /* two bytes near the end of this object are read while players step */
    oa_ref32 feature_anim;  /* feature-animation records, OA_KINGDOMS_FEATURE_ANIM_COUNT of them */
    oa_ref32 feature_unit;  /* stored when the match record is created; a step does not read it */
    int32_t feature_cursor; /* walked while this is not -1; creation stores -1 */
    int32_t feature_index;  /* signed index, passed by address; creation stores -1 */
    uint32_t feature_mark;  /* creation stores 0; a simulation step does not read it */
    uint8_t block_after_feature_mark[0x8]; /* carried with the match record */
    int32_t screen_div_x;                  /* ? a screen coordinate is divided by this */
    int32_t screen_div_y;                  /* ? the other screen coordinate is divided by this */
    int32_t map_tiles_x;                   /* multiplied by map_tiles_y, and used as a stride */
    int32_t map_tiles_y; /* multiplied by map_tiles_x when a settings byte is nonzero */
    uint8_t block_after_map_tiles_y[0x20]; /* carried with the match record */
    int32_t wide_count; /* count of the wide records; an index that is not below it is rejected */
    int32_t min_wind;
    int32_t max_wind; /* a picked value is drawn from min_wind..max_wind */
    int32_t gravity;  /* subtracted from a feature-animation value; signed integer */
    uint8_t block_after_gravity[0xc];       /* carried with the match record */
    oa_ref32 wide_records;                  /* base of the wide records */
    uint8_t block_after_wide_records[0x14]; /* carried with the match record */
    oa_ref32
        sight_grid; /* word grid; the periodic seat's bit is tested when line of sight is off */
    uint8_t sight_limit; /* ? a signed value is compared with this byte times 65536 */
    uint8_t block_after_sight_limit[0x3f];    /* carried with the match record */
    int32_t tick_iterations;                  /* how many times the simulation step loops */
    uint8_t block_after_tick_iterations[0x8]; /* carried with the match record */
    /* Incremented by one each simulation step. Also compared unsigned,
     * including modulo 30 and modulo 3. */
    uint32_t sim_tick;
    uint8_t block_after_sim_tick[0x2];  /* carried with the match record */
    uint16_t pause_bit;                 /* OA_KINGDOMS_PAUSE_BIT; other bits kept */
    uint8_t block_after_pause_bit[0x8]; /* carried with the match record */
    oa_ref32 step_object;               /* ? called through while players step */
    uint32_t wind_next;                 /* a step returns while sim_tick is at or before this */
    uint8_t block_after_wind_next[0x4]; /* carried with the match record */
    int32_t wind_x;                     /* compared, signed, with the absolute value of wind_y */
    uint8_t block_after_wind_x[0x4];    /* carried with the match record */
    int32_t wind_y;
    int32_t wind_speed;                     /* tested against zero */
    int16_t wind_dir;                       /* a picked offset of half a turn is added */
    uint16_t wind_changed;                  /* OA_KINGDOMS_WIND_CHANGED_BIT */
    uint8_t block_after_wind_changed[0x18]; /* carried with the match record */
    int32_t match_phase;                    /* compared with 1, 2 and 3 */
    int32_t finish_code;                    /* ? tested equal to -1 */
    uint16_t link_flags; /* OA_KINGDOMS_LINK_LOCAL_LOST and OA_KINGDOMS_LINK_CLEARED */
    uint8_t block_after_link_flags[0x2]; /* carried; creation clears the first of these bytes */
} KingdomsGame;

#pragma pack(pop)

OA_ASSERT_SIZE(KingdomsPhaseSample, 0x8);
OA_ASSERT_OFFSET(KingdomsPhaseSample, low, 0x0);
OA_ASSERT_OFFSET(KingdomsPhaseSample, high, 0x4);

OA_ASSERT_SIZE(KingdomsMessage, 0x132);
OA_ASSERT_OFFSET(KingdomsMessage, text, 0x0);
OA_ASSERT_OFFSET(KingdomsMessage, tick, 0x12a);
OA_ASSERT_OFFSET(KingdomsMessage, code, 0x12e);
OA_ASSERT_OFFSET(KingdomsMessage, seat, 0x130);
OA_ASSERT_OFFSET(KingdomsMessage, tag, 0x131);

OA_ASSERT_SIZE(KingdomsMatchSettings, 0x25);
OA_ASSERT_OFFSET(KingdomsMatchSettings, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsMatchSettings, side, 0x4);
OA_ASSERT_OFFSET(KingdomsMatchSettings, monarch_death, 0x8);
OA_ASSERT_OFFSET(KingdomsMatchSettings, unit_modulus, 0xc);
OA_ASSERT_OFFSET(KingdomsMatchSettings, multi_timeout_secs, 0x10);
OA_ASSERT_OFFSET(KingdomsMatchSettings, random_start_locations, 0x14);
OA_ASSERT_OFFSET(KingdomsMatchSettings, los_on, 0x15);
OA_ASSERT_OFFSET(KingdomsMatchSettings, mapping_on, 0x16);
OA_ASSERT_OFFSET(KingdomsMatchSettings, can_drop_player, 0x17);
OA_ASSERT_OFFSET(KingdomsMatchSettings, allow_cheating, 0x18);
OA_ASSERT_OFFSET(KingdomsMatchSettings, disable_map_script, 0x19);
OA_ASSERT_OFFSET(KingdomsMatchSettings, option_low, 0x1a);
OA_ASSERT_OFFSET(KingdomsMatchSettings, option_high, 0x1b);
OA_ASSERT_OFFSET(KingdomsMatchSettings, crusades_balance, 0x1c);
OA_ASSERT_OFFSET(KingdomsMatchSettings, enemy_side, 0x1d);
OA_ASSERT_OFFSET(KingdomsMatchSettings, favorite_units, 0x21);

OA_ASSERT_SIZE(KingdomsPlayerInfo, 0x9c);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, block_before_colour, 0x0);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, colour, 0x86);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, host, 0x87);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, copied_word, 0x88);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, block_after_copied_word, 0x8a);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, version, 0x8c);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, stored_mark, 0x8e);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, stored_text, 0x8f);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, block_after_stored_text, 0x95);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, unit_modulus_low, 0x97);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, block_after_unit_modulus_low, 0x99);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, flags, 0x9a);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, flags_hi, 0x9b);

OA_ASSERT_SIZE(KingdomsPlayerPool, 0x190);
OA_ASSERT_OFFSET(KingdomsPlayerPool, level, 0x0);
OA_ASSERT_OFFSET(KingdomsPlayerPool, cap, 0x4);
OA_ASSERT_OFFSET(KingdomsPlayerPool, ratio, 0x8);
OA_ASSERT_OFFSET(KingdomsPlayerPool, produced, 0xc);
OA_ASSERT_OFFSET(KingdomsPlayerPool, spare_rate, 0x10);
OA_ASSERT_OFFSET(KingdomsPlayerPool, gate, 0x14);
OA_ASSERT_OFFSET(KingdomsPlayerPool, total, 0x18);
OA_ASSERT_OFFSET(KingdomsPlayerPool, spare_lo, 0x20);
OA_ASSERT_OFFSET(KingdomsPlayerPool, spare_hi, 0x24);
OA_ASSERT_OFFSET(KingdomsPlayerPool, spare, 0x28);

OA_ASSERT_SIZE(KingdomsPlayer, 0x110);
OA_ASSERT_OFFSET(KingdomsPlayer, occupied, 0x0);
OA_ASSERT_OFFSET(KingdomsPlayer, directplay_id, 0x4);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_directplay_id, 0x8);
OA_ASSERT_OFFSET(KingdomsPlayer, group, 0xc);
OA_ASSERT_OFFSET(KingdomsPlayer, records_applied, 0x10);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_records_applied, 0x14);
OA_ASSERT_OFFSET(KingdomsPlayer, clock_sample, 0x1c);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_clock_sample, 0x20);
OA_ASSERT_OFFSET(KingdomsPlayer, load_state, 0x4c);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_load_state, 0x4d);
OA_ASSERT_OFFSET(KingdomsPlayer, load_flag, 0x4e);
OA_ASSERT_OFFSET(KingdomsPlayer, player_info, 0x50);
OA_ASSERT_OFFSET(KingdomsPlayer, name, 0x54);
OA_ASSERT_OFFSET(KingdomsPlayer, units_begin, 0x74);
OA_ASSERT_OFFSET(KingdomsPlayer, units_end, 0x78);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_units_end, 0x7c);
OA_ASSERT_OFFSET(KingdomsPlayer, extra_object, 0x80);
OA_ASSERT_OFFSET(KingdomsPlayer, cleared_mark, 0x84);
OA_ASSERT_OFFSET(KingdomsPlayer, los_bytes, 0x88);
OA_ASSERT_OFFSET(KingdomsPlayer, los_pitch, 0x8c);
OA_ASSERT_OFFSET(KingdomsPlayer, los_rows, 0x90);
OA_ASSERT_OFFSET(KingdomsPlayer, cleared_after_los, 0x94);
OA_ASSERT_OFFSET(KingdomsPlayer, schedule_tick, 0x98);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_schedule_tick, 0x9c);
OA_ASSERT_OFFSET(KingdomsPlayer, pos_tick, 0xa8);
OA_ASSERT_OFFSET(KingdomsPlayer, seat_mark, 0xac);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_seat_mark, 0xb6);
OA_ASSERT_OFFSET(KingdomsPlayer, sync_flag, 0xc2);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_sync_flag, 0xcc);
OA_ASSERT_OFFSET(KingdomsPlayer, sync_ack, 0xd8);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_sync_ack, 0xe2);
OA_ASSERT_OFFSET(KingdomsPlayer, pos_d, 0xe4);
OA_ASSERT_OFFSET(KingdomsPlayer, unit_limit, 0xe8);
OA_ASSERT_OFFSET(KingdomsPlayer, status, 0xea);
OA_ASSERT_OFFSET(KingdomsPlayer, index, 0xeb);
OA_ASSERT_OFFSET(KingdomsPlayer, roster_flag, 0xec);
OA_ASSERT_OFFSET(KingdomsPlayer, share_with, 0xed);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_share_with, 0xf7);
OA_ASSERT_OFFSET(KingdomsPlayer, float_object, 0x10c);

OA_ASSERT_SIZE(KingdomsPhaseTimer, 0x1f0c);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, block_before_sample, 0x0);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, sample_lo, 0x8);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, sample_hi, 0xc);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, block_after_sample, 0x10);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, accum, 0x1cf0);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, block_after_accum, 0x1e48);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, sampling, 0x1e4c);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, phase_marks, 0x1e50);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, block_after_phase_marks, 0x1e54);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, held, 0x1e60);

OA_ASSERT_SIZE(KingdomsGame, 0x19f98);
OA_ASSERT_OFFSET(KingdomsGame, build_date, 0x0);
OA_ASSERT_OFFSET(KingdomsGame, build_time, 0x4);
OA_ASSERT_OFFSET(KingdomsGame, block_after_build_time, 0x8);
OA_ASSERT_OFFSET(KingdomsGame, messages, 0x24);
OA_ASSERT_OFFSET(KingdomsGame, block_after_messages, 0x2400);
OA_ASSERT_OFFSET(KingdomsGame, players, 0x2404);
OA_ASSERT_OFFSET(KingdomsGame, block_after_players, 0x2fb4);
OA_ASSERT_OFFSET(KingdomsGame, loaded_ack, 0x2fb8);
OA_ASSERT_OFFSET(KingdomsGame, roster_ack, 0x2fe0);
OA_ASSERT_OFFSET(KingdomsGame, block_after_roster_ack, 0x3008);
OA_ASSERT_OFFSET(KingdomsGame, packet_buffer, 0x3064);
OA_ASSERT_OFFSET(KingdomsGame, block_after_packet_buffer, 0x3068);
OA_ASSERT_OFFSET(KingdomsGame, ring_write, 0x306a);
OA_ASSERT_OFFSET(KingdomsGame, ring_read, 0x306c);
OA_ASSERT_OFFSET(KingdomsGame, local_seat, 0x306e);
OA_ASSERT_OFFSET(KingdomsGame, periodic_seat, 0x306f);
OA_ASSERT_OFFSET(KingdomsGame, send_enable, 0x3070);
OA_ASSERT_OFFSET(KingdomsGame, block_after_send_enable, 0x3071);
OA_ASSERT_OFFSET(KingdomsGame, alive_count, 0x14e80);
OA_ASSERT_OFFSET(KingdomsGame, unit_array_begin, 0x14e84);
OA_ASSERT_OFFSET(KingdomsGame, unit_array_end, 0x14e88);
OA_ASSERT_OFFSET(KingdomsGame, block_after_unit_array_end, 0x14e8c);
OA_ASSERT_OFFSET(KingdomsGame, plot_buffer, 0x14e90);
OA_ASSERT_OFFSET(KingdomsGame, block_after_plot_buffer, 0x14e94);
OA_ASSERT_OFFSET(KingdomsGame, plot_count, 0x14e98);
OA_ASSERT_OFFSET(KingdomsGame, block_after_plot_count, 0x14e9c);
OA_ASSERT_OFFSET(KingdomsGame, plot_timer, 0x14e9e);
OA_ASSERT_OFFSET(KingdomsGame, plot_flags, 0x14ea0);
OA_ASSERT_OFFSET(KingdomsGame, block_after_plot_flags, 0x14ea1);
OA_ASSERT_OFFSET(KingdomsGame, focus_unit, 0x14ea4);
OA_ASSERT_OFFSET(KingdomsGame, focus_point, 0x14ea8);
OA_ASSERT_OFFSET(KingdomsGame, block_after_focus_point, 0x14eac);
OA_ASSERT_OFFSET(KingdomsGame, glide_x, 0x14ed0);
OA_ASSERT_OFFSET(KingdomsGame, glide_y, 0x14ed4);
OA_ASSERT_OFFSET(KingdomsGame, glide_target_x, 0x14ed8);
OA_ASSERT_OFFSET(KingdomsGame, glide_target_y, 0x14edc);
OA_ASSERT_OFFSET(KingdomsGame, block_after_glide_target_y, 0x14ee0);
OA_ASSERT_OFFSET(KingdomsGame, sweep_x, 0x14eec);
OA_ASSERT_OFFSET(KingdomsGame, sweep_y, 0x14ef0);
OA_ASSERT_OFFSET(KingdomsGame, sweep_z, 0x14ef4);
OA_ASSERT_OFFSET(KingdomsGame, sweep_timer, 0x14ef8);
OA_ASSERT_OFFSET(KingdomsGame, block_after_sweep_timer, 0x14efa);
OA_ASSERT_OFFSET(KingdomsGame, pending_count, 0x175a0);
OA_ASSERT_OFFSET(KingdomsGame, pending_list, 0x175a4);
OA_ASSERT_OFFSET(KingdomsGame, block_after_pending_list, 0x175a8);
OA_ASSERT_OFFSET(KingdomsGame, loaded_gate, 0x175db);
OA_ASSERT_OFFSET(KingdomsGame, mission, 0x175dc);
OA_ASSERT_OFFSET(KingdomsGame, block_after_mission, 0x175e0);
OA_ASSERT_OFFSET(KingdomsGame, copied_words, 0x17b68);
OA_ASSERT_OFFSET(KingdomsGame, block_after_copied_words, 0x17bb8);
OA_ASSERT_OFFSET(KingdomsGame, lookup_a, 0x17bbc);
OA_ASSERT_OFFSET(KingdomsGame, lookup_b, 0x17bc0);
OA_ASSERT_OFFSET(KingdomsGame, block_after_lookup_b, 0x17bc4);
OA_ASSERT_OFFSET(KingdomsGame, phase_timer, 0x17e20);
OA_ASSERT_OFFSET(KingdomsGame, block_after_phase_timer, 0x19d2c);
OA_ASSERT_OFFSET(KingdomsGame, active_object, 0x19e5c);
OA_ASSERT_OFFSET(KingdomsGame, block_after_active_object, 0x19e60);
OA_ASSERT_OFFSET(KingdomsGame, search_object, 0x19e70);
OA_ASSERT_OFFSET(KingdomsGame, feature_anim, 0x19e74);
OA_ASSERT_OFFSET(KingdomsGame, feature_unit, 0x19e78);
OA_ASSERT_OFFSET(KingdomsGame, feature_cursor, 0x19e7c);
OA_ASSERT_OFFSET(KingdomsGame, feature_index, 0x19e80);
OA_ASSERT_OFFSET(KingdomsGame, feature_mark, 0x19e84);
OA_ASSERT_OFFSET(KingdomsGame, block_after_feature_mark, 0x19e88);
OA_ASSERT_OFFSET(KingdomsGame, screen_div_x, 0x19e90);
OA_ASSERT_OFFSET(KingdomsGame, screen_div_y, 0x19e94);
OA_ASSERT_OFFSET(KingdomsGame, map_tiles_x, 0x19e98);
OA_ASSERT_OFFSET(KingdomsGame, map_tiles_y, 0x19e9c);
OA_ASSERT_OFFSET(KingdomsGame, block_after_map_tiles_y, 0x19ea0);
OA_ASSERT_OFFSET(KingdomsGame, wide_count, 0x19ec0);
OA_ASSERT_OFFSET(KingdomsGame, min_wind, 0x19ec4);
OA_ASSERT_OFFSET(KingdomsGame, max_wind, 0x19ec8);
OA_ASSERT_OFFSET(KingdomsGame, gravity, 0x19ecc);
OA_ASSERT_OFFSET(KingdomsGame, block_after_gravity, 0x19ed0);
OA_ASSERT_OFFSET(KingdomsGame, wide_records, 0x19edc);
OA_ASSERT_OFFSET(KingdomsGame, block_after_wide_records, 0x19ee0);
OA_ASSERT_OFFSET(KingdomsGame, sight_grid, 0x19ef4);
OA_ASSERT_OFFSET(KingdomsGame, sight_limit, 0x19ef8);
OA_ASSERT_OFFSET(KingdomsGame, block_after_sight_limit, 0x19ef9);
OA_ASSERT_OFFSET(KingdomsGame, tick_iterations, 0x19f38);
OA_ASSERT_OFFSET(KingdomsGame, block_after_tick_iterations, 0x19f3c);
OA_ASSERT_OFFSET(KingdomsGame, sim_tick, 0x19f44);
OA_ASSERT_OFFSET(KingdomsGame, block_after_sim_tick, 0x19f48);
OA_ASSERT_OFFSET(KingdomsGame, pause_bit, 0x19f4a);
OA_ASSERT_OFFSET(KingdomsGame, block_after_pause_bit, 0x19f4c);
OA_ASSERT_OFFSET(KingdomsGame, step_object, 0x19f54);
OA_ASSERT_OFFSET(KingdomsGame, wind_next, 0x19f58);
OA_ASSERT_OFFSET(KingdomsGame, block_after_wind_next, 0x19f5c);
OA_ASSERT_OFFSET(KingdomsGame, wind_x, 0x19f60);
OA_ASSERT_OFFSET(KingdomsGame, block_after_wind_x, 0x19f64);
OA_ASSERT_OFFSET(KingdomsGame, wind_y, 0x19f68);
OA_ASSERT_OFFSET(KingdomsGame, wind_speed, 0x19f6c);
OA_ASSERT_OFFSET(KingdomsGame, wind_dir, 0x19f70);
OA_ASSERT_OFFSET(KingdomsGame, wind_changed, 0x19f72);
OA_ASSERT_OFFSET(KingdomsGame, block_after_wind_changed, 0x19f74);
OA_ASSERT_OFFSET(KingdomsGame, match_phase, 0x19f8c);
OA_ASSERT_OFFSET(KingdomsGame, finish_code, 0x19f90);
OA_ASSERT_OFFSET(KingdomsGame, link_flags, 0x19f94);
OA_ASSERT_OFFSET(KingdomsGame, block_after_link_flags, 0x19f96);

/* Fields that live inside an embedded record, pinned on the match state as
 * well as on that record. */
OA_ASSERT_OFFSET(KingdomsGame, phase_timer.sample_lo, 0x17e28);
OA_ASSERT_OFFSET(KingdomsGame, phase_timer.sample_hi, 0x17e2c);
OA_ASSERT_OFFSET(KingdomsGame, phase_timer.accum, 0x19b10);
OA_ASSERT_OFFSET(KingdomsGame, phase_timer.sampling, 0x19c6c);
OA_ASSERT_OFFSET(KingdomsGame, phase_timer.phase_marks, 0x19c70);
OA_ASSERT_OFFSET(KingdomsGame, phase_timer.held, 0x19c80);

OA_KINGDOMS_END

#endif

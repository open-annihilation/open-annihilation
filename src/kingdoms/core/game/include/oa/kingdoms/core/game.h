// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/* Kingdoms match records: the match state, its message ring and seats, the
 * match settings, and the per-seat blocks a seat points at.
 *
 * Every record is packed. Each record's size and each field's offset are
 * pinned. The header compiles as C11 and as C++20. In C++ the types live in
 * namespace oa::kingdoms. The struct tags carry a Kingdoms prefix, so one
 * program can include both games' records. Fields hold the stored
 * little-endian values.
 *
 * A reference to another record is a 32-bit slot. A block between named
 * fields is bytes the engine carries with the record. A '?' at the start
 * of a comment marks a tentative name.
 */
#ifndef OA_KINGDOMS_CORE_GAME_H
#define OA_KINGDOMS_CORE_GAME_H

#include "oa/base/layout.h"

#include <stdint.h>

/* This header does not include the other game. The size and offset checks
 * come from the shared layout header, so a translation unit that includes
 * both games sees one definition. */
#ifdef __cplusplus
#define OA_KINGDOMS_BEGIN                                                                          \
    namespace oa {                                                                                 \
    namespace kingdoms {
#define OA_KINGDOMS_END                                                                            \
    }                                                                                              \
    }
#else
#define OA_KINGDOMS_BEGIN
#define OA_KINGDOMS_END
#endif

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
#define OA_KINGDOMS_PHASE_HISTORY_ROWS 20
#define OA_KINGDOMS_PHASE_ROW_SAMPLES 44

/* Bytes of the short text stored in a seat's info block. */
#define OA_KINGDOMS_INFO_TEXT_BYTES 6

/* Thirty samples of a seat's pool. The window figures use the older
 * twenty-nine: the level figure is their average, and the produced and
 * requested figures are that sum scaled by 30/29. */
#define OA_KINGDOMS_POOL_SAMPLE_COUNT 30

/* Side is clamped to this domain. A value above the fold threshold is stored
 * as the folded value. EnemySide uses the same rule. */
#define OA_KINGDOMS_SIDE_MIN 0
#define OA_KINGDOMS_SIDE_MAX 7
#define OA_KINGDOMS_SIDE_FOLD_ABOVE 3
#define OA_KINGDOMS_SIDE_FOLDED 7

/* MonarchDeath. */
#define OA_KINGDOMS_MONARCH_DEATH_OFF 0
#define OA_KINGDOMS_MONARCH_DEATH_ON 1

/* Unit modulus and favorite units share a ceiling and a floor. The ceiling is
 * the highest unit limit Settings offers. The original game holds every unit
 * limit, one a network host sends included, to its own maximum. The timeout
 * is in seconds. */
#define OA_KINGDOMS_UNIT_MODULUS_MIN 20
#define OA_KINGDOMS_UNIT_MODULUS_MAX 1500
#define OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX 500
#define OA_KINGDOMS_FAVORITE_UNITS_MIN 20
#define OA_KINGDOMS_FAVORITE_UNITS_MAX OA_KINGDOMS_UNIT_MODULUS_MAX
#define OA_KINGDOMS_TIMEOUT_SECS_MIN 30
#define OA_KINGDOMS_TIMEOUT_SECS_MAX 150

/* The refresh countdown is stored back to this when it falls below 1. */
#define OA_KINGDOMS_REFRESH_TIMER_RESET 90

/* A view step is clamped to this many map units either way. */
#define OA_KINGDOMS_VIEW_LIMIT 320

/* Bytes of the network session embedded in the match state. The network
 * records lay those bytes out. */
#define OA_KINGDOMS_SESSION_BYTES 0x58c

/* Side records stored inline. side_count is how many were read. */
#define OA_KINGDOMS_SIDE_SLOT_COUNT 16
#define OA_KINGDOMS_SIDE_TEXT_BYTES 0x20
#define OA_KINGDOMS_SIDE_PREFIX_BYTES 4

/* Sound slots. sound_count is how many are filled. */
#define OA_KINGDOMS_SOUND_SLOT_COUNT 1024
#define OA_KINGDOMS_SOUND_NAME_BYTES 0x20

/* Music track names stored with the match. */
#define OA_KINGDOMS_MUSIC_TRACK_COUNT 32
#define OA_KINGDOMS_MUSIC_TRACK_BYTES 0x104

/* Directory text stored with the match. */
#define OA_KINGDOMS_DIR_BYTES 0x100

/* A seat's schedule advances by this many simulation steps. */
#define OA_KINGDOMS_SCHEDULE_STEP 30

/* Feature-animation records the match allocates. */
#define OA_KINGDOMS_FEATURE_ANIM_COUNT 2048

/* Game.send_enable bit: the match sends. */
#define OA_KINGDOMS_SEND_ENABLE 0x01u

/* Game.refresh_gate bit: the refresh countdown runs. */
#define OA_KINGDOMS_REFRESH_GATE_BIT 0x01u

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

/* Ticks added when a local outcome is noticed. finish_clock stores the
 * clock plus this. The local-lost link bit is set once the clock passes
 * that sample. */
#define OA_KINGDOMS_FINISH_DELAY 90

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
#define OA_KINGDOMS_INFO_HI_PASSWORD 0x04u /* a joiner is asked for the password */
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
    char map_name[129]; /* the host's map, empty for a guest */
    uint8_t block_after_map_name[3];
    uint8_t lobby_role; /* 1 for a playing seat */
    uint8_t side;       /* index of the side whose commander starts for this seat */
    uint8_t colour;
    uint8_t host;         /* nonzero: colour and machine-group updates are applied */
    uint16_t copied_word; /* ? stored from the match setup; a simulation step does not read it */
    uint8_t block_after_copied_word[0x2];          /* carried with the info block */
    uint16_t version;                              /* stored when the info block is created */
    uint8_t stored_mark;                           /* ? stored when the info block is created */
    char stored_text[OA_KINGDOMS_INFO_TEXT_BYTES]; /* ? copied when the info block is created */
    uint8_t block_after_stored_text[0x2];          /* carried with the info block */
    uint16_t unit_modulus_low;                     /* low half of the match's unit modulus */
    uint8_t session_flags; /* player count in the low nibble, session and ready bits above */
    uint8_t flags;         /* OA_KINGDOMS_INFO_* */
    uint8_t flags_hi;      /* OA_KINGDOMS_INFO_HI_* */
} KingdomsPlayerInfo;

/* One slot of a seat's pool window: the level, what was produced, and what
 * was asked for. Thirty of these follow the named pool values. */
typedef struct KingdomsPoolSample {
    float level;
    float produced;
    float requested;
} KingdomsPoolSample;

/* The pool a seat's float_object slot points at. The first ten seats get
 * one. The absent seat does not. Creation zeroes every word, then stores 1
 * in cap. */
typedef struct KingdomsPlayerPool {
    float level; /* ? rises with production and is kept from passing cap */
    float cap;   /* 1 at creation; replaced by the production sum when that sum is above a small
                    threshold, otherwise left at 1 */
    float ratio; /* ? level over the scaled production, or 1 when level is at least that product */
    float produced; /* ? accumulates the same term as level */
    /* Amount asked of the pool during the tick: the full cost of building
     * and repair work, and what the seat gave to another seat. The sample
     * step copies it into the newest sample, then stores 0. */
    float requested;
    float gate;   /* ? when this is above a small threshold, the added term is zero */
    double total; /* ? accumulates the same term as level */
    /* Running total of what the clamp removed from level: the excess above
     * cap is added, and a level below zero is added as it stands, which
     * lowers the total. */
    double wasted;
    /* The window figures use the older twenty-nine samples. Only the level
     * figure is an average. Produced and requested are the same sum scaled
     * by 30/29. The sample step writes the newest in the last slot. */
    KingdomsPoolSample samples[OA_KINGDOMS_POOL_SAMPLE_COUNT];
} KingdomsPlayerPool;

/* One seat. Eleven are constructed. Ten are walked. Index 10 is the record
 * a missing player resolves to, and creation stores 10 in index. */
typedef struct KingdomsPlayer {
    uint32_t occupied;      /* nonzero while the seat is in use; creation stores 0 */
    uint32_t directplay_id; /* network identifier of the seat */
    uint8_t block_after_directplay_id[0x4]; /* carried with the seat */
    uint32_t group;                         /* stored from a byte */
    uint32_t
        records_applied;   /* ? records accepted for the seat; the walked seats are cleared first */
    int32_t clock_delta;   /* clock adjustment stored for the seat */
    uint32_t body_tick;    /* simulation step stored for the seat */
    uint32_t clock_sample; /* ? a clock sample, in milliseconds */
    uint8_t block_after_clock_sample[0x4]; /* carried with the seat */
    /* Last setup checksum sent to this seat, indexed by sending seat. */
    uint32_t setup_checksums[OA_KINGDOMS_PLAYER_COUNT];
    uint8_t load_state;   /* stored from the load record */
    uint8_t send_block;   /* when set, a placement record is not applied */
    uint16_t load_flag;   /* OA_KINGDOMS_LOAD_MARK merged in; other bits kept */
    oa_ref32 player_info; /* KingdomsPlayerInfo */
    char name[OA_KINGDOMS_PLAYER_NAME_BYTES];
    oa_ref32 units_begin; /* inclusive range of the seat's units */
    oa_ref32 units_end;
    uint8_t block_after_units_end[0x4]; /* carried with the seat */
    oa_ref32 squad_group;               /* ? grouping of this seat's squads */
    oa_ref32 squads;                    /* per-seat squad table */
    oa_ref32 los_bytes;                 /* ? per-cell bytes, used when line of sight is on */
    uint32_t los_pitch; /* ? a cell is rejected when x or y is not below this or los_rows */
    uint32_t los_rows;  /* ? the other bound of that test */
    /* Byte length of los_bytes: half the map each way, rounded up to a
     * multiple of eight. The sight fill walks this many bytes. Creation
     * stores 0. */
    uint32_t los_size;
    uint32_t
        schedule_tick; /* ? while this is at or before the simulation step, it advances by OA_KINGDOMS_SCHEDULE_STEP */
    /* WinLoseTime, initially the match tick */
    uint32_t win_lose_tick;
    uint16_t kills;  /* enemy units this player destroyed; read as signed, so a value above
                        32767 is negative */
    uint16_t losses; /* this player's units destroyed; read as signed the same way */
    uint32_t score;  /* the experience of the enemy units this player destroyed */
    int32_t
        pos_tick; /* simulation step stored for a seat that is placing, or that has no placement word */
    uint8_t allied
        [OA_KINGDOMS_PLAYER_RECORD_COUNT]; /* one alliance byte per seat; this seat's own byte is set */
    uint8_t block_after_allied[0xb];       /* carried with the seat */
    /* Placement marks use the stored seat index, including the creation index 10. */
    uint8_t sync_flag[OA_KINGDOMS_PLAYER_RECORD_COUNT];   /* the sender requested a reply */
    uint8_t apply_block[OA_KINGDOMS_PLAYER_RECORD_COUNT]; /* hold the sender's placement */
    uint8_t sync_ack[OA_KINGDOMS_PLAYER_RECORD_COUNT];    /* both acknowledgement bytes were set */
    uint8_t units_live;   /* ? set when the seat is filled; placement then walks the unit range */
    uint32_t units_built; /* units placed for this player, features left out; tested against zero */
    /* Compared signed with zero. A walk widens it and uses (value + 5) / 6
     * as a count. */
    uint16_t unit_limit;
    uint8_t status;      /* creation stores 0; the simulation compares it with 1, 2 and 3 */
    uint8_t index;       /* creation stores 10; compared with OA_KINGDOMS_PLAYER_COUNT */
    uint8_t roster_flag; /* one byte stored per seat */
    uint8_t share_with[OA_KINGDOMS_PLAYER_COUNT];  /* ? nonzero: this seat shares with that seat */
    uint8_t team_seat[OA_KINGDOMS_PLAYER_COUNT];   /* ? one byte per seat on the same team */
    uint8_t team_follow[OA_KINGDOMS_PLAYER_COUNT]; /* second row of team marks */
    uint8_t block_after_team_seat[1];              /* carried with the seat */
    oa_ref32 float_object;                         /* KingdomsPlayerPool */
} KingdomsPlayer;

/* Samples taken around the simulation step. Embedded in the match state.
 * Creation stores 1 in the cycle total's low half and 0 in its high half,
 * zeroes the history rows, the calibration and sampling words, stores 1 as
 * the sample count and -1 as the sample index, then zeroes the held slots. */
typedef struct KingdomsPhaseTimer {
    uint32_t cycles_lo; /* cycles counted in one measured second, low half */
    uint32_t cycles_hi; /* high half of the same total */
    uint32_t sample_lo; /* previous time sample, low half first */
    uint32_t sample_hi;
    uint32_t sum_lo; /* total of the slots at the last roll, low half */
    uint32_t sum_hi; /* high half of the same total */
    KingdomsPhaseSample published[OA_KINGDOMS_PHASE_SLOT_COUNT]; /* each slot's last rolled total */
    /* each slot's share at each roll, newest row last; the last column is the sum's share */
    KingdomsPhaseSample history[OA_KINGDOMS_PHASE_HISTORY_ROWS][OA_KINGDOMS_PHASE_ROW_SAMPLES];
    KingdomsPhaseSample accum[OA_KINGDOMS_PHASE_SLOT_COUNT]; /* one total per slot */
    uint32_t calibrated;  /* nonzero once the cycle total has been measured */
    uint32_t sampling;    /* the step returns at once when this is 0 */
    uint32_t phase_marks; /* nonzero lets the step take samples */
    uint32_t gap;         /* carried with the timer; no step reads it */
    int32_t sample_count; /* steps from one roll to the next */
    int32_t sample_index; /* steps since the last roll; a roll sets it to 0 */
    uint32_t held[OA_KINGDOMS_PHASE_SLOT_COUNT]; /* nonzero: that slot's sample is not added */
} KingdomsPhaseTimer;

/* One side. Sixteen sit inline in the match state. side_count is how many
 * of them were read. */
typedef struct KingdomsSide {
    char name[OA_KINGDOMS_SIDE_TEXT_BYTES];         /* side name, also used as the movie name */
    char nameprefix[OA_KINGDOMS_SIDE_PREFIX_BYTES]; /* short prefix of the side name */
    char commander[OA_KINGDOMS_SIDE_TEXT_BYTES];    /* commander name */
    char god[OA_KINGDOMS_SIDE_TEXT_BYTES];          /* god name */
    char musictracks[OA_KINGDOMS_SIDE_TEXT_BYTES];  /* first character of each music-track token */
    char underattack_sound
        [OA_KINGDOMS_SIDE_TEXT_BYTES]; /* sound played while the side is under attack */
    float underattack_delay;           /* seconds before that sound may play again */
    oa_ref32 palette;                  /* side palette */
    oa_ref32 build_palette;            /* palette used while building, when one was given */
    oa_ref32 shade_file;               /* shade table opened from the palette */
    oa_ref32 blue_file;                /* blue table opened from the palette */
    oa_ref32 alpha_file;               /* alpha table opened from the palette */
    int32_t side_index;                /* the side's number */
    uint32_t fog_color;                /* fog colour */
    oa_ref32 release_ptr;   /* ? released when the side is torn down; side load does not store it */
    oa_ref32 logo;          /* side logo */
    oa_ref32 stone;         /* stone picture */
    oa_ref32 frozen;        /* frozen picture */
    oa_ref32 build_sparkle; /* sparkle shown while building */
    oa_ref32 resurrect_sparkle; /* sparkle shown when a unit returns */
    oa_ref32 nimbus;            /* nimbus picture */
} KingdomsSide;

/* The match state. One record per running match. Messages, seats, sides,
 * sounds and music sit inline. The unit and feature tables are referenced
 * from it. The network session is one block; the network records lay it out. */
typedef struct KingdomsGame {
    oa_ref32 build_date; /* build-date text stored when the match record is created */
    oa_ref32
        build_time;   /* build-time text stored with it; a simulation step does not read either */
    oa_ref32 display; /* display object */
    oa_ref32 window;  /* window handle */
    oa_ref32 object_cache;                 /* object cache */
    uint8_t block_after_object_cache[0x4]; /* carried with the match record */
    oa_ref32 temp_xform_pts;               /* temporary transformed points */
    oa_ref32 temp_projected_pts;           /* temporary projected points */
    oa_ref32 assem_pts;                    /* assembled points */
    KingdomsMessage messages[OA_KINGDOMS_MESSAGE_COUNT];
    uint32_t ping_stamp; /* compared with the clock, then advanced */
    KingdomsPlayer players[OA_KINGDOMS_PLAYER_RECORD_COUNT];
    uint32_t shared_machines; /* nonzero when two active seats share a machine group */
    uint32_t loaded_ack[OA_KINGDOMS_ACK_COUNT]; /* 1 per seat once that seat has loaded */
    uint32_t roster_ack[OA_KINGDOMS_ACK_COUNT]; /* 1 per seat index below the walked count */
    uint8_t block_after_roster_ack[0x58];       /* carried with the match record */
    uint32_t receive_capacity; /* bytes the receive buffer can hold; rewritten when it grows */
    oa_ref32 packet_buffer;    /* the record currently being read */
    uint16_t player_count;     /* ? number of players written into the scenario summary */
    uint16_t ring_write;       /* message-ring write cursor; wraps at the message count */
    uint16_t ring_read;        /* message-ring read cursor; wraps the same way */
    uint8_t local_seat;
    uint8_t periodic_seat;                 /* seat index compared with the seat being walked */
    uint8_t send_enable;                   /* OA_KINGDOMS_SEND_ENABLE; other bits are not read */
    uint8_t block_after_send_enable[0x1];  /* carried with the match record */
    uint8_t startup_done;                  /* ? set when startup finishes */
    uint8_t block_after_startup_done[0x1]; /* carried with the match record */
    int32_t side_count;                    /* how many side records were read */
    KingdomsSide sides[OA_KINGDOMS_SIDE_SLOT_COUNT];
    int32_t
        sound_count; /* how many sound slots are filled; a new entry is refused at the slot count */
    oa_ref32 sound_handle[OA_KINGDOMS_SOUND_SLOT_COUNT]; /* played sound for each slot */
    char sound_key[OA_KINGDOMS_SOUND_SLOT_COUNT]
                  [OA_KINGDOMS_SOUND_NAME_BYTES]; /* name compared when a sound is looked up */
    char sound_name[OA_KINGDOMS_SOUND_SLOT_COUNT]
                   [OA_KINGDOMS_SOUND_NAME_BYTES]; /* file name stored for each sound */
    int16_t units_per_player; /* compared with a seat's unit limit when a unit is placed */
    uint8_t block_after_units_per_player[0x2]; /* carried with the match record */
    uint32_t alive_count;                      /* units whose alive bit is set */
    oa_ref32 unit_array_begin;                 /* a unit address below this is rejected */
    oa_ref32 unit_array_end; /* a unit address above this is rejected; the bound is inclusive */
    oa_ref32 hot_ids;        /* ? identifiers tried when the plot search misses */
    oa_ref32 plot_buffer;    /* ten-byte plot elements */
    int32_t hot_index;       /* ? how many of those identifiers are walked */
    int32_t plot_count;      /* cleared, then one per plotted unit */
    uint8_t block_after_plot_count[0x2]; /* carried with the match record */
    int16_t refresh_timer; /* decremented; OA_KINGDOMS_REFRESH_TIMER_RESET when it falls below 1 */
    uint8_t
        refresh_gate; /* OA_KINGDOMS_REFRESH_GATE_BIT gates refresh_timer; other bits are not read */
    uint8_t block_after_refresh_gate[0x3]; /* carried with the match record */
    oa_ref32 focus_unit;   /* ? when set, and the unit is alive, its position is used */
    oa_ref32 focus_object; /* ? when set, the pointed record supplies the camera focus */
    uint8_t block_after_focus_object[0x24]; /* carried with the match record */
    int32_t
        view_x; /* ? camera x; moves toward view_target_x by half the gap, or by OA_KINGDOMS_VIEW_LIMIT */
    int32_t view_y;          /* ? camera y; the same, toward view_target_y */
    int32_t view_target_x;   /* ? target of view_x */
    int32_t view_target_y;   /* ? target of view_y */
    int32_t shake_duration;  /* number of ticks at the start of the shake */
    int32_t shake_remaining; /* ticks left */
    int32_t shake_amplitude; /* full span in pixels on both axes */
    uint32_t hold_x;         /* world position copied from the focus object when it is released */
    /* Copied with hold_x. Kept signed: the camera shifts it arithmetically. */
    int32_t hold_y;
    uint32_t hold_z; /* copied with hold_x; while view_hold counts down the camera uses the triple
                        like a unit position */
    int16_t
        view_hold; /* countdown; while nonzero the hold position is used and this is decremented */
    uint8_t shake_enabled;                  /* cleared on the first tick without remaining shake */
    uint8_t block_after_shake_enabled[0x5]; /* carried with the match record */
    oa_ref32 input_block; /* ? input record; one byte of it skips orders and the camera */
    uint8_t block_after_input_block[0x84]; /* carried with the match record */
    char music_track[OA_KINGDOMS_MUSIC_TRACK_COUNT]
                    [OA_KINGDOMS_MUSIC_TRACK_BYTES]; /* one track name per slot */
    uint8_t block_after_music_track[0x400];          /* carried with the match record */
    oa_ref32 gameart_pcx;                            /* game-art picture */
    oa_ref32 cursors_pcx;                            /* cursor picture sheet */
    oa_ref32 fx_pcx;                                 /* effect picture sheet */
    oa_ref32 colorlogos_pcx;                         /* coloured side logos */
    oa_ref32 radar_tile_pixels;                      /* pixel storage for the radar tile */
    uint8_t block_after_radar_tile_pixels[0x3c];     /* carried with the match record */
    oa_ref32 fx_black_texture;                       /* opaque black for shaded rectangles */
    oa_ref32 fx_white_texture;                       /* opaque white for effect markers */
    oa_ref32 weapon_up;                              /* weapon picture, raised */
    oa_ref32 weapon_down;                            /* weapon picture, pressed */
    oa_ref32 weapon_disabled;                        /* weapon picture, unavailable */
    oa_ref32 weapon_selected;                        /* weapon picture, selected */
    uint8_t block_after_weapon_selected[0x30];       /* carried with the match record */
    oa_ref32 fx_bigsmoke;                            /* large smoke */
    oa_ref32 fx_smoke;                               /* smoke */
    oa_ref32 fx_flame;                               /* flame */
    uint8_t block_after_fx_flame[0xc];               /* carried with the match record */
    oa_ref32 fx_radiance02;                          /* radiance, second */
    oa_ref32 fx_radiance03;                          /* radiance, third */
    oa_ref32 fx_radiance04;                          /* radiance, fourth */
    oa_ref32 fx_nobuild;                             /* marker shown where building is refused */
    oa_ref32 fx_mindspin;                            /* effect used when a unit is picked up */
    oa_ref32 fx_transswirl;                /* effect used for the other unit of that pickup */
    oa_ref32 fx_purpledeath;               /* purple death effect */
    oa_ref32 fx_purpledeath_b;             /* second purple death effect */
    oa_ref32 fx_pillar;                    /* pillar of light */
    oa_ref32 fx_blue_fire;                 /* blue fire */
    oa_ref32 fx_diesel_flame;              /* diesel flame */
    oa_ref32 fx_steam;                     /* steam */
    uint8_t block_after_fx_steam[0x4];     /* carried with the match record */
    oa_ref32 cursor_attack;                /* attack cursor */
    oa_ref32 cursor_airstrike;             /* airstrike cursor */
    oa_ref32 cursor_toofar;                /* out-of-range cursor */
    oa_ref32 cursor_capture;               /* capture cursor */
    oa_ref32 cursor_defend;                /* defend cursor */
    oa_ref32 cursor_repair;                /* repair cursor */
    oa_ref32 cursor_patrol;                /* patrol cursor */
    oa_ref32 cursor_pickup;                /* pickup cursor */
    oa_ref32 cursor_teleport;              /* teleport cursor */
    oa_ref32 cursor_revive;                /* revive cursor */
    oa_ref32 cursor_reclaim;               /* reclaim cursor */
    oa_ref32 cursor_load;                  /* load cursor */
    oa_ref32 cursor_unload;                /* unload cursor */
    oa_ref32 cursor_move;                  /* move cursor */
    oa_ref32 cursor_select;                /* select cursor */
    oa_ref32 cursor_findsite;              /* find-site cursor */
    oa_ref32 cursor_red;                   /* red cursor */
    oa_ref32 cursor_grn;                   /* green cursor */
    oa_ref32 cursor_normal;                /* normal cursor */
    oa_ref32 cursor_hourglass;             /* waiting cursor */
    oa_ref32 cursor_path;                  /* path cursor */
    uint8_t block_after_cursor_path[0x58]; /* carried with the match record */
    int32_t texture_count;                 /* texture file count less the team logos */
    oa_ref32 texture_list;                 /* per-match list of texture archive references */
    int32_t anim_play_count;               /* how many animation-playback objects the list holds */
    oa_ref32 anim_play_list; /* the list; shutdown calls each from last to first, then both are
                                cleared */
    uint8_t block_after_anim_play_list[0x10]; /* carried with the match record */
    int32_t unit_def_count;                   /* a definition index at or above this is rejected */
    uint32_t type_id_bits;                    /* bit width of a unit type id */
    uint32_t reload_unit_defs;                /* rebuild the unit table on next load */
    oa_ref32 unit_defs;                       /* unit definitions; not inline */
    uint8_t block_after_unit_defs[0x8];       /* carried with the match record */
    uint8_t start_percent;                    /* ? progress shown while the match starts */
    uint8_t texture_percent;                  /* progress while opening unit textures */
    uint8_t load_percent;                     /* ? progress shown while the match loads */
    uint8_t map_load_percent;                 /* terrain file and map setup */
    uint8_t terrain_load_percent;             /* sections and graphic cells */
    uint8_t plot_load_percent;                /* plots and map features */
    uint8_t unit_load_percent;                /* loading unit definitions */
    uint8_t wreck_load_percent;               /* linking feature replacements */
    uint8_t path_setup_percent;               /* movement class grids */
    uint8_t block_after_path_setup[2];        /* carried with the match record */
    uint8_t loaded_gate;                      /* OA_KINGDOMS_LOADED_GATE_BIT */
    oa_ref32 mission;                         /* called through while players step */
    int32_t mouse_x;                     /* horizontal position from the latest mouse message */
    int32_t mouse_y;                     /* vertical position from the latest mouse message */
    uint32_t mouse_keys;                 /* buttons and modifiers from the latest mouse message */
    uint8_t block_after_mouse_keys[0x4]; /* carried with the match record */
    uint32_t mouse_msg;                  /* identifier of the latest mouse message */
    uint8_t block_after_mouse_msg[0x8];  /* carried with the match record */
    int32_t drag_x0;                     /* ? first corner, horizontal, before and after it snaps */
    int32_t drag_z0;                     /* ? first corner, height */
    int32_t drag_y0;                     /* ? first corner, vertical */
    int32_t drag_x1;                     /* ? second corner, horizontal */
    int32_t drag_z1;                     /* ? second corner, height */
    int32_t drag_y1;                     /* ? second corner, vertical */
    int32_t point_x;                     /* ? target horizontal position before it snaps */
    int32_t point_z;                     /* ? target height */
    int32_t point_y;                     /* ? target vertical position before it snaps */
    uint32_t click_clock;                /* ? clock sample taken when a drag starts */
    uint16_t hover_unit;                 /* unit under the cursor; indexes the unit array */
    uint16_t hover_feature; /* feature under the cursor; the top of the range means none */
    uint8_t block_after_hover_feature[0x4]; /* carried with the match record */
    uint8_t order_mode;                     /* ? selects how a command is issued */
    uint16_t order_def;                     /* ? unit definition whose footprint the drag uses */
    uint8_t block_after_order_def[0x4];     /* carried with the match record */
    uint32_t command_flags;                 /* ? placement result and the bits that select a move */
    uint8_t block_after_command_flags[0x31]; /* carried with the match record */
    uint8_t session
        [OA_KINGDOMS_SESSION_BYTES]; /* network session; the network records lay these bytes out */
    uint8_t block_after_session[0x14];     /* carried with the match record */
    char base_dir[OA_KINGDOMS_DIR_BYTES];  /* ? directory prefix for screenshots and recordings */
    char movie_dir[OA_KINGDOMS_DIR_BYTES]; /* ? directory the recording frames are written under */
    int32_t movie_index;                   /* ? next recording frame; nonzero while recording */
    int32_t movie_rate;                    /* ? simulation steps between recorded pictures */
    uint32_t movie_due;                 /* ? simulation step at which the next picture is written */
    uint8_t block_after_movie_due[0xc]; /* carried with the match record */
    KingdomsPhaseTimer phase_timer;
    uint8_t block_after_phase_timer[0x100];   /* carried with the match record */
    oa_ref32 mission_script;                  /* ? script run between missions, then cleared */
    uint8_t block_after_mission_script[0x24]; /* carried with the match record */
    float map_x;              /* ? map origin; read both as a whole number and as a fraction */
    float map_y;              /* ? the other map origin; one reader uses half of it */
    oa_ref32 seat_objects;    /* ten lists, one per seat, of objects a step updates and drops when
                              they finish */
    oa_ref32 mission_object;  /* ? called through from the mission */
    oa_ref32 sort_unit_list;  /* unit references by visible row */
    oa_ref32 sort_indices;    /* first entry per row */
    oa_ref32 sort_line_count; /* number of entries per row */
    oa_ref32 ai_search;     /* search state, including the touched-map grid; two trailing bytes gate
                           how many seats a step advances */
    oa_ref32 feature_anim;  /* feature-animation records, OA_KINGDOMS_FEATURE_ANIM_COUNT of them */
    oa_ref32 feature_unit;  /* stored when the match record is created; a step does not read it */
    int32_t feature_index;  /* walk index; the walk stops at -1; creation stores -1 */
    int32_t feature_slot;   /* signed index, passed by address; creation stores -1 */
    uint32_t feature_extra; /* creation stores 0; read when a feature slot is unlinked */
    int32_t map_pixels_x;   /* map width in world units */
    int32_t map_pixels_y;   /* map height in world units */
    int32_t screen_div_x;   /* ? a screen coordinate is divided by this */
    int32_t screen_div_y;   /* ? the other screen coordinate is divided by this */
    int32_t map_tiles_x;    /* multiplied by map_tiles_y, and used as a stride */
    int32_t map_tiles_y;    /* multiplied by map_tiles_x when a settings byte is nonzero */
    int32_t map_bits_x;     /* bits for signed map columns */
    int32_t map_bits_y;     /* bits for signed map rows */
    int32_t view_columns;   /* visible columns in 16-pixel cells */
    int32_t view_rows;      /* visible rows in 16-pixel cells */
    int32_t view_tile_columns; /* visible columns in 32-pixel tiles */
    int32_t view_tile_rows;    /* visible rows in 32-pixel tiles */
    int32_t sort_columns;      /* unit sort stride, including the margin */
    int32_t sort_rows;         /* unit sort row count, including the margin */
    int32_t
        feature_def_count; /* count of the feature definitions; an index that is not below it is rejected */
    int32_t min_wind;
    int32_t max_wind;           /* a picked value is drawn from min_wind..max_wind */
    int32_t gravity;            /* subtracted from a feature-animation value; signed integer */
    float tidal_strength;       /* strength of the tide */
    oa_ref32 minimap;           /* indexed map picture */
    oa_ref32 full_screen_radar; /* large indexed map picture */
    oa_ref32 feature_defs;      /* base of the feature-definition records */
    oa_ref32 feature_palette;   /* picture colours for the mission's features */
    uint8_t block_after_feature_palette[4]; /* carried with the match record */
    oa_ref32 feature_shade;                 /* feature darkening table */
    oa_ref32 feature_blue;                  /* feature underwater table */
    oa_ref32 feature_alpha;                 /* feature blending table */
    oa_ref32
        sight_grid;    /* word grid; the periodic seat's bit is tested when line of sight is off */
    uint8_t sea_level; /* low byte of the map water level; scaled and compared as a signed height */
    uint8_t block_after_sea_level[0x3]; /* carried with the match record */
    oa_ref32 terrain_tile_set;          /* KingdomsTerrainTileSet */
    oa_ref32 terrain_texels;            /* KingdomsTerrainTexel per graphic cell */
    oa_ref32 plot_memory;               /* per-cell plot record for the whole map */
    /* Height bytes, two per cell. The match-record owner is asked to keep this name.
     * The word is a reference, so a reader passes the resolved bytes beside the match. */
    oa_ref32 height_bytes;
    int32_t height_columns;   /* column count of the height bytes */
    int32_t height_rows;      /* row count of the height bytes */
    uint32_t height_count;    /* height pairs, rounded up to eight */
    oa_ref32 unit_grid;       /* spatial hash of units */
    int32_t unit_grid_x;      /* column count of the unit grid, and its pitch */
    int32_t unit_grid_y;      /* row count of the unit grid */
    uint32_t unit_grid_count; /* grid cells, rounded up to eight */
    int32_t map_fixed_x;      /* map width in 16.16 units */
    int32_t map_fixed_y;      /* map height in 16.16 units */
    int32_t altitude_limit;   /* reference to the off-map unit grid cell */
    uint32_t last_clock;      /* previous clock sample, in milliseconds */
    int32_t tick_iterations;  /* how many times the simulation step loops */
    int32_t clock_step;       /* ? milliseconds since the previous clock sample */
    float clock_accum;        /* ? fractional ticks left after the iteration count is taken */
    /* Incremented by one each simulation step. Also compared unsigned,
     * including modulo 30 and modulo 3. */
    uint32_t sim_tick;
    int16_t frame_streak;            /* ? counts frames that ran many or few iterations */
    uint16_t pause_bit;              /* OA_KINGDOMS_PAUSE_BIT; other bits kept */
    oa_ref32 behind_seat;            /* seat whose body is furthest behind the simulation step */
    int32_t tick_lag;                /* how far that seat's body is behind the simulation step */
    oa_ref32 mission_end;            /* mission-end object used while seats step */
    uint32_t wind_next;              /* a step returns while sim_tick is at or before this */
    int32_t wind_strength_divisor;   /* ? set at match start */
    int32_t wind_x;                  /* compared, signed, with the absolute value of wind_y */
    uint8_t block_after_wind_x[0x4]; /* carried with the match record */
    int32_t wind_y;
    int32_t wind_speed;                     /* tested against zero */
    int16_t wind_dir;                       /* a picked offset of half a turn is added */
    uint16_t wind_changed;                  /* OA_KINGDOMS_WIND_CHANGED_BIT */
    uint8_t block_after_wind_changed[0x18]; /* carried with the match record */
    int32_t match_phase;                    /* compared with 1, 2 and 3 */
    int32_t finish_clock; /* minus one until a local outcome is noticed; then the clock plus
                             OA_KINGDOMS_FINISH_DELAY; once the clock passes it, the local-lost
                             link bit is set */
    uint16_t link_flags;  /* OA_KINGDOMS_LINK_LOCAL_LOST and OA_KINGDOMS_LINK_CLEARED */
    uint8_t restart;      /* set by the restart command; cleared once the mission reloads */
    uint8_t block_after_restart[0x1]; /* carried with the match record */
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
OA_ASSERT_OFFSET(KingdomsPlayerInfo, map_name, 0x0);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, block_after_map_name, 0x81);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, lobby_role, 0x84);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, side, 0x85);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, colour, 0x86);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, host, 0x87);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, copied_word, 0x88);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, block_after_copied_word, 0x8a);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, version, 0x8c);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, stored_mark, 0x8e);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, stored_text, 0x8f);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, block_after_stored_text, 0x95);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, unit_modulus_low, 0x97);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, session_flags, 0x99);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, flags, 0x9a);
OA_ASSERT_OFFSET(KingdomsPlayerInfo, flags_hi, 0x9b);

OA_ASSERT_SIZE(KingdomsPlayerPool, 0x190);
OA_ASSERT_OFFSET(KingdomsPlayerPool, level, 0x0);
OA_ASSERT_OFFSET(KingdomsPlayerPool, cap, 0x4);
OA_ASSERT_OFFSET(KingdomsPlayerPool, ratio, 0x8);
OA_ASSERT_OFFSET(KingdomsPlayerPool, produced, 0xc);
OA_ASSERT_OFFSET(KingdomsPlayerPool, requested, 0x10);
OA_ASSERT_OFFSET(KingdomsPlayerPool, gate, 0x14);
OA_ASSERT_OFFSET(KingdomsPlayerPool, total, 0x18);
OA_ASSERT_OFFSET(KingdomsPlayerPool, wasted, 0x20);
OA_ASSERT_OFFSET(KingdomsPlayerPool, samples, 0x28);

OA_ASSERT_SIZE(KingdomsPoolSample, 0xc);
OA_ASSERT_OFFSET(KingdomsPoolSample, level, 0x0);
OA_ASSERT_OFFSET(KingdomsPoolSample, produced, 0x4);
OA_ASSERT_OFFSET(KingdomsPoolSample, requested, 0x8);

OA_ASSERT_SIZE(KingdomsPlayer, 0x110);
OA_ASSERT_OFFSET(KingdomsPlayer, occupied, 0x0);
OA_ASSERT_OFFSET(KingdomsPlayer, directplay_id, 0x4);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_directplay_id, 0x8);
OA_ASSERT_OFFSET(KingdomsPlayer, group, 0xc);
OA_ASSERT_OFFSET(KingdomsPlayer, records_applied, 0x10);
OA_ASSERT_OFFSET(KingdomsPlayer, clock_delta, 0x14);
OA_ASSERT_OFFSET(KingdomsPlayer, body_tick, 0x18);
OA_ASSERT_OFFSET(KingdomsPlayer, clock_sample, 0x1c);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_clock_sample, 0x20);
OA_ASSERT_OFFSET(KingdomsPlayer, setup_checksums, 0x24);
OA_ASSERT_OFFSET(KingdomsPlayer, load_state, 0x4c);
OA_ASSERT_OFFSET(KingdomsPlayer, send_block, 0x4d);
OA_ASSERT_OFFSET(KingdomsPlayer, load_flag, 0x4e);
OA_ASSERT_OFFSET(KingdomsPlayer, player_info, 0x50);
OA_ASSERT_OFFSET(KingdomsPlayer, name, 0x54);
OA_ASSERT_OFFSET(KingdomsPlayer, units_begin, 0x74);
OA_ASSERT_OFFSET(KingdomsPlayer, units_end, 0x78);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_units_end, 0x7c);
OA_ASSERT_OFFSET(KingdomsPlayer, squad_group, 0x80);
OA_ASSERT_OFFSET(KingdomsPlayer, squads, 0x84);
OA_ASSERT_OFFSET(KingdomsPlayer, los_bytes, 0x88);
OA_ASSERT_OFFSET(KingdomsPlayer, los_pitch, 0x8c);
OA_ASSERT_OFFSET(KingdomsPlayer, los_rows, 0x90);
OA_ASSERT_OFFSET(KingdomsPlayer, los_size, 0x94);
OA_ASSERT_OFFSET(KingdomsPlayer, schedule_tick, 0x98);
OA_ASSERT_OFFSET(KingdomsPlayer, win_lose_tick, 0x9c);
OA_ASSERT_OFFSET(KingdomsPlayer, kills, 0xa0);
OA_ASSERT_OFFSET(KingdomsPlayer, losses, 0xa2);
OA_ASSERT_OFFSET(KingdomsPlayer, score, 0xa4);
OA_ASSERT_OFFSET(KingdomsPlayer, pos_tick, 0xa8);
OA_ASSERT_OFFSET(KingdomsPlayer, allied, 0xac);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_allied, 0xb7);
OA_ASSERT_OFFSET(KingdomsPlayer, sync_flag, 0xc2);
OA_ASSERT_OFFSET(KingdomsPlayer, apply_block, 0xcd);
OA_ASSERT_OFFSET(KingdomsPlayer, sync_ack, 0xd8);
OA_ASSERT_OFFSET(KingdomsPlayer, units_live, 0xe3);
OA_ASSERT_OFFSET(KingdomsPlayer, units_built, 0xe4);
OA_ASSERT_OFFSET(KingdomsPlayer, unit_limit, 0xe8);
OA_ASSERT_OFFSET(KingdomsPlayer, status, 0xea);
OA_ASSERT_OFFSET(KingdomsPlayer, index, 0xeb);
OA_ASSERT_OFFSET(KingdomsPlayer, roster_flag, 0xec);
OA_ASSERT_OFFSET(KingdomsPlayer, share_with, 0xed);
OA_ASSERT_OFFSET(KingdomsPlayer, team_seat, 0xf7);
OA_ASSERT_OFFSET(KingdomsPlayer, team_follow, 0x101);
OA_ASSERT_OFFSET(KingdomsPlayer, block_after_team_seat, 0x10b);
OA_ASSERT_OFFSET(KingdomsPlayer, float_object, 0x10c);

OA_ASSERT_SIZE(KingdomsPhaseTimer, 0x1f0c);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, cycles_lo, 0x0);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, cycles_hi, 0x4);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, sample_lo, 0x8);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, sample_hi, 0xc);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, sum_lo, 0x10);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, sum_hi, 0x14);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, published, 0x18);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, history, 0x170);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, accum, 0x1cf0);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, calibrated, 0x1e48);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, sampling, 0x1e4c);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, phase_marks, 0x1e50);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, gap, 0x1e54);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, sample_count, 0x1e58);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, sample_index, 0x1e5c);
OA_ASSERT_OFFSET(KingdomsPhaseTimer, held, 0x1e60);

OA_ASSERT_SIZE(KingdomsSide, 0xe0);
OA_ASSERT_OFFSET(KingdomsSide, name, 0x0);
OA_ASSERT_OFFSET(KingdomsSide, nameprefix, 0x20);
OA_ASSERT_OFFSET(KingdomsSide, commander, 0x24);
OA_ASSERT_OFFSET(KingdomsSide, god, 0x44);
OA_ASSERT_OFFSET(KingdomsSide, musictracks, 0x64);
OA_ASSERT_OFFSET(KingdomsSide, underattack_sound, 0x84);
OA_ASSERT_OFFSET(KingdomsSide, underattack_delay, 0xa4);
OA_ASSERT_OFFSET(KingdomsSide, palette, 0xa8);
OA_ASSERT_OFFSET(KingdomsSide, build_palette, 0xac);
OA_ASSERT_OFFSET(KingdomsSide, shade_file, 0xb0);
OA_ASSERT_OFFSET(KingdomsSide, blue_file, 0xb4);
OA_ASSERT_OFFSET(KingdomsSide, alpha_file, 0xb8);
OA_ASSERT_OFFSET(KingdomsSide, side_index, 0xbc);
OA_ASSERT_OFFSET(KingdomsSide, fog_color, 0xc0);
OA_ASSERT_OFFSET(KingdomsSide, release_ptr, 0xc4);
OA_ASSERT_OFFSET(KingdomsSide, logo, 0xc8);
OA_ASSERT_OFFSET(KingdomsSide, stone, 0xcc);
OA_ASSERT_OFFSET(KingdomsSide, frozen, 0xd0);
OA_ASSERT_OFFSET(KingdomsSide, build_sparkle, 0xd4);
OA_ASSERT_OFFSET(KingdomsSide, resurrect_sparkle, 0xd8);
OA_ASSERT_OFFSET(KingdomsSide, nimbus, 0xdc);

OA_ASSERT_SIZE(KingdomsGame, 0x19f98);
OA_ASSERT_OFFSET(KingdomsGame, build_date, 0x0);
OA_ASSERT_OFFSET(KingdomsGame, build_time, 0x4);
OA_ASSERT_OFFSET(KingdomsGame, display, 0x8);
OA_ASSERT_OFFSET(KingdomsGame, window, 0xc);
OA_ASSERT_OFFSET(KingdomsGame, object_cache, 0x10);
OA_ASSERT_OFFSET(KingdomsGame, block_after_object_cache, 0x14);
OA_ASSERT_OFFSET(KingdomsGame, temp_xform_pts, 0x18);
OA_ASSERT_OFFSET(KingdomsGame, temp_projected_pts, 0x1c);
OA_ASSERT_OFFSET(KingdomsGame, assem_pts, 0x20);
OA_ASSERT_OFFSET(KingdomsGame, messages, 0x24);
OA_ASSERT_OFFSET(KingdomsGame, ping_stamp, 0x2400);
OA_ASSERT_OFFSET(KingdomsGame, players, 0x2404);
OA_ASSERT_OFFSET(KingdomsGame, shared_machines, 0x2fb4);
OA_ASSERT_OFFSET(KingdomsGame, loaded_ack, 0x2fb8);
OA_ASSERT_OFFSET(KingdomsGame, roster_ack, 0x2fe0);
OA_ASSERT_OFFSET(KingdomsGame, block_after_roster_ack, 0x3008);
OA_ASSERT_OFFSET(KingdomsGame, receive_capacity, 0x3060);
OA_ASSERT_OFFSET(KingdomsGame, packet_buffer, 0x3064);
OA_ASSERT_OFFSET(KingdomsGame, player_count, 0x3068);
OA_ASSERT_OFFSET(KingdomsGame, ring_write, 0x306a);
OA_ASSERT_OFFSET(KingdomsGame, ring_read, 0x306c);
OA_ASSERT_OFFSET(KingdomsGame, local_seat, 0x306e);
OA_ASSERT_OFFSET(KingdomsGame, periodic_seat, 0x306f);
OA_ASSERT_OFFSET(KingdomsGame, send_enable, 0x3070);
OA_ASSERT_OFFSET(KingdomsGame, block_after_send_enable, 0x3071);
OA_ASSERT_OFFSET(KingdomsGame, startup_done, 0x3072);
OA_ASSERT_OFFSET(KingdomsGame, block_after_startup_done, 0x3073);
OA_ASSERT_OFFSET(KingdomsGame, side_count, 0x3074);
OA_ASSERT_OFFSET(KingdomsGame, sides, 0x3078);
OA_ASSERT_OFFSET(KingdomsGame, sound_count, 0x3e78);
OA_ASSERT_OFFSET(KingdomsGame, sound_handle, 0x3e7c);
OA_ASSERT_OFFSET(KingdomsGame, sound_key, 0x4e7c);
OA_ASSERT_OFFSET(KingdomsGame, sound_name, 0xce7c);
OA_ASSERT_OFFSET(KingdomsGame, units_per_player, 0x14e7c);
OA_ASSERT_OFFSET(KingdomsGame, block_after_units_per_player, 0x14e7e);
OA_ASSERT_OFFSET(KingdomsGame, alive_count, 0x14e80);
OA_ASSERT_OFFSET(KingdomsGame, unit_array_begin, 0x14e84);
OA_ASSERT_OFFSET(KingdomsGame, unit_array_end, 0x14e88);
OA_ASSERT_OFFSET(KingdomsGame, hot_ids, 0x14e8c);
OA_ASSERT_OFFSET(KingdomsGame, plot_buffer, 0x14e90);
OA_ASSERT_OFFSET(KingdomsGame, hot_index, 0x14e94);
OA_ASSERT_OFFSET(KingdomsGame, plot_count, 0x14e98);
OA_ASSERT_OFFSET(KingdomsGame, block_after_plot_count, 0x14e9c);
OA_ASSERT_OFFSET(KingdomsGame, refresh_timer, 0x14e9e);
OA_ASSERT_OFFSET(KingdomsGame, refresh_gate, 0x14ea0);
OA_ASSERT_OFFSET(KingdomsGame, block_after_refresh_gate, 0x14ea1);
OA_ASSERT_OFFSET(KingdomsGame, focus_unit, 0x14ea4);
OA_ASSERT_OFFSET(KingdomsGame, focus_object, 0x14ea8);
OA_ASSERT_OFFSET(KingdomsGame, block_after_focus_object, 0x14eac);
OA_ASSERT_OFFSET(KingdomsGame, view_x, 0x14ed0);
OA_ASSERT_OFFSET(KingdomsGame, view_y, 0x14ed4);
OA_ASSERT_OFFSET(KingdomsGame, view_target_x, 0x14ed8);
OA_ASSERT_OFFSET(KingdomsGame, view_target_y, 0x14edc);
OA_ASSERT_OFFSET(KingdomsGame, shake_duration, 0x14ee0);
OA_ASSERT_OFFSET(KingdomsGame, shake_remaining, 0x14ee4);
OA_ASSERT_OFFSET(KingdomsGame, shake_amplitude, 0x14ee8);
OA_ASSERT_OFFSET(KingdomsGame, hold_x, 0x14eec);
OA_ASSERT_OFFSET(KingdomsGame, hold_y, 0x14ef0);
OA_ASSERT_OFFSET(KingdomsGame, hold_z, 0x14ef4);
OA_ASSERT_OFFSET(KingdomsGame, view_hold, 0x14ef8);
OA_ASSERT_OFFSET(KingdomsGame, shake_enabled, 0x14efa);
OA_ASSERT_OFFSET(KingdomsGame, block_after_shake_enabled, 0x14efb);
OA_ASSERT_OFFSET(KingdomsGame, input_block, 0x14f00);
OA_ASSERT_OFFSET(KingdomsGame, block_after_input_block, 0x14f04);
OA_ASSERT_OFFSET(KingdomsGame, music_track, 0x14f88);
OA_ASSERT_OFFSET(KingdomsGame, block_after_music_track, 0x17008);
OA_ASSERT_OFFSET(KingdomsGame, gameart_pcx, 0x17408);
OA_ASSERT_OFFSET(KingdomsGame, cursors_pcx, 0x1740c);
OA_ASSERT_OFFSET(KingdomsGame, fx_pcx, 0x17410);
OA_ASSERT_OFFSET(KingdomsGame, colorlogos_pcx, 0x17414);
OA_ASSERT_OFFSET(KingdomsGame, radar_tile_pixels, 0x17418);
OA_ASSERT_OFFSET(KingdomsGame, block_after_radar_tile_pixels, 0x1741c);
OA_ASSERT_OFFSET(KingdomsGame, fx_black_texture, 0x17458);
OA_ASSERT_OFFSET(KingdomsGame, fx_white_texture, 0x1745c);
OA_ASSERT_OFFSET(KingdomsGame, weapon_up, 0x17460);
OA_ASSERT_OFFSET(KingdomsGame, weapon_down, 0x17464);
OA_ASSERT_OFFSET(KingdomsGame, weapon_disabled, 0x17468);
OA_ASSERT_OFFSET(KingdomsGame, weapon_selected, 0x1746c);
OA_ASSERT_OFFSET(KingdomsGame, block_after_weapon_selected, 0x17470);
OA_ASSERT_OFFSET(KingdomsGame, fx_bigsmoke, 0x174a0);
OA_ASSERT_OFFSET(KingdomsGame, fx_smoke, 0x174a4);
OA_ASSERT_OFFSET(KingdomsGame, fx_flame, 0x174a8);
OA_ASSERT_OFFSET(KingdomsGame, block_after_fx_flame, 0x174ac);
OA_ASSERT_OFFSET(KingdomsGame, fx_radiance02, 0x174b8);
OA_ASSERT_OFFSET(KingdomsGame, fx_radiance03, 0x174bc);
OA_ASSERT_OFFSET(KingdomsGame, fx_radiance04, 0x174c0);
OA_ASSERT_OFFSET(KingdomsGame, fx_nobuild, 0x174c4);
OA_ASSERT_OFFSET(KingdomsGame, fx_mindspin, 0x174c8);
OA_ASSERT_OFFSET(KingdomsGame, fx_transswirl, 0x174cc);
OA_ASSERT_OFFSET(KingdomsGame, fx_purpledeath, 0x174d0);
OA_ASSERT_OFFSET(KingdomsGame, fx_purpledeath_b, 0x174d4);
OA_ASSERT_OFFSET(KingdomsGame, fx_pillar, 0x174d8);
OA_ASSERT_OFFSET(KingdomsGame, fx_blue_fire, 0x174dc);
OA_ASSERT_OFFSET(KingdomsGame, fx_diesel_flame, 0x174e0);
OA_ASSERT_OFFSET(KingdomsGame, fx_steam, 0x174e4);
OA_ASSERT_OFFSET(KingdomsGame, block_after_fx_steam, 0x174e8);
OA_ASSERT_OFFSET(KingdomsGame, cursor_attack, 0x174ec);
OA_ASSERT_OFFSET(KingdomsGame, cursor_airstrike, 0x174f0);
OA_ASSERT_OFFSET(KingdomsGame, cursor_toofar, 0x174f4);
OA_ASSERT_OFFSET(KingdomsGame, cursor_capture, 0x174f8);
OA_ASSERT_OFFSET(KingdomsGame, cursor_defend, 0x174fc);
OA_ASSERT_OFFSET(KingdomsGame, cursor_repair, 0x17500);
OA_ASSERT_OFFSET(KingdomsGame, cursor_patrol, 0x17504);
OA_ASSERT_OFFSET(KingdomsGame, cursor_pickup, 0x17508);
OA_ASSERT_OFFSET(KingdomsGame, cursor_teleport, 0x1750c);
OA_ASSERT_OFFSET(KingdomsGame, cursor_revive, 0x17510);
OA_ASSERT_OFFSET(KingdomsGame, cursor_reclaim, 0x17514);
OA_ASSERT_OFFSET(KingdomsGame, cursor_load, 0x17518);
OA_ASSERT_OFFSET(KingdomsGame, cursor_unload, 0x1751c);
OA_ASSERT_OFFSET(KingdomsGame, cursor_move, 0x17520);
OA_ASSERT_OFFSET(KingdomsGame, cursor_select, 0x17524);
OA_ASSERT_OFFSET(KingdomsGame, cursor_findsite, 0x17528);
OA_ASSERT_OFFSET(KingdomsGame, cursor_red, 0x1752c);
OA_ASSERT_OFFSET(KingdomsGame, cursor_grn, 0x17530);
OA_ASSERT_OFFSET(KingdomsGame, cursor_normal, 0x17534);
OA_ASSERT_OFFSET(KingdomsGame, cursor_hourglass, 0x17538);
OA_ASSERT_OFFSET(KingdomsGame, cursor_path, 0x1753c);
OA_ASSERT_OFFSET(KingdomsGame, block_after_cursor_path, 0x17540);
OA_ASSERT_OFFSET(KingdomsGame, texture_count, 0x17598);
OA_ASSERT_OFFSET(KingdomsGame, texture_list, 0x1759c);
OA_ASSERT_OFFSET(KingdomsGame, anim_play_count, 0x175a0);
OA_ASSERT_OFFSET(KingdomsGame, anim_play_list, 0x175a4);
OA_ASSERT_OFFSET(KingdomsGame, block_after_anim_play_list, 0x175a8);
OA_ASSERT_OFFSET(KingdomsGame, unit_def_count, 0x175b8);
OA_ASSERT_OFFSET(KingdomsGame, type_id_bits, 0x175bc);
OA_ASSERT_OFFSET(KingdomsGame, reload_unit_defs, 0x175c0);
OA_ASSERT_OFFSET(KingdomsGame, unit_defs, 0x175c4);
OA_ASSERT_OFFSET(KingdomsGame, block_after_unit_defs, 0x175c8);
OA_ASSERT_OFFSET(KingdomsGame, start_percent, 0x175d0);
OA_ASSERT_OFFSET(KingdomsGame, texture_percent, 0x175d1);
OA_ASSERT_OFFSET(KingdomsGame, load_percent, 0x175d2);
OA_ASSERT_OFFSET(KingdomsGame, map_load_percent, 0x175d3);
OA_ASSERT_OFFSET(KingdomsGame, terrain_load_percent, 0x175d4);
OA_ASSERT_OFFSET(KingdomsGame, plot_load_percent, 0x175d5);
OA_ASSERT_OFFSET(KingdomsGame, unit_load_percent, 0x175d6);
OA_ASSERT_OFFSET(KingdomsGame, wreck_load_percent, 0x175d7);
OA_ASSERT_OFFSET(KingdomsGame, path_setup_percent, 0x175d8);
OA_ASSERT_OFFSET(KingdomsGame, block_after_path_setup, 0x175d9);
OA_ASSERT_OFFSET(KingdomsGame, loaded_gate, 0x175db);
OA_ASSERT_OFFSET(KingdomsGame, mission, 0x175dc);
OA_ASSERT_OFFSET(KingdomsGame, mouse_x, 0x175e0);
OA_ASSERT_OFFSET(KingdomsGame, mouse_y, 0x175e4);
OA_ASSERT_OFFSET(KingdomsGame, mouse_keys, 0x175e8);
OA_ASSERT_OFFSET(KingdomsGame, block_after_mouse_keys, 0x175ec);
OA_ASSERT_OFFSET(KingdomsGame, mouse_msg, 0x175f0);
OA_ASSERT_OFFSET(KingdomsGame, block_after_mouse_msg, 0x175f4);
OA_ASSERT_OFFSET(KingdomsGame, drag_x0, 0x175fc);
OA_ASSERT_OFFSET(KingdomsGame, drag_z0, 0x17600);
OA_ASSERT_OFFSET(KingdomsGame, drag_y0, 0x17604);
OA_ASSERT_OFFSET(KingdomsGame, drag_x1, 0x17608);
OA_ASSERT_OFFSET(KingdomsGame, drag_z1, 0x1760c);
OA_ASSERT_OFFSET(KingdomsGame, drag_y1, 0x17610);
OA_ASSERT_OFFSET(KingdomsGame, point_x, 0x17614);
OA_ASSERT_OFFSET(KingdomsGame, point_z, 0x17618);
OA_ASSERT_OFFSET(KingdomsGame, point_y, 0x1761c);
OA_ASSERT_OFFSET(KingdomsGame, click_clock, 0x17620);
OA_ASSERT_OFFSET(KingdomsGame, hover_unit, 0x17624);
OA_ASSERT_OFFSET(KingdomsGame, hover_feature, 0x17626);
OA_ASSERT_OFFSET(KingdomsGame, block_after_hover_feature, 0x17628);
OA_ASSERT_OFFSET(KingdomsGame, order_mode, 0x1762c);
OA_ASSERT_OFFSET(KingdomsGame, order_def, 0x1762d);
OA_ASSERT_OFFSET(KingdomsGame, block_after_order_def, 0x1762f);
OA_ASSERT_OFFSET(KingdomsGame, command_flags, 0x17633);
OA_ASSERT_OFFSET(KingdomsGame, block_after_command_flags, 0x17637);
OA_ASSERT_OFFSET(KingdomsGame, session, 0x17668);
OA_ASSERT_OFFSET(KingdomsGame, block_after_session, 0x17bf4);
OA_ASSERT_OFFSET(KingdomsGame, base_dir, 0x17c08);
OA_ASSERT_OFFSET(KingdomsGame, movie_dir, 0x17d08);
OA_ASSERT_OFFSET(KingdomsGame, movie_index, 0x17e08);
OA_ASSERT_OFFSET(KingdomsGame, movie_rate, 0x17e0c);
OA_ASSERT_OFFSET(KingdomsGame, movie_due, 0x17e10);
OA_ASSERT_OFFSET(KingdomsGame, block_after_movie_due, 0x17e14);
OA_ASSERT_OFFSET(KingdomsGame, phase_timer, 0x17e20);
OA_ASSERT_OFFSET(KingdomsGame, block_after_phase_timer, 0x19d2c);
OA_ASSERT_OFFSET(KingdomsGame, mission_script, 0x19e2c);
OA_ASSERT_OFFSET(KingdomsGame, block_after_mission_script, 0x19e30);
OA_ASSERT_OFFSET(KingdomsGame, map_x, 0x19e54);
OA_ASSERT_OFFSET(KingdomsGame, map_y, 0x19e58);
OA_ASSERT_OFFSET(KingdomsGame, seat_objects, 0x19e5c);
OA_ASSERT_OFFSET(KingdomsGame, mission_object, 0x19e60);
OA_ASSERT_OFFSET(KingdomsGame, sort_unit_list, 0x19e64);
OA_ASSERT_OFFSET(KingdomsGame, sort_indices, 0x19e68);
OA_ASSERT_OFFSET(KingdomsGame, sort_line_count, 0x19e6c);
OA_ASSERT_OFFSET(KingdomsGame, ai_search, 0x19e70);
OA_ASSERT_OFFSET(KingdomsGame, feature_anim, 0x19e74);
OA_ASSERT_OFFSET(KingdomsGame, feature_unit, 0x19e78);
OA_ASSERT_OFFSET(KingdomsGame, feature_index, 0x19e7c);
OA_ASSERT_OFFSET(KingdomsGame, feature_slot, 0x19e80);
OA_ASSERT_OFFSET(KingdomsGame, feature_extra, 0x19e84);
OA_ASSERT_OFFSET(KingdomsGame, map_pixels_x, 0x19e88);
OA_ASSERT_OFFSET(KingdomsGame, map_pixels_y, 0x19e8c);
OA_ASSERT_OFFSET(KingdomsGame, screen_div_x, 0x19e90);
OA_ASSERT_OFFSET(KingdomsGame, screen_div_y, 0x19e94);
OA_ASSERT_OFFSET(KingdomsGame, map_tiles_x, 0x19e98);
OA_ASSERT_OFFSET(KingdomsGame, map_tiles_y, 0x19e9c);
OA_ASSERT_OFFSET(KingdomsGame, map_bits_x, 0x19ea0);
OA_ASSERT_OFFSET(KingdomsGame, map_bits_y, 0x19ea4);
OA_ASSERT_OFFSET(KingdomsGame, view_columns, 0x19ea8);
OA_ASSERT_OFFSET(KingdomsGame, view_rows, 0x19eac);
OA_ASSERT_OFFSET(KingdomsGame, view_tile_columns, 0x19eb0);
OA_ASSERT_OFFSET(KingdomsGame, view_tile_rows, 0x19eb4);
OA_ASSERT_OFFSET(KingdomsGame, sort_columns, 0x19eb8);
OA_ASSERT_OFFSET(KingdomsGame, sort_rows, 0x19ebc);
OA_ASSERT_OFFSET(KingdomsGame, feature_def_count, 0x19ec0);
OA_ASSERT_OFFSET(KingdomsGame, min_wind, 0x19ec4);
OA_ASSERT_OFFSET(KingdomsGame, max_wind, 0x19ec8);
OA_ASSERT_OFFSET(KingdomsGame, gravity, 0x19ecc);
OA_ASSERT_OFFSET(KingdomsGame, tidal_strength, 0x19ed0);
OA_ASSERT_OFFSET(KingdomsGame, minimap, 0x19ed4);
OA_ASSERT_OFFSET(KingdomsGame, full_screen_radar, 0x19ed8);
OA_ASSERT_OFFSET(KingdomsGame, feature_defs, 0x19edc);
OA_ASSERT_OFFSET(KingdomsGame, feature_palette, 0x19ee0);
OA_ASSERT_OFFSET(KingdomsGame, block_after_feature_palette, 0x19ee4);
OA_ASSERT_OFFSET(KingdomsGame, feature_shade, 0x19ee8);
OA_ASSERT_OFFSET(KingdomsGame, feature_blue, 0x19eec);
OA_ASSERT_OFFSET(KingdomsGame, feature_alpha, 0x19ef0);
OA_ASSERT_OFFSET(KingdomsGame, sight_grid, 0x19ef4);
OA_ASSERT_OFFSET(KingdomsGame, sea_level, 0x19ef8);
OA_ASSERT_OFFSET(KingdomsGame, block_after_sea_level, 0x19ef9);
OA_ASSERT_OFFSET(KingdomsGame, terrain_tile_set, 0x19efc);
OA_ASSERT_OFFSET(KingdomsGame, terrain_texels, 0x19f00);
OA_ASSERT_OFFSET(KingdomsGame, plot_memory, 0x19f04);
OA_ASSERT_OFFSET(KingdomsGame, height_bytes, 0x19f08);
OA_ASSERT_OFFSET(KingdomsGame, height_columns, 0x19f0c);
OA_ASSERT_OFFSET(KingdomsGame, height_rows, 0x19f10);
OA_ASSERT_OFFSET(KingdomsGame, height_count, 0x19f14);
OA_ASSERT_OFFSET(KingdomsGame, unit_grid, 0x19f18);
OA_ASSERT_OFFSET(KingdomsGame, unit_grid_x, 0x19f1c);
OA_ASSERT_OFFSET(KingdomsGame, unit_grid_y, 0x19f20);
OA_ASSERT_OFFSET(KingdomsGame, unit_grid_count, 0x19f24);
OA_ASSERT_OFFSET(KingdomsGame, map_fixed_x, 0x19f28);
OA_ASSERT_OFFSET(KingdomsGame, map_fixed_y, 0x19f2c);
OA_ASSERT_OFFSET(KingdomsGame, altitude_limit, 0x19f30);
OA_ASSERT_OFFSET(KingdomsGame, last_clock, 0x19f34);
OA_ASSERT_OFFSET(KingdomsGame, tick_iterations, 0x19f38);
OA_ASSERT_OFFSET(KingdomsGame, clock_step, 0x19f3c);
OA_ASSERT_OFFSET(KingdomsGame, clock_accum, 0x19f40);
OA_ASSERT_OFFSET(KingdomsGame, sim_tick, 0x19f44);
OA_ASSERT_OFFSET(KingdomsGame, frame_streak, 0x19f48);
OA_ASSERT_OFFSET(KingdomsGame, pause_bit, 0x19f4a);
OA_ASSERT_OFFSET(KingdomsGame, behind_seat, 0x19f4c);
OA_ASSERT_OFFSET(KingdomsGame, tick_lag, 0x19f50);
OA_ASSERT_OFFSET(KingdomsGame, mission_end, 0x19f54);
OA_ASSERT_OFFSET(KingdomsGame, wind_next, 0x19f58);
OA_ASSERT_OFFSET(KingdomsGame, wind_strength_divisor, 0x19f5c);
OA_ASSERT_OFFSET(KingdomsGame, wind_x, 0x19f60);
OA_ASSERT_OFFSET(KingdomsGame, block_after_wind_x, 0x19f64);
OA_ASSERT_OFFSET(KingdomsGame, wind_y, 0x19f68);
OA_ASSERT_OFFSET(KingdomsGame, wind_speed, 0x19f6c);
OA_ASSERT_OFFSET(KingdomsGame, wind_dir, 0x19f70);
OA_ASSERT_OFFSET(KingdomsGame, wind_changed, 0x19f72);
OA_ASSERT_OFFSET(KingdomsGame, block_after_wind_changed, 0x19f74);
OA_ASSERT_OFFSET(KingdomsGame, match_phase, 0x19f8c);
OA_ASSERT_OFFSET(KingdomsGame, finish_clock, 0x19f90);
OA_ASSERT_OFFSET(KingdomsGame, link_flags, 0x19f94);
OA_ASSERT_OFFSET(KingdomsGame, restart, 0x19f96);
OA_ASSERT_OFFSET(KingdomsGame, block_after_restart, 0x19f97);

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

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/* Kingdoms combat records: weapons and their behaviors, shots, damage,
 * explosions, damage flames, effects and their emitters, and features.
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
#ifndef OA_KINGDOMS_CORE_COMBAT_H
#define OA_KINGDOMS_CORE_COMBAT_H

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

/* Bytes of the weapon name. A name of this length has no NUL. */
#define OA_KINGDOMS_WEAPON_NAME_BYTES 0x40

/* Bytes of the lightning hardware-effect name. */
#define OA_KINGDOMS_HWEFFECT_BYTES 0x20

/* Bytes of a feature name, its description, and its picture-file name. */
#define OA_KINGDOMS_FEATURE_NAME_BYTES 0x80
#define OA_KINGDOMS_FEATURE_DESCRIPTION_BYTES 0x30
#define OA_KINGDOMS_FEATURE_FILENAME_BYTES 0x10

/* Bytes of an emitter section name. The copy is not clamped. */
#define OA_KINGDOMS_EMITTER_NAME_BYTES 0x20

/* Palette colours on an effect, and the packed colours that follow them. */
#define OA_KINGDOMS_PALETTE_COUNT 256

/* Shots in the shot array. The count of shots in use is kept beside the array. */
#define OA_KINGDOMS_SHOT_CAPACITY 300

/* A sound id that is not set, and a sound class that is not set. */
#define OA_KINGDOMS_SOUND_NONE 0xffffu
#define OA_KINGDOMS_SOUND_CLASS_NONE 0xffffffffu

/* No explosion class, and no feature index. */
#define OA_KINGDOMS_NO_EXPLOSION (-1)
#define OA_KINGDOMS_NO_FEATURE 0xffffu

/* Weapon.flags bits 0 through 3 select the damage type. Other strings stay
 * the default. */
#define OA_KINGDOMS_WEAPON_DAMAGE_MASK 0x0fu
#define OA_KINGDOMS_WEAPON_DAMAGE_DEFAULT 1u
#define OA_KINGDOMS_WEAPON_DAMAGE_FIRE 2u
#define OA_KINGDOMS_WEAPON_DAMAGE_EXPLOSION 3u
#define OA_KINGDOMS_WEAPON_DAMAGE_PARALYZER 4u

/* Weapon.flags bits 4 through 19. Each key contributes its low bit. */
#define OA_KINGDOMS_WEAPON_NO_RADAR (1u << 4)
#define OA_KINGDOMS_WEAPON_DROPPED (1u << 5)
#define OA_KINGDOMS_WEAPON_START_SMOKE (1u << 6)
#define OA_KINGDOMS_WEAPON_END_SMOKE (1u << 7)
#define OA_KINGDOMS_WEAPON_FIRE_STARTER (1u << 8)
#define OA_KINGDOMS_WEAPON_SOUND_TRIGGER (1u << 9) /* the shot step plays sound_start */
#define OA_KINGDOMS_WEAPON_TRACKS (1u << 10)
#define OA_KINGDOMS_WEAPON_UNITS_ONLY (1u << 11)
#define OA_KINGDOMS_WEAPON_GROUND_BOUNCE (1u << 12)
#define OA_KINGDOMS_WEAPON_WATER (1u << 13)
#define OA_KINGDOMS_WEAPON_TO_AIR (1u << 14)
#define OA_KINGDOMS_WEAPON_NO_AIR (1u << 15)
#define OA_KINGDOMS_WEAPON_SMOKE_TRAIL (1u << 16)
#define OA_KINGDOMS_WEAPON_COMMAND_FIRE (1u << 17)
#define OA_KINGDOMS_WEAPON_NIMBUS (1u << 18)
#define OA_KINGDOMS_WEAPON_DONT_LEAD (1u << 19)

/* Shot.flags. Bit 1 marks a dead shot. */
#define OA_KINGDOMS_SHOT_DEAD 0x2u
/* ? The creator copies the low two bits of its argument into bits 2 and 3. */
#define OA_KINGDOMS_SHOT_CREATOR_LOW 0x4u
#define OA_KINGDOMS_SHOT_CREATOR_HIGH 0x8u

/* Feature.flags. Bit 0 is set on the picture path and clear when the feature
 * is a model. Bit 7 defaults to set. Bit 17 is set when indestructible is
 * not 1, and a later pass clears it when the dead_feature or burnt_feature
 * walk reaches a feature that is both indestructible and blocking. */
#define OA_KINGDOMS_FEATURE_PICTURE (1u << 0)
#define OA_KINGDOMS_FEATURE_ANIMATING (1u << 1)
#define OA_KINGDOMS_FEATURE_ANIM_TRANS (1u << 2)
#define OA_KINGDOMS_FEATURE_SHAD_TRANS (1u << 3)
#define OA_KINGDOMS_FEATURE_FLAMABLE (1u << 4)
#define OA_KINGDOMS_FEATURE_BLOCKING (1u << 5)
#define OA_KINGDOMS_FEATURE_RECLAIMABLE (1u << 6)
#define OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE (1u << 7)
#define OA_KINGDOMS_FEATURE_INDESTRUCTIBLE (1u << 8)
#define OA_KINGDOMS_FEATURE_NO_DISPLAY_INFO (1u << 9)
#define OA_KINGDOMS_FEATURE_NO_DRAW_UNDER_GRAY (1u << 10)
#define OA_KINGDOMS_FEATURE_RESURRECTABLE (1u << 11)
#define OA_KINGDOMS_FEATURE_ANIMATABLE (1u << 12)
#define OA_KINGDOMS_FEATURE_NO_SHADOW (1u << 13)
#define OA_KINGDOMS_FEATURE_BUILDING (1u << 14)
#define OA_KINGDOMS_FEATURE_STONE (1u << 15)
#define OA_KINGDOMS_FEATURE_RANDOM_ORIENTATION (1u << 16)
#define OA_KINGDOMS_FEATURE_DECAYS (1u << 17)
#define OA_KINGDOMS_FEATURE_FROZEN (1u << 18)

OA_KINGDOMS_BEGIN

#pragma pack(push, 1)

/* One weapon definition. An unknown type leaves behavior as it was created. */
typedef struct KingdomsWeapon {
    char name[OA_KINGDOMS_WEAPON_NAME_BYTES]; /* 64 bytes. A name of that length has no NUL. */
    /* the type record. An unknown type leaves this as it was created. A failed allocation stores
     * 0. */
    oa_ref32 behavior;
    oa_ref32 damage;        /* damage header, or 0 when the damage section is absent */
    oa_ref32 model;         /* 0 when the key is absent */
    oa_ref32 veteran_model; /* 0 when the key is absent */
    int32_t veteran_level;  /* default 10 */
    oa_ref32 weapon_art;    /* one string is both the picture file and the anim */
    /* written only when both the shadow picture file and the shadow anim are present */
    oa_ref32 shadow;
    oa_ref32 button_up;       /* a missing picture uses the match's weapon picture for this state */
    oa_ref32 button_down;     /* a missing picture uses the match's weapon picture for this state */
    oa_ref32 button_disabled; /* a missing picture uses the match's weapon picture for this state */
    oa_ref32 button_selected; /* a missing picture uses the match's weapon picture for this state */
    int32_t explosion_class;  /* class index, or OA_KINGDOMS_NO_EXPLOSION */
    /* water explosion class, or the lava explosion class on a lava map. Default
     * OA_KINGDOMS_NO_EXPLOSION. */
    int32_t water_or_lava_class;
    /* small is 0, medium is 1, large is 2. Any other string, including a missing key, stays -1. */
    int32_t lightmap;
    int32_t smoke_delay;     /* integer. Default 0. No scale. */
    int32_t nimbus_time;     /* ticks, seconds times 30 truncated toward zero. Default 0. */
    int32_t shake_magnitude; /* integer. Default 0. No scale. */
    int32_t shake_duration;  /* ticks, seconds times 30 truncated toward zero. Default 0. */
    /* the damage section's default. 0 when that section is absent. Categories multiply this. */
    uint16_t damage_default;
    uint16_t area_of_effect;  /* integer. Default 0. */
    float edge_effectiveness; /* no scale. Default 0. */
    int32_t range;            /* default 32767. A value below 2 is stored as 2. */
    int32_t min_range;        /* default 0 */
    int32_t coverage;         /* integer. Default 0. */
    uint16_t reload_time;     /* ticks, seconds times 30 truncated toward zero. Default 0. */
    uint16_t
        switch_reload_time; /* ticks. A missing key stores the same tick count as reload_time. */
    uint16_t weapon_timer;  /* ticks, seconds times 30 truncated toward zero. Default 0. */
    /* trunc(value / 30), for every type. Guided also stores a float on its behavior. */
    uint16_t turn_rate;
    uint16_t burst;        /* integer. Default 0. Copied into a new shot. */
    uint16_t burst_rate;   /* ticks, seconds times 30 truncated toward zero. Default 0. */
    uint16_t spray_angle;  /* integer. Default 0. */
    uint16_t random_decay; /* ticks, seconds times 30 truncated toward zero. Default 0. */
    uint16_t sound_start;  /* sound id, or OA_KINGDOMS_SOUND_NONE */
    /* stays OA_KINGDOMS_SOUND_NONE when a hit class is present. Otherwise the id, or none. */
    uint16_t sound_hit;
    /* class id when the key is present. Otherwise OA_KINGDOMS_SOUND_CLASS_NONE. */
    uint32_t sound_hit_class;
    uint16_t sound_water;  /* sound id, or OA_KINGDOMS_SOUND_NONE */
    uint16_t hold_time;    /* ticks, seconds times 30 truncated toward zero. Default 0. */
    uint16_t spin_roll;    /* integer. Default 0. */
    uint16_t spin_heading; /* integer. Default 0. */
    uint16_t spin_pitch;   /* integer. Default 0. */
    /* integer key RockUnit. Default 0. A non-zero value runs that unit script as the shot is
     * created. */
    uint16_t rock_unit;
    uint16_t aim_tolerance;         /* integer key AimTolerance. Default 0. */
    uint16_t hover_attack_distance; /* integer. Default 0. */
    uint16_t hover_attack_altitude; /* integer. Default 0. */
    uint16_t air_to_air_distance;   /* integer. Default 0. */
    /* bits 0 through 19 are written. Bits 20 through 31 stay as the record was created. */
    uint32_t flags;
    /* File speed times 65536/30, truncated toward zero, then split. A result of 0 is stored as
     * 1. Otherwise this is that scaled speed divided by velocity_divisor, the division unsigned.
     * The stored step is 16.16 units per tick. */
    uint32_t velocity_step;
    /* Top 12 bits of (scaled speed + 0xFFFFF), so at most 0xFFF, stored signed. Zero is stored
     * as 1. A scaled speed of 0xFFF00001 or more wraps the sum, and this is then 0. */
    int32_t velocity_divisor;
    float mana_per_shot; /* no scale. Default 0. */
} KingdomsWeapon;

/* Four bytes: the operation table only. */
typedef struct KingdomsMeleeBehavior {
    /* operation table. Line-of-sight mind control, turn to stone, turn to frozen, and plain line
     * of sight are this same four-byte record with a different operation table. */
    oa_ref32 operations;
} KingdomsMeleeBehavior;

/* The four-byte line-of-sight behaviors are the melee record. */
typedef KingdomsMeleeBehavior KingdomsLineOfSightBehavior;

/* Ballistic behavior, including a dropped ballistic. */
typedef struct KingdomsBallisticBehavior {
    /* operation table. A dropped ballistic is this record with a different operation table. */
    oa_ref32 operations;
    int32_t lob_preferred;    /* default 0 */
    float gravity_adjustment; /* no scale. Default 1. */
} KingdomsBallisticBehavior;

/* Line-of-sight lightning. */
typedef struct KingdomsLightningWeapon {
    oa_ref32 operations; /* operation table */
    int32_t bolt_count;  /* default 2 */
    int32_t jagginess;   /* default 0xB */
    /* 0xFF000000 with the three colour bytes reordered: first shifted left 16, second left 8,
     * third in the low byte. The high byte is forced to 0xFF. */
    uint32_t inner_color;
    uint32_t middle_color; /* the same colour store as inner_color */
    uint32_t outer_color;  /* the same colour store as inner_color */
    /* copied only when the device can draw it. Otherwise these bytes stay zero. */
    char hardware_effect[OA_KINGDOMS_HWEFFECT_BYTES];
} KingdomsLightningWeapon;

/* Line-of-sight fire, blue fire, or diesel flame. kind selects which. */
typedef struct KingdomsFlameWeapon {
    oa_ref32 operations;                /* operation table */
    int32_t emit_time;                  /* integer. Default 30. No scale. */
    uint8_t block_after_emittime[0x20]; /* not written when the flame behavior is created */
    int32_t kind;                       /* 0 fire, 1 bluefire, 2 dieselflame */
} KingdomsFlameWeapon;

/* Remote effect. An earthquake remote is this record with a different operation table. */
typedef struct KingdomsRemoteBehavior {
    oa_ref32 operations; /* operation table */
    /* sequence, or 0 when the key is absent. One string is both the picture file and the anim. */
    oa_ref32 shot_art;
    int32_t sprite_count;  /* default 0 */
    int32_t ring_count;    /* a value below 1 is stored as 1, so the default 0 becomes 1 */
    int32_t ring_duration; /* ticks, seconds times 30 truncated toward zero. Default 30. */
    int32_t ring_delay;    /* ticks, seconds times 30 truncated toward zero. Default 9. */
    /* ? high byte of the section argument, stored when the record is created. Not a file key. */
    uint8_t section_high_byte;
    uint8_t block_after_section_high_byte[3]; /* bytes carried with the record */
    /* first of the radius-art list. Keys are read from 0 upward until one is absent. */
    oa_ref32 radius_begin;
    oa_ref32 radius_end;  /* last of the radius-art list */
    oa_ref32 radius_cap;  /* limit of the radius-art list */
    int32_t buildup_time; /* ticks, seconds times 30 truncated toward zero. Default 0. */
    int32_t decay_time;   /* ticks, seconds times 30 truncated toward zero. Default 0. */
} KingdomsRemoteBehavior;

/* Hail remote. It begins with the remote fields, then the hail duration and rate. */
typedef struct KingdomsHailBehavior {
    oa_ref32 operations; /* operation table. The fields through decay_time are the remote record. */
    /* sequence, or 0 when the key is absent. One string is both the picture file and the anim. */
    oa_ref32 shot_art;
    int32_t sprite_count;  /* default 0 */
    int32_t ring_count;    /* a value below 1 is stored as 1, so the default 0 becomes 1 */
    int32_t ring_duration; /* ticks, seconds times 30 truncated toward zero. Default 30. */
    int32_t ring_delay;    /* ticks, seconds times 30 truncated toward zero. Default 9. */
    /* ? high byte of the section argument, stored when the record is created. Not a file key. */
    uint8_t section_high_byte;
    uint8_t block_after_section_high_byte[3]; /* bytes carried with the record */
    /* first of the radius-art list. Keys are read from 0 upward until one is absent. */
    oa_ref32 radius_begin;
    oa_ref32 radius_end;  /* last of the radius-art list */
    oa_ref32 radius_cap;  /* limit of the radius-art list */
    int32_t buildup_time; /* ticks, seconds times 30 truncated toward zero. Default 0. */
    int32_t decay_time;   /* ticks, seconds times 30 truncated toward zero. Default 0. */
    /* hail duration in ticks, seconds times 30 truncated toward zero. Default 0. */
    int32_t duration;
    int32_t particles_per_second; /* integer. Default 0. */
} KingdomsHailBehavior;

/* Remote bolt. Mind control and turn to frozen use this record. */
typedef struct KingdomsRemoteBolt {
    /* operation table. Remote mind control and turn to frozen use this record. The fields
     * through decay_time are the remote record. */
    oa_ref32 operations;
    /* sequence, or 0 when the key is absent. One string is both the picture file and the anim. */
    oa_ref32 shot_art;
    int32_t sprite_count;  /* default 0 */
    int32_t ring_count;    /* a value below 1 is stored as 1, so the default 0 becomes 1 */
    int32_t ring_duration; /* ticks, seconds times 30 truncated toward zero. Default 30. */
    int32_t ring_delay;    /* ticks, seconds times 30 truncated toward zero. Default 9. */
    /* ? high byte of the section argument, stored when the record is created. Not a file key. */
    uint8_t section_high_byte;
    uint8_t block_after_section_high_byte[3]; /* bytes carried with the record */
    /* first of the radius-art list. Keys are read from 0 upward until one is absent. */
    oa_ref32 radius_begin;
    oa_ref32 radius_end;   /* last of the radius-art list */
    oa_ref32 radius_cap;   /* limit of the radius-art list */
    int32_t buildup_time;  /* ticks, seconds times 30 truncated toward zero. Default 0. */
    int32_t decay_time;    /* ticks, seconds times 30 truncated toward zero. Default 0. */
    int32_t bolt_count;    /* default 2 */
    int32_t jagginess;     /* default 0xB */
    uint32_t inner_color;  /* the same colour store as a lightning weapon colour */
    uint32_t middle_color; /* the same colour store as inner_color */
    uint32_t outer_color;  /* the same colour store as inner_color */
    uint8_t show_effect;   /* default 1. The last byte of the record. */
} KingdomsRemoteBolt;

/* Guided behavior. The turn float is separate from the weapon turn_rate word. */
typedef struct KingdomsGuidedBehavior {
    oa_ref32 operations; /* operation table */
    /* file key turnrate, times pi/5400, stored as a float with no truncation to an integer. The
     * weapon turn_rate word is still trunc(value / 30) for every type. */
    float guided_turn;
} KingdomsGuidedBehavior;

/* Wandering behavior. */
typedef struct KingdomsWanderingBehavior {
    oa_ref32 operations; /* operation table */
    oa_ref32
        wander_start_art; /* sequence. When present, the sequence byte at index 2 is set to 0. */
    oa_ref32 wander_loop_art; /* sequence. The sequence byte at index 2 is set to 1. */
    oa_ref32 wander_end_art; /* sequence. When present, the sequence byte at index 2 is set to 0. */
    /* file key duration, in ticks, seconds times 30 truncated toward zero. Default 0. */
    int32_t wander_duration;
    int32_t variation_time; /* ticks, seconds times 30 truncated toward zero. Default 0. */
    int32_t max_variation;  /* integer. Default 0. */
} KingdomsWanderingBehavior;

/* The weapon's damage categories. Absent section leaves the weapon damage reference 0 and
 * damage_default 0. */
typedef struct KingdomsDamageHeader {
    /* ? high byte of the section argument, stored when the header is created. Not a file key. */
    uint8_t section_high_byte_0;
    uint8_t section_high_byte_1;                /* ? the same byte stored again */
    uint8_t block_after_section_high_byte_1[2]; /* bytes carried with the record */
    oa_ref32 head;         /* head node. Created with colour 0 and nil_flag 0. */
    oa_ref32 nil;          /* nil node. Created with colour 1 and nil_flag 1. */
    uint8_t insert_always; /* stored 0, so a new category is inserted in hash order */
    uint8_t block_after_insert_always[3]; /* bytes carried with the record */
    int32_t count;                        /* categories inserted. Starts at 0. */
} KingdomsDamageHeader;

/* One damage category. The header and each category are separate records. */
typedef struct KingdomsDamageNode {
    oa_ref32 left;
    oa_ref32 parent;
    oa_ref32 right;
    /* Hash of the lowercased category name. The trailing NUL is not counted. The low byte is the
     * sum of the bytes. The next byte is their xor. The third byte is the sum of each index xor
     * that byte. The high byte is the xor of each index plus that byte. The index and the sums
     * stay in one byte. A feature damage category uses the same hash, so the same name matches. */
    uint32_t hash;
    int32_t damage;                  /* trunc(damage_default times the category float) */
    uint8_t colour;                  /* 0 on the head node, 1 on the nil node */
    uint8_t nil_flag;                /* 0 on the head node, 1 on the nil node */
    uint8_t block_after_nil_flag[2]; /* bytes carried with the record */
} KingdomsDamageNode;

/* One shot. The bytes between named fields are carried with the shot. Dead shots stay in the
 * array and are slid toward the front. */
typedef struct KingdomsShot {
    oa_ref32 weapon; /* the weapon definition */
    /* Live position, in 16.16. A shot advances by adding its step to these three. */
    int32_t live_x;
    int32_t live_y;
    int32_t live_z;
    uint8_t block_after_live[0xc]; /* carried with the live position */
    int32_t step_component_a; /* horizontal step. Negated when the weapon spray angle is not zero */
    /* Vertical step. Ground bounce stores its negation divided by 4 toward zero. */
    int32_t step_y;
    int32_t step_component_b; /* depth step. Negated when the weapon spray angle is not zero */
    /* copied from the firing weapon slot's three position words. The high half of each is what a
     * network packet reads. */
    int32_t pos_a;
    int32_t pos_b;
    int32_t pos_c;
    /* Roll. Each advance adds the weapon's spin roll. */
    int16_t roll;
    int16_t spray_base; /* each advance adds the weapon's spin heading */
    /* each advance adds the weapon's spin pitch */
    int16_t spray_heading;
    /* Place in the pool before dead shots were slid toward the front. */
    uint16_t link_index;
    /* Picture state of the weapon art. Twelve bytes, started and stepped as one block. */
    uint8_t weapon_art_state[0xc];
    /* The shadow uses the same twelve-byte picture state as the weapon art. */
    uint8_t weapon_shadow_state[0xc];
    oa_ref32 palette;          /* reference to the firing side's palette member */
    uint32_t step_divisor_src; /* divisor of the next step when the weapon timer is 0 */
    uint32_t step_numer;       /* numerator of the next step when the weapon timer is 0 */
    /* Match tick when the shot may leave its waiting state. An earlier tick leaves it waiting. */
    uint32_t ready_tick;
    /* the match step when the shot was created. A burst adds the weapon's burst rate. */
    uint32_t tick;
    uint8_t block_after_tick[8]; /* bytes carried with the shot */
    /* When the weapon timer is 0: (step_numer + 0x100000) / step_divisor_src, the division
     * unsigned, plus the tick. Otherwise the timer. Random decay is added after either. */
    uint32_t next_tick;
    /* Match tick when the next smoke puff is due. The weapon's smoke delay is added after each. */
    int32_t smoke_due;
    oa_ref32 target; /* cleared when the slot is taken, then set to the unit under fire */
    oa_ref32 owner;  /* the owning unit */
    /* 0 when the shot has not named a unit. Otherwise one more than that unit's place in the
     * unit window. */
    oa_ref32 hit_unit;
    /* ? rewritten when a dead shot is slid toward the front. 0 is none. Otherwise one more than
     * the linked shot's place in the pool. */
    oa_ref32 slide_link;
    uint8_t block_after_slide[4]; /* carried with the shot */
    /* Average of the cell's high and low corners, stored when the shot is tested against the map. */
    int16_t sample_height;
    /* copied from the weapon burst. While this is not 0 the shot waits out the burst. A clone
     * copies the whole record and stores 0 here. */
    uint16_t burst_left;
    int16_t script_arg; /* passed with the owner into the unit script */
    uint8_t owner_byte; /* the owning unit's player byte */
    oa_ref32 model;     /* cleared when a slot is taken, then set to the selected model */

    union {
        uint8_t stopped; /* cleared at launch and set on contact */
        /* A flame carries the flag and its predicted end point together. */
        uint8_t block_after_cleared[0x0d];
    };

    oa_ref32 effect;                /* released when the shot ends */
    oa_ref32 object_a;              /* ? released when the shot ends. */
    oa_ref32 object_b;              /* ? released when the shot ends. */
    oa_ref32 object_c;              /* ? released when the shot ends. */
    uint8_t block_after_objects[4]; /* bytes carried with the shot */
    /* the wandering shot's own random state. Set when the shot is created from the firing weapon
     * slot's two aim words, then advanced by each draw. */
    uint32_t wander_seed;
    uint8_t block_after_wander_seed[0x1c]; /* bytes carried with the shot */
    /* OA_KINGDOMS_SHOT_DEAD is bit 1. The creator writes bits 2 and 3 from the low two bits of
     * its argument. */
    uint32_t flags;
} KingdomsShot;

/* The shot array. OA_KINGDOMS_SHOT_CAPACITY slots, each one shot. */
typedef struct KingdomsShotPool {
    KingdomsShot shots[OA_KINGDOMS_SHOT_CAPACITY];
} KingdomsShotPool;

/* One explosion class. A weapon stores the class index, or OA_KINGDOMS_NO_EXPLOSION. */
typedef struct KingdomsExplosionClass {
    oa_ref32 name;       /* copy of the section name */
    int32_t child_count; /* how many numbered children were read */
    /* separate allocation of child_count references. Each child is a picture file and an anim,
     * and the sequence byte at index 2 is set to 0. */
    oa_ref32 sequences;
} KingdomsExplosionClass;

/* One damage-flame sequence. */
typedef struct KingdomsDamageFlame {
    oa_ref32 sequence; /* one picture file and anim. A null sequence is not appended. */
} KingdomsDamageFlame;

/* One damage-flame list. The three lists are smallflame, mediumflame and largeflame. The names
 * are case-sensitive. Any other name is skipped. */
typedef struct KingdomsDamageFlamePool {
    int32_t count;    /* how many sequences were appended */
    oa_ref32 entries; /* the sequence list. It grows by one slot past the count. */
} KingdomsDamageFlamePool;

/* One effect. The record is not a multiple of four bytes. */
typedef struct KingdomsEffect {
    oa_ref32 name;    /* copy of the section name */
    int32_t width;    /* default 0 */
    int32_t height;   /* default 0 */
    oa_ref32 surface; /* ? one of the two results of creating a surface of this size */
    oa_ref32 pitch;   /* ? the other result of creating that surface */
    int32_t anchor_x; /* default 0 */
    int32_t anchor_y; /* default 0 */
    /* default 0x400. Creation writes the same value, then the loader overwrites it. */
    int32_t max_particles;
    int32_t start_intensity; /* default 0x10, then shifted left 8, so 0x1000 */
    /* trunc(file times 256). A missing key stores 256. Creation first writes 0xFFFFFF00 and the
     * loader overwrites it. */
    int32_t fade_speed;
    uint8_t rise;        /* 0 or 1. Default 0. */
    uint8_t translucent; /* 0 or 1. Default 0. */
    /* ? high byte of the effect record, stored when the effect is created. Not a file key. */
    uint8_t this_high_byte;
    uint8_t block_after_high_byte[3]; /* bytes carried with the effect */
    /* first of the emitter list. The three words are the list's first, last and limit. They are
     * not aligned to four bytes. */
    oa_ref32 emitters_begin;
    oa_ref32 emitters_end; /* last of the emitter list */
    oa_ref32 emitters_cap; /* limit of the emitter list */
    /* 256 colours in file byte order. A colour child writes one entry. A ramp writes indexes
     * from the start inclusive to the end exclusive, then the exact end colour. The effect fails
     * when the end index is below the start. */
    uint32_t palette[OA_KINGDOMS_PALETTE_COUNT];
    oa_ref32 palette_handle; /* renderer handle for the palette */
    /* 256 packed colours. The high nibble of the third colour byte is in bits 0 through 3, the
     * second colour byte in bits 4 through 7, the first colour byte in bits 8 through 11, and
     * the index divided by the high byte of start_intensity above that. */
    uint16_t packed[OA_KINGDOMS_PALETTE_COUNT];
    uint32_t tail_a; /* zero from creation. Not a file key. */
    uint32_t tail_b; /* zero from creation. Not a file key. */
    uint32_t tail_c; /* zero from creation. Not a file key. */
    /* ? high byte of the effect record, stored when the effect is created. Not a file key. */
    uint8_t tail_byte;
    uint8_t block_after_tail_byte[3]; /* bytes carried with the effect */
    /* a 32-byte list node whose first two words point at the node when the effect is created.
     * The node is not stored in this record. */
    oa_ref32 list_head;
    uint32_t tail_d; /* zero from creation. Not a file key. */
    uint32_t tail_e; /* zero from creation. Not a file key. */
} KingdomsEffect;

/* Burst emitter. */
typedef struct KingdomsEmitterBurst {
    oa_ref32 operations; /* operation table */
    /* copy of the section name. The copy length is not clamped. */
    char name[OA_KINGDOMS_EMITTER_NAME_BYTES];
    int32_t x;                /* the integer key shifted left 8. Default 0. */
    int32_t y;                /* the integer key shifted left 8. Default 0. */
    int32_t update_rate;      /* integer key updateRate. Default 0. */
    int32_t update_rate_copy; /* the same value as update_rate. Burst ends with this field. */
} KingdomsEmitterBurst;

/* Line-lightning emitter. */
typedef struct KingdomsEmitterLightning {
    oa_ref32 operations; /* operation table */
    /* copy of the section name. The copy length is not clamped. */
    char name[OA_KINGDOMS_EMITTER_NAME_BYTES];
    int32_t x;                   /* the integer key shifted left 8. Default 0. */
    int32_t y;                   /* the integer key shifted left 8. Default 0. */
    int32_t update_rate;         /* integer key updateRate. Default 0. */
    int32_t update_rate_copy;    /* the same value as update_rate. Both stores hold updateRate. */
    int32_t x1;                  /* the integer key shifted left 8. Default 0. */
    int32_t y1;                  /* the integer key shifted left 8. Default 0. */
    uint8_t fade;                /* 0 or 1. Default 0. */
    uint8_t block_after_fade[4]; /* bytes carried with the record */
} KingdomsEmitterLightning;

/* Spray emitter. */
typedef struct KingdomsEmitterSpray {
    oa_ref32 operations; /* operation table */
    /* copy of the section name. The copy length is not clamped. */
    char name[OA_KINGDOMS_EMITTER_NAME_BYTES];
    int32_t x;                /* the integer key shifted left 8. Default 0. */
    int32_t y;                /* the integer key shifted left 8. Default 0. */
    int32_t update_rate;      /* integer key updateRate. Default 0. */
    int32_t update_rate_copy; /* the same value as update_rate. Both stores hold updateRate. */
    int32_t dx_min;           /* trunc(file times 256) */
    int32_t dx_max;           /* trunc(file times 256) */
    int32_t dy_min;           /* trunc(file times 256) */
    int32_t dy_max;           /* trunc(file times 256) */
} KingdomsEmitterSpray;

/* Where a feature is in one of its sequences. The loader clears frame, remaining, repeat and
 * sequence, and starting a sequence writes those four. */
typedef struct KingdomsFeatureCursor {
    uint16_t frame;
    uint16_t remaining; /* ticks left on the frame */
    uint8_t repeat;
    uint8_t block_after_repeat[3];
    oa_ref32 sequence;
} KingdomsFeatureCursor;

/* One feature definition. The picture path sets the picture bit. The model path clears it. */
typedef struct KingdomsFeature {
    char name[OA_KINGDOMS_FEATURE_NAME_BYTES]; /* 128 bytes. A name of that length has no NUL. */
    /* a missing key copies an empty string */
    char description[OA_KINGDOMS_FEATURE_DESCRIPTION_BYTES];
    uint16_t footprint_x; /* default 0 */
    uint16_t footprint_z; /* default 0 */
    /* hash of the lowercased DamageCategory name, or 0 when the key is absent. The hash is the
     * one on a damage node. */
    uint32_t damage_category;
    /* set to -1, then the class id. Set back to -1 when the delay ticks are not greater than 0.
     * A missing class leaves the delay and the variance unwritten. When the class id is at least
     * 0, a missing delay of -1 second is -30 ticks, so the class is cleared, and the variance is
     * still stored. */
    int32_t sound_class;
    /* ticks, seconds times 30 truncated toward zero. Written only when the class id was at least
     * 0. */
    int32_t sound_delay;
    /* ticks, seconds times 30 truncated toward zero. Written only when the class id was at least
     * 0, including after the class is cleared. */
    int32_t sound_variance;
    /* picture path. A reuse match stores the six bytes REUSE plus a NUL, and the picture
     * reference is 0. A name of 16 bytes has no NUL. Left as the array growth left it on the
     * model path. */
    char filename[OA_KINGDOMS_FEATURE_FILENAME_BYTES];
    /* loaded picture file, or 0 on a reuse match. Left as the array growth left it on the model
     * path. */
    oa_ref32 gaf;
    oa_ref32 seq_name;        /* picture path. 0 when the key is absent. */
    oa_ref32 seq_name_shadow; /* picture path. 0 when the key is absent. */
    oa_ref32 seq_name_burn; /* sequence. When present, the sequence byte at index 2 starts at 0. */
    /* sequence. When present, the sequence byte at index 2 is set to 0. */
    oa_ref32 seq_name_burn_shadow;
    oa_ref32 seq_name_die; /* sequence. When present, the sequence byte at index 2 is set to 0. */
    oa_ref32
        seq_name_die_shadow; /* sequence. When present, the sequence byte at index 2 is set to 0. */
    KingdomsFeatureCursor animation_cursor; /* picture sequence */
    KingdomsFeatureCursor shadow_cursor;    /* shadow sequence */
    /* one string is both the picture file and the anim. Also sets the burn sequence byte at
     * index 2 to 1 when the burn sequence is present. */
    oa_ref32 seq_name_front_flame;
    /* one string is both the picture file and the anim. Also sets the burn sequence byte at
     * index 2 to 1 when the burn sequence is present. */
    oa_ref32 seq_name_back_flame;
    /* set on the model path. That path clears the picture bit, and the sequence fields stay as
     * the array growth left them. */
    oa_ref32 model;
    oa_ref32 stone;       /* the matched side's stone picture, or 0 when no side matches */
    oa_ref32 frozen;      /* the matched side's frozen picture, or 0 when no side matches */
    oa_ref32 palette;     /* the matched side's palette, or a reference into the match record */
    oa_ref32 burn_weapon; /* weapon definition from the BurnWeapon section, or 0 */
    uint16_t spark_time;  /* ticks, seconds times 30 truncated toward zero. Default 0. */
    uint16_t damage;      /* integer. Default 0. No scale. */
    float energy;         /* no scale. Default 0. */
    /* missing key stores OA_KINGDOMS_NO_FEATURE. A present key stores the index, loading that
     * feature when it is not already loaded. A later pass reads the index as 16 bits. */
    uint16_t dead_feature;
    /* missing key stores OA_KINGDOMS_NO_FEATURE. A present key stores the index, as dead_feature
     * does. */
    uint16_t burnt_feature;
    uint32_t decompose_time; /* ticks in the low 16 bits. The high half is 0. */
    float sacred_site;       /* no scale. Default 0. */
    uint8_t height;          /* the low byte. Default 0. */
    uint8_t spread_chance;   /* the low byte. Default 0. */
    uint8_t unwritten[2];    /* neither pass writes these two bytes */
    /* bits 0 through 18 are written. Bits 19 through 31 stay as the record was created, except
     * bit 17, which both passes write. */
    uint32_t flags;
} KingdomsFeature;

#pragma pack(pop)

OA_ASSERT_SIZE(KingdomsWeapon, 0xd8);
OA_ASSERT_OFFSET(KingdomsWeapon, name, 0x0);
OA_ASSERT_OFFSET(KingdomsWeapon, behavior, 0x40);
OA_ASSERT_OFFSET(KingdomsWeapon, damage, 0x44);
OA_ASSERT_OFFSET(KingdomsWeapon, model, 0x48);
OA_ASSERT_OFFSET(KingdomsWeapon, veteran_model, 0x4c);
OA_ASSERT_OFFSET(KingdomsWeapon, veteran_level, 0x50);
OA_ASSERT_OFFSET(KingdomsWeapon, weapon_art, 0x54);
OA_ASSERT_OFFSET(KingdomsWeapon, shadow, 0x58);
OA_ASSERT_OFFSET(KingdomsWeapon, button_up, 0x5c);
OA_ASSERT_OFFSET(KingdomsWeapon, button_down, 0x60);
OA_ASSERT_OFFSET(KingdomsWeapon, button_disabled, 0x64);
OA_ASSERT_OFFSET(KingdomsWeapon, button_selected, 0x68);
OA_ASSERT_OFFSET(KingdomsWeapon, explosion_class, 0x6c);
OA_ASSERT_OFFSET(KingdomsWeapon, water_or_lava_class, 0x70);
OA_ASSERT_OFFSET(KingdomsWeapon, lightmap, 0x74);
OA_ASSERT_OFFSET(KingdomsWeapon, smoke_delay, 0x78);
OA_ASSERT_OFFSET(KingdomsWeapon, nimbus_time, 0x7c);
OA_ASSERT_OFFSET(KingdomsWeapon, shake_magnitude, 0x80);
OA_ASSERT_OFFSET(KingdomsWeapon, shake_duration, 0x84);
OA_ASSERT_OFFSET(KingdomsWeapon, damage_default, 0x88);
OA_ASSERT_OFFSET(KingdomsWeapon, area_of_effect, 0x8a);
OA_ASSERT_OFFSET(KingdomsWeapon, edge_effectiveness, 0x8c);
OA_ASSERT_OFFSET(KingdomsWeapon, range, 0x90);
OA_ASSERT_OFFSET(KingdomsWeapon, min_range, 0x94);
OA_ASSERT_OFFSET(KingdomsWeapon, coverage, 0x98);
OA_ASSERT_OFFSET(KingdomsWeapon, reload_time, 0x9c);
OA_ASSERT_OFFSET(KingdomsWeapon, switch_reload_time, 0x9e);
OA_ASSERT_OFFSET(KingdomsWeapon, weapon_timer, 0xa0);
OA_ASSERT_OFFSET(KingdomsWeapon, turn_rate, 0xa2);
OA_ASSERT_OFFSET(KingdomsWeapon, burst, 0xa4);
OA_ASSERT_OFFSET(KingdomsWeapon, burst_rate, 0xa6);
OA_ASSERT_OFFSET(KingdomsWeapon, spray_angle, 0xa8);
OA_ASSERT_OFFSET(KingdomsWeapon, random_decay, 0xaa);
OA_ASSERT_OFFSET(KingdomsWeapon, sound_start, 0xac);
OA_ASSERT_OFFSET(KingdomsWeapon, sound_hit, 0xae);
OA_ASSERT_OFFSET(KingdomsWeapon, sound_hit_class, 0xb0);
OA_ASSERT_OFFSET(KingdomsWeapon, sound_water, 0xb4);
OA_ASSERT_OFFSET(KingdomsWeapon, hold_time, 0xb6);
OA_ASSERT_OFFSET(KingdomsWeapon, spin_roll, 0xb8);
OA_ASSERT_OFFSET(KingdomsWeapon, spin_heading, 0xba);
OA_ASSERT_OFFSET(KingdomsWeapon, spin_pitch, 0xbc);
OA_ASSERT_OFFSET(KingdomsWeapon, rock_unit, 0xbe);
OA_ASSERT_OFFSET(KingdomsWeapon, aim_tolerance, 0xc0);
OA_ASSERT_OFFSET(KingdomsWeapon, hover_attack_distance, 0xc2);
OA_ASSERT_OFFSET(KingdomsWeapon, hover_attack_altitude, 0xc4);
OA_ASSERT_OFFSET(KingdomsWeapon, air_to_air_distance, 0xc6);
OA_ASSERT_OFFSET(KingdomsWeapon, flags, 0xc8);
OA_ASSERT_OFFSET(KingdomsWeapon, velocity_step, 0xcc);
OA_ASSERT_OFFSET(KingdomsWeapon, velocity_divisor, 0xd0);
OA_ASSERT_OFFSET(KingdomsWeapon, mana_per_shot, 0xd4);

OA_ASSERT_SIZE(KingdomsMeleeBehavior, 0x4);
OA_ASSERT_OFFSET(KingdomsMeleeBehavior, operations, 0x0);

OA_ASSERT_SIZE(KingdomsLineOfSightBehavior, 0x4);

OA_ASSERT_SIZE(KingdomsBallisticBehavior, 0xc);
OA_ASSERT_OFFSET(KingdomsBallisticBehavior, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsBallisticBehavior, lob_preferred, 0x4);
OA_ASSERT_OFFSET(KingdomsBallisticBehavior, gravity_adjustment, 0x8);

OA_ASSERT_SIZE(KingdomsLightningWeapon, 0x38);
OA_ASSERT_OFFSET(KingdomsLightningWeapon, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsLightningWeapon, bolt_count, 0x4);
OA_ASSERT_OFFSET(KingdomsLightningWeapon, jagginess, 0x8);
OA_ASSERT_OFFSET(KingdomsLightningWeapon, inner_color, 0xc);
OA_ASSERT_OFFSET(KingdomsLightningWeapon, middle_color, 0x10);
OA_ASSERT_OFFSET(KingdomsLightningWeapon, outer_color, 0x14);
OA_ASSERT_OFFSET(KingdomsLightningWeapon, hardware_effect, 0x18);

OA_ASSERT_SIZE(KingdomsFlameWeapon, 0x2c);
OA_ASSERT_OFFSET(KingdomsFlameWeapon, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsFlameWeapon, emit_time, 0x4);
OA_ASSERT_OFFSET(KingdomsFlameWeapon, block_after_emittime, 0x8);
OA_ASSERT_OFFSET(KingdomsFlameWeapon, kind, 0x28);

OA_ASSERT_SIZE(KingdomsRemoteBehavior, 0x30);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, shot_art, 0x4);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, sprite_count, 0x8);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, ring_count, 0xc);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, ring_duration, 0x10);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, ring_delay, 0x14);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, section_high_byte, 0x18);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, block_after_section_high_byte, 0x19);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, radius_begin, 0x1c);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, radius_end, 0x20);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, radius_cap, 0x24);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, buildup_time, 0x28);
OA_ASSERT_OFFSET(KingdomsRemoteBehavior, decay_time, 0x2c);

OA_ASSERT_SIZE(KingdomsHailBehavior, 0x38);
OA_ASSERT_OFFSET(KingdomsHailBehavior, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsHailBehavior, shot_art, 0x4);
OA_ASSERT_OFFSET(KingdomsHailBehavior, sprite_count, 0x8);
OA_ASSERT_OFFSET(KingdomsHailBehavior, ring_count, 0xc);
OA_ASSERT_OFFSET(KingdomsHailBehavior, ring_duration, 0x10);
OA_ASSERT_OFFSET(KingdomsHailBehavior, ring_delay, 0x14);
OA_ASSERT_OFFSET(KingdomsHailBehavior, section_high_byte, 0x18);
OA_ASSERT_OFFSET(KingdomsHailBehavior, block_after_section_high_byte, 0x19);
OA_ASSERT_OFFSET(KingdomsHailBehavior, radius_begin, 0x1c);
OA_ASSERT_OFFSET(KingdomsHailBehavior, radius_end, 0x20);
OA_ASSERT_OFFSET(KingdomsHailBehavior, radius_cap, 0x24);
OA_ASSERT_OFFSET(KingdomsHailBehavior, buildup_time, 0x28);
OA_ASSERT_OFFSET(KingdomsHailBehavior, decay_time, 0x2c);
OA_ASSERT_OFFSET(KingdomsHailBehavior, duration, 0x30);
OA_ASSERT_OFFSET(KingdomsHailBehavior, particles_per_second, 0x34);

OA_ASSERT_SIZE(KingdomsRemoteBolt, 0x45);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, shot_art, 0x4);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, sprite_count, 0x8);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, ring_count, 0xc);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, ring_duration, 0x10);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, ring_delay, 0x14);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, section_high_byte, 0x18);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, block_after_section_high_byte, 0x19);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, radius_begin, 0x1c);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, radius_end, 0x20);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, radius_cap, 0x24);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, buildup_time, 0x28);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, decay_time, 0x2c);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, bolt_count, 0x30);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, jagginess, 0x34);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, inner_color, 0x38);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, middle_color, 0x3c);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, outer_color, 0x40);
OA_ASSERT_OFFSET(KingdomsRemoteBolt, show_effect, 0x44);

OA_ASSERT_SIZE(KingdomsGuidedBehavior, 0x8);
OA_ASSERT_OFFSET(KingdomsGuidedBehavior, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsGuidedBehavior, guided_turn, 0x4);

OA_ASSERT_SIZE(KingdomsWanderingBehavior, 0x1c);
OA_ASSERT_OFFSET(KingdomsWanderingBehavior, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsWanderingBehavior, wander_start_art, 0x4);
OA_ASSERT_OFFSET(KingdomsWanderingBehavior, wander_loop_art, 0x8);
OA_ASSERT_OFFSET(KingdomsWanderingBehavior, wander_end_art, 0xc);
OA_ASSERT_OFFSET(KingdomsWanderingBehavior, wander_duration, 0x10);
OA_ASSERT_OFFSET(KingdomsWanderingBehavior, variation_time, 0x14);
OA_ASSERT_OFFSET(KingdomsWanderingBehavior, max_variation, 0x18);

OA_ASSERT_SIZE(KingdomsDamageHeader, 0x14);
OA_ASSERT_OFFSET(KingdomsDamageHeader, section_high_byte_0, 0x0);
OA_ASSERT_OFFSET(KingdomsDamageHeader, section_high_byte_1, 0x1);
OA_ASSERT_OFFSET(KingdomsDamageHeader, block_after_section_high_byte_1, 0x2);
OA_ASSERT_OFFSET(KingdomsDamageHeader, head, 0x4);
OA_ASSERT_OFFSET(KingdomsDamageHeader, nil, 0x8);
OA_ASSERT_OFFSET(KingdomsDamageHeader, insert_always, 0xc);
OA_ASSERT_OFFSET(KingdomsDamageHeader, block_after_insert_always, 0xd);
OA_ASSERT_OFFSET(KingdomsDamageHeader, count, 0x10);

OA_ASSERT_SIZE(KingdomsDamageNode, 0x18);
OA_ASSERT_OFFSET(KingdomsDamageNode, left, 0x0);
OA_ASSERT_OFFSET(KingdomsDamageNode, parent, 0x4);
OA_ASSERT_OFFSET(KingdomsDamageNode, right, 0x8);
OA_ASSERT_OFFSET(KingdomsDamageNode, hash, 0xc);
OA_ASSERT_OFFSET(KingdomsDamageNode, damage, 0x10);
OA_ASSERT_OFFSET(KingdomsDamageNode, colour, 0x14);
OA_ASSERT_OFFSET(KingdomsDamageNode, nil_flag, 0x15);
OA_ASSERT_OFFSET(KingdomsDamageNode, block_after_nil_flag, 0x16);

OA_ASSERT_SIZE(KingdomsShot, 0xdc);
OA_ASSERT_OFFSET(KingdomsShot, weapon, 0x0);
OA_ASSERT_OFFSET(KingdomsShot, live_x, 0x4);
OA_ASSERT_OFFSET(KingdomsShot, live_y, 0x8);
OA_ASSERT_OFFSET(KingdomsShot, live_z, 0xc);
OA_ASSERT_OFFSET(KingdomsShot, block_after_live, 0x10);
OA_ASSERT_OFFSET(KingdomsShot, step_component_a, 0x1c);
OA_ASSERT_OFFSET(KingdomsShot, step_y, 0x20);
OA_ASSERT_OFFSET(KingdomsShot, step_component_b, 0x24);
OA_ASSERT_OFFSET(KingdomsShot, pos_a, 0x28);
OA_ASSERT_OFFSET(KingdomsShot, pos_b, 0x2c);
OA_ASSERT_OFFSET(KingdomsShot, pos_c, 0x30);
OA_ASSERT_OFFSET(KingdomsShot, roll, 0x34);
OA_ASSERT_OFFSET(KingdomsShot, spray_base, 0x36);
OA_ASSERT_OFFSET(KingdomsShot, spray_heading, 0x38);
OA_ASSERT_OFFSET(KingdomsShot, link_index, 0x3a);
OA_ASSERT_OFFSET(KingdomsShot, weapon_art_state, 0x3c);
OA_ASSERT_OFFSET(KingdomsShot, weapon_shadow_state, 0x48);
OA_ASSERT_OFFSET(KingdomsShot, palette, 0x54);
OA_ASSERT_OFFSET(KingdomsShot, step_divisor_src, 0x58);
OA_ASSERT_OFFSET(KingdomsShot, step_numer, 0x5c);
OA_ASSERT_OFFSET(KingdomsShot, ready_tick, 0x60);
OA_ASSERT_OFFSET(KingdomsShot, tick, 0x64);
OA_ASSERT_OFFSET(KingdomsShot, block_after_tick, 0x68);
OA_ASSERT_OFFSET(KingdomsShot, next_tick, 0x70);
OA_ASSERT_OFFSET(KingdomsShot, smoke_due, 0x74);
OA_ASSERT_OFFSET(KingdomsShot, target, 0x78);
OA_ASSERT_OFFSET(KingdomsShot, owner, 0x7c);
OA_ASSERT_OFFSET(KingdomsShot, hit_unit, 0x80);
OA_ASSERT_OFFSET(KingdomsShot, slide_link, 0x84);
OA_ASSERT_OFFSET(KingdomsShot, block_after_slide, 0x88);
OA_ASSERT_OFFSET(KingdomsShot, sample_height, 0x8c);
OA_ASSERT_OFFSET(KingdomsShot, burst_left, 0x8e);
OA_ASSERT_OFFSET(KingdomsShot, script_arg, 0x90);
OA_ASSERT_OFFSET(KingdomsShot, owner_byte, 0x92);
OA_ASSERT_OFFSET(KingdomsShot, model, 0x93);
OA_ASSERT_OFFSET(KingdomsShot, stopped, 0x97);
OA_ASSERT_OFFSET(KingdomsShot, block_after_cleared, 0x97);
OA_ASSERT_OFFSET(KingdomsShot, effect, 0xa4);
OA_ASSERT_OFFSET(KingdomsShot, object_a, 0xa8);
OA_ASSERT_OFFSET(KingdomsShot, object_b, 0xac);
OA_ASSERT_OFFSET(KingdomsShot, object_c, 0xb0);
OA_ASSERT_OFFSET(KingdomsShot, block_after_objects, 0xb4);
OA_ASSERT_OFFSET(KingdomsShot, wander_seed, 0xb8);
OA_ASSERT_OFFSET(KingdomsShot, block_after_wander_seed, 0xbc);
OA_ASSERT_OFFSET(KingdomsShot, flags, 0xd8);

OA_ASSERT_SIZE(KingdomsShotPool, OA_KINGDOMS_SHOT_CAPACITY * 0xdc);
OA_ASSERT_OFFSET(KingdomsShotPool, shots, 0x0);

OA_ASSERT_SIZE(KingdomsExplosionClass, 0xc);
OA_ASSERT_OFFSET(KingdomsExplosionClass, name, 0x0);
OA_ASSERT_OFFSET(KingdomsExplosionClass, child_count, 0x4);
OA_ASSERT_OFFSET(KingdomsExplosionClass, sequences, 0x8);

OA_ASSERT_SIZE(KingdomsDamageFlame, 0x4);
OA_ASSERT_OFFSET(KingdomsDamageFlame, sequence, 0x0);

OA_ASSERT_SIZE(KingdomsDamageFlamePool, 0x8);
OA_ASSERT_OFFSET(KingdomsDamageFlamePool, count, 0x0);
OA_ASSERT_OFFSET(KingdomsDamageFlamePool, entries, 0x4);

OA_ASSERT_SIZE(KingdomsEffect, 0x65a);
OA_ASSERT_OFFSET(KingdomsEffect, name, 0x0);
OA_ASSERT_OFFSET(KingdomsEffect, width, 0x4);
OA_ASSERT_OFFSET(KingdomsEffect, height, 0x8);
OA_ASSERT_OFFSET(KingdomsEffect, surface, 0xc);
OA_ASSERT_OFFSET(KingdomsEffect, pitch, 0x10);
OA_ASSERT_OFFSET(KingdomsEffect, anchor_x, 0x14);
OA_ASSERT_OFFSET(KingdomsEffect, anchor_y, 0x18);
OA_ASSERT_OFFSET(KingdomsEffect, max_particles, 0x1c);
OA_ASSERT_OFFSET(KingdomsEffect, start_intensity, 0x20);
OA_ASSERT_OFFSET(KingdomsEffect, fade_speed, 0x24);
OA_ASSERT_OFFSET(KingdomsEffect, rise, 0x28);
OA_ASSERT_OFFSET(KingdomsEffect, translucent, 0x29);
OA_ASSERT_OFFSET(KingdomsEffect, this_high_byte, 0x2a);
OA_ASSERT_OFFSET(KingdomsEffect, block_after_high_byte, 0x2b);
OA_ASSERT_OFFSET(KingdomsEffect, emitters_begin, 0x2e);
OA_ASSERT_OFFSET(KingdomsEffect, emitters_end, 0x32);
OA_ASSERT_OFFSET(KingdomsEffect, emitters_cap, 0x36);
OA_ASSERT_OFFSET(KingdomsEffect, palette, 0x3a);
OA_ASSERT_OFFSET(KingdomsEffect, palette_handle, 0x43a);
OA_ASSERT_OFFSET(KingdomsEffect, packed, 0x43e);
OA_ASSERT_OFFSET(KingdomsEffect, tail_a, 0x63e);
OA_ASSERT_OFFSET(KingdomsEffect, tail_b, 0x642);
OA_ASSERT_OFFSET(KingdomsEffect, tail_c, 0x646);
OA_ASSERT_OFFSET(KingdomsEffect, tail_byte, 0x64a);
OA_ASSERT_OFFSET(KingdomsEffect, block_after_tail_byte, 0x64b);
OA_ASSERT_OFFSET(KingdomsEffect, list_head, 0x64e);
OA_ASSERT_OFFSET(KingdomsEffect, tail_d, 0x652);
OA_ASSERT_OFFSET(KingdomsEffect, tail_e, 0x656);

OA_ASSERT_SIZE(KingdomsEmitterBurst, 0x34);
OA_ASSERT_OFFSET(KingdomsEmitterBurst, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsEmitterBurst, name, 0x4);
OA_ASSERT_OFFSET(KingdomsEmitterBurst, x, 0x24);
OA_ASSERT_OFFSET(KingdomsEmitterBurst, y, 0x28);
OA_ASSERT_OFFSET(KingdomsEmitterBurst, update_rate, 0x2c);
OA_ASSERT_OFFSET(KingdomsEmitterBurst, update_rate_copy, 0x30);

OA_ASSERT_SIZE(KingdomsEmitterLightning, 0x41);
OA_ASSERT_OFFSET(KingdomsEmitterLightning, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsEmitterLightning, name, 0x4);
OA_ASSERT_OFFSET(KingdomsEmitterLightning, x, 0x24);
OA_ASSERT_OFFSET(KingdomsEmitterLightning, y, 0x28);
OA_ASSERT_OFFSET(KingdomsEmitterLightning, update_rate, 0x2c);
OA_ASSERT_OFFSET(KingdomsEmitterLightning, update_rate_copy, 0x30);
OA_ASSERT_OFFSET(KingdomsEmitterLightning, x1, 0x34);
OA_ASSERT_OFFSET(KingdomsEmitterLightning, y1, 0x38);
OA_ASSERT_OFFSET(KingdomsEmitterLightning, fade, 0x3c);
OA_ASSERT_OFFSET(KingdomsEmitterLightning, block_after_fade, 0x3d);

OA_ASSERT_SIZE(KingdomsEmitterSpray, 0x44);
OA_ASSERT_OFFSET(KingdomsEmitterSpray, operations, 0x0);
OA_ASSERT_OFFSET(KingdomsEmitterSpray, name, 0x4);
OA_ASSERT_OFFSET(KingdomsEmitterSpray, x, 0x24);
OA_ASSERT_OFFSET(KingdomsEmitterSpray, y, 0x28);
OA_ASSERT_OFFSET(KingdomsEmitterSpray, update_rate, 0x2c);
OA_ASSERT_OFFSET(KingdomsEmitterSpray, update_rate_copy, 0x30);
OA_ASSERT_OFFSET(KingdomsEmitterSpray, dx_min, 0x34);
OA_ASSERT_OFFSET(KingdomsEmitterSpray, dx_max, 0x38);
OA_ASSERT_OFFSET(KingdomsEmitterSpray, dy_min, 0x3c);
OA_ASSERT_OFFSET(KingdomsEmitterSpray, dy_max, 0x40);

OA_ASSERT_SIZE(KingdomsFeatureCursor, 0xc);
OA_ASSERT_OFFSET(KingdomsFeatureCursor, frame, 0x0);
OA_ASSERT_OFFSET(KingdomsFeatureCursor, remaining, 0x2);
OA_ASSERT_OFFSET(KingdomsFeatureCursor, repeat, 0x4);
OA_ASSERT_OFFSET(KingdomsFeatureCursor, block_after_repeat, 0x5);
OA_ASSERT_OFFSET(KingdomsFeatureCursor, sequence, 0x8);

OA_ASSERT_SIZE(KingdomsFeature, 0x140);
OA_ASSERT_OFFSET(KingdomsFeature, name, 0x0);
OA_ASSERT_OFFSET(KingdomsFeature, description, 0x80);
OA_ASSERT_OFFSET(KingdomsFeature, footprint_x, 0xb0);
OA_ASSERT_OFFSET(KingdomsFeature, footprint_z, 0xb2);
OA_ASSERT_OFFSET(KingdomsFeature, damage_category, 0xb4);
OA_ASSERT_OFFSET(KingdomsFeature, sound_class, 0xb8);
OA_ASSERT_OFFSET(KingdomsFeature, sound_delay, 0xbc);
OA_ASSERT_OFFSET(KingdomsFeature, sound_variance, 0xc0);
OA_ASSERT_OFFSET(KingdomsFeature, filename, 0xc4);
OA_ASSERT_OFFSET(KingdomsFeature, gaf, 0xd4);
OA_ASSERT_OFFSET(KingdomsFeature, seq_name, 0xd8);
OA_ASSERT_OFFSET(KingdomsFeature, seq_name_shadow, 0xdc);
OA_ASSERT_OFFSET(KingdomsFeature, seq_name_burn, 0xe0);
OA_ASSERT_OFFSET(KingdomsFeature, seq_name_burn_shadow, 0xe4);
OA_ASSERT_OFFSET(KingdomsFeature, seq_name_die, 0xe8);
OA_ASSERT_OFFSET(KingdomsFeature, seq_name_die_shadow, 0xec);
OA_ASSERT_OFFSET(KingdomsFeature, animation_cursor, 0xf0);
OA_ASSERT_OFFSET(KingdomsFeature, shadow_cursor, 0xfc);
OA_ASSERT_OFFSET(KingdomsFeature, seq_name_front_flame, 0x108);
OA_ASSERT_OFFSET(KingdomsFeature, seq_name_back_flame, 0x10c);
OA_ASSERT_OFFSET(KingdomsFeature, model, 0x110);
OA_ASSERT_OFFSET(KingdomsFeature, stone, 0x114);
OA_ASSERT_OFFSET(KingdomsFeature, frozen, 0x118);
OA_ASSERT_OFFSET(KingdomsFeature, palette, 0x11c);
OA_ASSERT_OFFSET(KingdomsFeature, burn_weapon, 0x120);
OA_ASSERT_OFFSET(KingdomsFeature, spark_time, 0x124);
OA_ASSERT_OFFSET(KingdomsFeature, damage, 0x126);
OA_ASSERT_OFFSET(KingdomsFeature, energy, 0x128);
OA_ASSERT_OFFSET(KingdomsFeature, dead_feature, 0x12c);
OA_ASSERT_OFFSET(KingdomsFeature, burnt_feature, 0x12e);
OA_ASSERT_OFFSET(KingdomsFeature, decompose_time, 0x130);
OA_ASSERT_OFFSET(KingdomsFeature, sacred_site, 0x134);
OA_ASSERT_OFFSET(KingdomsFeature, height, 0x138);
OA_ASSERT_OFFSET(KingdomsFeature, spread_chance, 0x139);
OA_ASSERT_OFFSET(KingdomsFeature, unwritten, 0x13a);
OA_ASSERT_OFFSET(KingdomsFeature, flags, 0x13c);
OA_KINGDOMS_END

#endif

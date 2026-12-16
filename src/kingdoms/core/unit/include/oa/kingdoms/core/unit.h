// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/* Kingdoms unit records: the live unit, the unit definition, and the adjustment stored in a */
/* definition. A weapon slot and a definition refer to a weapon with a 32-bit slot. The weapon */
/* record itself is kept with the combat records. */
/* Every record is packed. Each record's size and each field's offset are pinned. The header */
/* compiles as C11 and as C++20. In C++ the types live in namespace oa::kingdoms. The struct tags */
/* carry a Kingdoms prefix, so one program can include both games' records. Fields hold the */
/* stored little-endian values. */
/* A reference to another record is a 32-bit slot. A block between named fields is bytes the */
/* engine carries with the record. A '?' at the start of a comment marks a tentative name. */
#ifndef OA_KINGDOMS_CORE_UNIT_H
#define OA_KINGDOMS_CORE_UNIT_H

#include "oa/base/layout.h"

#include <stdint.h>

/* This header does not include the other game. The namespace macros match the match records, so */
/* a translation unit may include both. */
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

/* One map cell, in 16.16 world units. */
#define OA_KINGDOMS_CELL 0x00100000

/* KingdomsUnit.flags. Creation sets the alive bit and clears the dying bit. */
/* The unit is alive. */
#define OA_KINGDOMS_UNIT_ALIVE 0x01000000u
/* Set when the definition's movement code is 0. */
#define OA_KINGDOMS_UNIT_STRUCTURE 0x02000000u
/* Copied from the definition's air-base trait. */
#define OA_KINGDOMS_UNIT_AIRBASE 0x04000000u
/* Copied from the definition's has-weapons trait. */
#define OA_KINGDOMS_UNIT_ARMED 0x08000000u
/* The unit is dying. Creation clears it. */
#define OA_KINGDOMS_UNIT_DYING 0x10000000u
/* Copied from the definition's starts-cloaked trait. */
#define OA_KINGDOMS_UNIT_CLOAKED 0x00000200u
/* Standing move order, in bits 16 and 17. */
#define OA_KINGDOMS_UNIT_MOVE_ORDER 0x00030000u
/* Standing fire order, in bits 18 and 19. */
#define OA_KINGDOMS_UNIT_FIRE_ORDER 0x000c0000u
/* Standing unit order, in bits 20 and 21. */
#define OA_KINGDOMS_UNIT_UNIT_ORDER 0x00300000u
/* Which weapon is selected, in the top two bits. */
#define OA_KINGDOMS_UNIT_WEAPON_SELECT 0xc0000000u

/* KingdomsUnit.dirty_bits. */
/* The script is dirty. */
#define OA_KINGDOMS_UNIT_SCRIPT_DIRTY 0x00000004u
/* Set when the active weapon changes. */
#define OA_KINGDOMS_UNIT_WEAPON_CHANGED 0x00000040u

/* KingdomsUnit.trigger_bits. */
/* Set before the create callback runs. */
#define OA_KINGDOMS_UNIT_TRIGGER_ARMED 0x80000000u

/* KingdomsWeaponSlot.flags, on each of the three slots. */
/* Set when the slot's weapon is stored. */
#define OA_KINGDOMS_SLOT_ATTACHED 0x0004u

/* KingdomsUnitDef.trait_flags. Two-bit orders are the low six bits. A standing unit order of 3 */
/* is stored as 2, and only then are the move and fire orders read. */
/* Standing move order, in bits 0 and 1. */
#define OA_KINGDOMS_TRAIT_STANDING_MOVE 0x00000003u
/* Standing fire order, in bits 2 and 3. */
#define OA_KINGDOMS_TRAIT_STANDING_FIRE 0x0000000cu
/* Standing unit order, in bits 4 and 5. */
#define OA_KINGDOMS_TRAIT_STANDING_ORDER 0x00000030u
/* The unit starts cloaked. */
#define OA_KINGDOMS_TRAIT_INIT_CLOAKED 0x00000040u
/* The unit can be downloaded. */
#define OA_KINGDOMS_TRAIT_DOWNLOADABLE 0x00000080u
/* The unit builds. */
#define OA_KINGDOMS_TRAIT_BUILDER 0x00000100u
/* The unit is an air base. */
#define OA_KINGDOMS_TRAIT_AIRBASE 0x00000200u
/* The unit upgrades targeting. */
#define OA_KINGDOMS_TRAIT_TARGETING_UPGRADE 0x00000400u
/* The unit flies. */
#define OA_KINGDOMS_TRAIT_CAN_FLY 0x00000800u
/* The unit hovers. */
#define OA_KINGDOMS_TRAIT_CAN_HOVER 0x00001000u
/* The unit teleports. */
#define OA_KINGDOMS_TRAIT_TELEPORTER 0x00002000u
/* The unit's damage is hidden. */
#define OA_KINGDOMS_TRAIT_HIDE_DAMAGE 0x00004000u
/* The unit draws fire. */
#define OA_KINGDOMS_TRAIT_SHOOT_ME 0x00008000u
/* The unit has a weapon. */
#define OA_KINGDOMS_TRAIT_HAS_WEAPONS 0x00010000u
/* The unit is in its armored state. */
#define OA_KINGDOMS_TRAIT_ARMORED 0x00020000u
/* The unit activates when it finishes building. */
#define OA_KINGDOMS_TRAIT_ACTIVATE_WHEN_BUILT 0x00040000u
/* The unit floats. */
#define OA_KINGDOMS_TRAIT_FLOATER 0x00080000u
/* The unit stays upright. */
#define OA_KINGDOMS_TRAIT_UPRIGHT 0x00100000u
/* The unit travels on water and land. */
#define OA_KINGDOMS_TRAIT_AMPHIBIOUS 0x00200000u
/* The cruise altitude is sign-extended. */
#define OA_KINGDOMS_TRAIT_CRUISE_SIGNED 0x00400000u
/* The definition is kept. A rejected definition is removed. */
#define OA_KINGDOMS_TRAIT_ACCEPTED 0x00800000u
/* The unit is a feature. */
#define OA_KINGDOMS_TRAIT_FEATURE 0x01000000u
/* The unit casts no shadow. */
#define OA_KINGDOMS_TRAIT_NO_SHADOW 0x02000000u
/* A paralyzer does not stop the unit. */
#define OA_KINGDOMS_TRAIT_IMMUNE_PARALYZER 0x04000000u
/* The unit hovers while it attacks. */
#define OA_KINGDOMS_TRAIT_HOVER_ATTACK 0x08000000u
/* The unit detonates on its target. */
#define OA_KINGDOMS_TRAIT_KAMIKAZE 0x10000000u
/* The unit shoots down weapons. */
#define OA_KINGDOMS_TRAIT_ANTI_WEAPONS 0x20000000u
/* The unit digs. */
#define OA_KINGDOMS_TRAIT_DIGGER 0x40000000u
/* The unit is a wind generator. */
#define OA_KINGDOMS_TRAIT_WIND 0x80000000u

/* KingdomsUnitDef.capability_flags. */
/* The unit may be given a standing move order. */
#define OA_KINGDOMS_CAP_MOBILE_STAND 0x00000001u
/* The unit may be given a standing fire order. */
#define OA_KINGDOMS_CAP_FIRE_STAND 0x00000002u
/* The unit may be given a standing unit order. */
#define OA_KINGDOMS_CAP_UNIT_STAND 0x00000004u
/* The unit can be switched on and off. */
#define OA_KINGDOMS_CAP_ON_OFF 0x00000008u
/* The unit can be ordered to stop. */
#define OA_KINGDOMS_CAP_CAN_STOP 0x00000010u
/* The first weapon is present. */
#define OA_KINGDOMS_CAP_WEAPON1 0x00000020u
/* The unit can guard. */
#define OA_KINGDOMS_CAP_CAN_GUARD 0x00000040u
/* The unit can patrol. */
#define OA_KINGDOMS_CAP_CAN_PATROL 0x00000080u
/* The unit can move. */
#define OA_KINGDOMS_CAP_CAN_MOVE 0x00000100u
/* The unit can carry other units. */
#define OA_KINGDOMS_CAP_CAN_TRANSPORT 0x00000200u
/* The unit builds, when its movement code is set. */
#define OA_KINGDOMS_CAP_BUILDER 0x00000400u
/* The unit can reclaim. */
#define OA_KINGDOMS_CAP_CAN_RECLAIM 0x00000800u
/* The unit can resurrect. */
#define OA_KINGDOMS_CAP_CAN_RESURRECT 0x00001000u
/* The unit can capture. */
#define OA_KINGDOMS_CAP_CAN_CAPTURE 0x00002000u
/* The unit can use its special weapon. */
#define OA_KINGDOMS_CAP_CAN_DGUN 0x00004000u
/* The unit ignores the build limit. */
#define OA_KINGDOMS_CAP_NO_RESTRICT 0x00008000u
/* The unit is a wacky unit. */
#define OA_KINGDOMS_CAP_WACKY 0x00010000u
/* The unit shows its owner's name. */
#define OA_KINGDOMS_CAP_SHOW_PLAYER_NAME 0x00020000u
/* The unit is a commander. */
#define OA_KINGDOMS_CAP_COMMANDER 0x00040000u
/* The unit cannot be carried. */
#define OA_KINGDOMS_CAP_CANT_TRANSPORT 0x00080000u
/* The unit cannot be captured. */
#define OA_KINGDOMS_CAP_CANT_CAPTURE 0x00100000u
/* The unit's free fire picks at random. */
#define OA_KINGDOMS_CAP_FIRE_AT_WILL_RANDOM 0x01000000u
/* The builder is limited. */
#define OA_KINGDOMS_CAP_BUILDER_LIMITED 0x02000000u
/* The unit switches weapons. */
#define OA_KINGDOMS_CAP_WEAPON_SWITCHING 0x04000000u
/* The unit animates. */
#define OA_KINGDOMS_CAP_CAN_ANIMATE 0x20000000u
/* The unit is a gate. */
#define OA_KINGDOMS_CAP_GATE 0x40000000u
/* A yard cell is solid. */
#define OA_KINGDOMS_CAP_YARD_SOLID 0x80000000u
/* Self-destruct countdown, in bits 21 to 23. A missing key stores 2. */
#define OA_KINGDOMS_CAP_SELF_DESTRUCT 0x00e00000u
/* Default weapon, in bits 27 and 28. 3 is rejected. */
#define OA_KINGDOMS_CAP_DEFAULT_WEAPON 0x18000000u

/* KingdomsUnitDef.special_flags. */
/* The unit leaves a ghost. */
#define OA_KINGDOMS_SPECIAL_GHOST 0x00000001u
/* The unit cannot be turned to stone. */
#define OA_KINGDOMS_SPECIAL_CANT_STONE 0x00000002u
/* The unit cannot be frozen. */
#define OA_KINGDOMS_SPECIAL_CANT_FREEZE 0x00000004u
/* The unit attracts gods. */
#define OA_KINGDOMS_SPECIAL_ATTRACTS_GODS 0x00000008u
/* The unit does not gain veteran levels. */
#define OA_KINGDOMS_SPECIAL_NO_VETERAN 0x00000010u
/* The unit is drawn in the cheaper way. */
#define OA_KINGDOMS_SPECIAL_OPTIMIZE 0x00000020u

OA_KINGDOMS_BEGIN

#pragma pack(push, 1)

/* Armor, attack or joy adjustment stored in a unit definition. */
typedef struct KingdomsAdjust {
    /* Left unset by the constructors. A copy stores the shared method. */
    oa_ref32 method;
    /* Strength of the adjustment. A missing section stores 1. */
    float adjustment;
    /* Radius. A missing section stores 0. */
    int32_t radius;
    /* How strong the adjustment is at its edge. A missing section stores 0. */
    float edge_effectiveness;
    /* The adjustment affects enemies. A missing section stores 0. */
    uint8_t affects_enemy;
    /* 1 for armor and attack, 0 for joy. */
    uint8_t kind;
    /* Copied between definitions. The constructors leave it unchanged. */
    uint16_t carried;
} KingdomsAdjust;

/* One weapon slot of a live unit. The three slots are this same record. */
typedef struct KingdomsWeaponSlot {
    /* Weapon this slot fires. A 32-bit reference to the weapon record kept with the combat */
    /* records. Creation does not store it. */
    oa_ref32 weapon;
    /* Carried with the weapon slot. */
    uint8_t block_after_weapon[0x10];
    /* Time left before the weapon may switch. */
    uint16_t switch_reload;
    /* Aim word. A noticed shot stores the notice's first aim byte in the high half. */
    uint16_t aim_a;
    /* Aim word. A noticed shot stores the notice's second aim byte in the high half. */
    uint16_t aim_b;
    /* OA_KINGDOMS_SLOT_ATTACHED is set when the weapon is stored. The low two bits are the slot. */
    uint16_t flags;
} KingdomsWeaponSlot;

/* Sight record stored on a live unit.
 * The unit-record owner is asked to keep cell_x, cell_z, height, extent and live. */
typedef struct KingdomsSight {
    /* Reference to the player. */
    oa_ref32 selected_seat;
    /* Simulation tick through which queued sight is kept. Zero when filled. */
    uint32_t deadline;
    /* Copy of the unit position made when this record is filled. */
    int32_t pos_copy[3];
    /* Cell column. The fill stores an all-ones word. */
    int16_t cell_x;
    /* Cell row. The fill stores an all-ones word. */
    int16_t cell_z;
    /* Height stored with the cell. The fill stores zero. */
    int32_t height;
    /* Copy of the definition's sight distance. */
    int16_t sight_distance;
    /* Added to the copied height when the disk is refreshed. The fill stores 0. */
    uint8_t extent;
    /* Live byte. A stamp writes the apply argument here. The fill stores 0. */
    uint8_t live;
} KingdomsSight;

/* One live unit. */
typedef struct KingdomsUnit {
    /* Index into the unit definitions. */
    uint16_t type_index;
    /* Index of this unit in the pool. */
    uint16_t slot_index;
    /* Block freed with the unit. Creation stores 0. */
    oa_ref32 heap_block;
    /* Motion of the unit. A unit with no motion does not send the rest of its state. */
    oa_ref32 motion;
    /* The unit's three weapon slots. Each slot is the same record. */
    KingdomsWeaponSlot weapons[3];
    /* ? Head of the node list used when the node's flag is clear. */
    oa_ref32 node_list;
    /* ? Head of the node list used when that flag is set. */
    oa_ref32 flagged_node_list;
    /* World x, in 16.16. */
    int32_t pos_x;
    /* World y, in 16.16. */
    int32_t pos_y;
    /* World z, in 16.16. */
    int32_t pos_z;
    /* Map cell. The low half is x and the high half is z. Both are widened as signed values. One */
    /* cell is OA_KINGDOMS_CELL. */
    int16_t cell[2];
    /* Footprint width in cells. Widened as a signed value when the cell is computed. */
    int16_t footprint_x;
    /* Footprint height in cells. Widened as a signed value when the cell is computed. */
    int16_t footprint_z;
    /* Bank angle. Creation stores 0. */
    uint16_t bank;
    /* Heading. */
    uint16_t heading;
    /* Pitch angle. Creation stores 0. */
    uint16_t pitch;
    /* ? Draw from 0 through 65535 stored when the unit is created. */
    uint16_t drawn_word;
    /* Sight record filled when the unit is created. */
    KingdomsSight sight;

    union {
        /* Current spatial bucket or the off-map cell. */
        oa_ref32 grid_cell;
        /* Held flight altitude, compared with the match altitude limit. */
        int32_t held_altitude;
        /* Byte view retained for the other flight orders. */
        uint8_t block_after_sight[0x4];
    };

    /* Unit carrying this one. */
    oa_ref32 carrier;
    /* ? First unit of the chain a kill walks. A reparent returns when this is set. */
    oa_ref32 chain;
    /* ? Next unit in that chain. */
    oa_ref32 chain_next;
    /* This unit's definition. */
    oa_ref32 def;
    /* Seat that owns the unit. */
    oa_ref32 seat;
    /* Script running on the unit. */
    oa_ref32 script;
    /* Live KingdomsModelObject used by the script and renderer. */
    oa_ref32 script_machine;
    /* ? List an activity change walks. */
    oa_ref32 callback_list;
    /* ? Squad index. A fresh window slot stores all-bits-one. Placing a unit does not write it. */
    uint32_t squad_index;
    /* ? Creation stores 0. */
    uint32_t callback_cleared;
    /* OA_KINGDOMS_UNIT_SCRIPT_DIRTY and OA_KINGDOMS_UNIT_WEAPON_CHANGED. */
    uint32_t dirty_bits;
    /* OA_KINGDOMS_UNIT_TRIGGER_ARMED is set before the create callback. Later callbacks set */
    /* their own bit. */
    uint32_t trigger_bits;
    /* Mana the unit has now. */
    float mana_current;
    /* Mana the unit can hold. Creation copies it from the definition. */
    float mana_max;
    /* ? Working copy of attack_scale. */
    float attack_work;
    /* ? Working copy of armor_scale. */
    float armor_work;
    /* Attack strength. Creation stores 1. */
    float attack_scale;
    /* Armor strength. Creation stores 1. */
    float armor_scale;
    /* Experience. */
    int32_t experience;
    /* Veteran level, when it overrides the experience. */
    float level_override;
    /* Unit credited with the kill. */
    oa_ref32 credit_unit;
    /* Seat credited with the kill. Creation stores a seat past the last player.
     * Credit is skipped when this equals seat_byte. */
    uint8_t credit_seat;
    /* Owning seat's index. The pool slot outside every window stores the all-ones byte. */
    uint8_t seat_byte;
    /* Units this one has destroyed. */
    uint16_t kill_count;
    /* Occupy code. Recomputed from the low two flag bits and the high half of
     * the height, and stored when it changes. */
    uint32_t sfx_occupy;
    /* ? Creation stores 0. Ready builders require it to be zero. */
    uint32_t occupy_follow;
    /* ? Fraction still to build. A new unit with no health stores 1. */
    float build_remaining;
    /* Health. Readers widen it as a signed value. */
    int16_t health;
    /* ? Creation stores 0. */
    uint8_t health_extra;
    /* ? Compared with 7 and with 1. A finished feature stores 9. */
    uint8_t credit_state;
    /* ? Creation stores 0. */
    uint8_t place_mark_a;
    /* ? Creation stores 0. */
    uint8_t place_mark_b;
    /* Piece another unit is attached to. */
    int8_t attach_piece;
    /* ? Creation stores 0. */
    uint8_t attach_extra;
    /* What the unit is doing. Creation stores 0. */
    uint8_t activity;
    /* ? Signed. Removal notifies when this is above 0, building is finished, and the local */
    /* link is still up. A kill stores its severity here. */
    int8_t activity_gate;
    /* ? High nibble selects the kill credit, the loss tally, or a corpse. The low nibble */
    /* selects a feature. A kill stores its wreck byte here. */
    uint8_t step_code;
    /* How many entries of track_unit are in use. */
    int8_t track_count;
    /* ? Unit slots being tracked. */
    uint16_t track_unit[7];
    /* Saved map cell x. Creation stores the unset cell, and a flyer copies the
     * live cell here. */
    uint16_t saved_cell_x;
    /* Saved map cell z. */
    uint16_t saved_cell_z;
    /* ? Creation stores 0. A stage at or above 5 changes an order. */
    int8_t stage;
    /* Speed the unit may not exceed. */
    int32_t speed_limit;
    /* Script state. Creation clears the low four bits. */
    uint8_t script_bits;
    /* Alive, dying, orders and weapons. See OA_KINGDOMS_UNIT_ALIVE and the constants beside it. */
    uint32_t flags;
    /* ? Creation clears the low four bits. */
    uint32_t flag_tail;
} KingdomsUnit;

/* One unit definition. */
typedef struct KingdomsUnitDef {
    /* Translated name shown for the unit. */
    char name[0x20];
    /* Unit key. */
    char unitname[0x20];
    /* Description. A longer translation overwrites the id. */
    char description[0x40];
    /* Definition index. */
    uint16_t id;
    /* File-name token. */
    uint32_t file_token;
    /* Copied between definitions. Not a unit key. */
    uint32_t script_hash;
    /* Side this definition belongs to. */
    oa_ref32 side;
    /* Categories the first weapon will not aim at. */
    uint32_t bad_target_primary;
    /* Categories the second weapon will not aim at. */
    uint32_t bad_target_secondary;
    /* Categories the third weapon will not aim at. */
    uint32_t bad_target_special;
    /* Categories this unit will not aim at. */
    uint32_t no_target;
    /* Categories the unit's damage belongs to. */
    uint32_t damage_category;
    /* Sound class. */
    uint32_t sound_class;
    /* How the computer values the unit. */
    char ai_weight[0x40];
    /* How many the computer will build. */
    char ai_limit[0x40];
    /* Footprint width in cells. Widened as a signed value. */
    int16_t footprint_x;
    /* Footprint height in cells. Widened as a signed value. */
    int16_t footprint_z;
    /* Footprint cells. A mobile unit fills every cell and does not read a yard map. */
    oa_ref32 yard;
    /* First build list. */
    uint32_t build_list_a;
    /* Second build list. */
    uint32_t build_list_b;
    /* How many of this unit may exist. */
    uint32_t total_allowed;
    /* Model extent. */
    int32_t extent_min_x;
    /* Model extent. */
    int32_t extent_min_y;
    /* Model extent. */
    int32_t extent_min_z;
    /* Model extent. */
    int32_t extent_max_x;
    /* Model extent kept after both extent passes. */
    int32_t extent_or_model;
    /* Model extent. */
    int32_t extent_max_z;
    /* Model extent. */
    int32_t extent_width_x;
    /* Model extent. */
    int32_t extent_width_y;
    /* Model extent. */
    int32_t extent_width_z;
    /* Model extent. */
    int32_t extent_third;
    /* Top speed, 16.16. */
    int32_t max_velocity;
    /* Braking, 16.16. */
    int32_t brake_rate;
    /* Acceleration, 16.16. */
    int32_t acceleration;
    /* Speed on water, 16.16. */
    int32_t water_multiplier;
    /* Speed on roads, 16.16. */
    int32_t road_multiplier;
    /* How far the unit banks, 16.16. */
    int32_t bank_scale;
    /* How far the unit pitches, 16.16. A flyer stores 0. */
    int32_t pitch_scale;
    /* Damage taken, 16.16. */
    int32_t damage_modifier;
    /* First move rate, 16.16. Defaults to twice the top speed. */
    int32_t move_rate_1;
    /* Second move rate, 16.16. Defaults to twice the top speed. */
    int32_t move_rate_2;
    /* When set, the footprint, water depths and slopes come from the class. */
    oa_ref32 movement_class;
    /* Turn rate. */
    uint16_t turn_rate;
    /* Turn rate while standing. */
    uint16_t turn_in_place_rate;
    /* Deepest water the unit enters. */
    int16_t max_water_depth;
    /* Shallowest water the unit enters. */
    int16_t min_water_depth;
    /* Deepest water the unit will path through. */
    int16_t bad_max_water_depth;
    /* Shallowest water the unit will path through. */
    int16_t bad_min_water_depth;
    /* Mana spent per tick while cloaked. */
    float cloak_cost;
    /* Mana spent per tick while cloaked and moving. */
    float cloak_cost_moving;
    /* Mana the unit can hold. */
    float max_mana;
    /* Mana regained per tick. */
    float mana_recharge;
    /* First weapon. A 32-bit reference to the weapon record kept with the combat records. */
    oa_ref32 weapon_1;
    /* Second weapon. A 32-bit reference to the weapon record kept with the combat records. */
    oa_ref32 weapon_2;
    /* Third weapon. A 32-bit reference to the weapon record kept with the combat records. */
    oa_ref32 weapon_3;
    /* Explosion used when the unit dies. A 32-bit reference to that same weapon record. */
    oa_ref32 explode_as;
    /* Explosion used when the unit is destroyed on purpose. A 32-bit reference to that same */
    /* weapon record. */
    oa_ref32 self_destruct_as;
    /* Health the unit is built with. */
    uint32_t max_damage;
    /* Experience the unit starts with. Readers divide and multiply the stored count as a signed */
    /* value. */
    uint32_t experience;
    /* Armor adjustment. */
    KingdomsAdjust adjust_armor;
    /* Attack adjustment. */
    KingdomsAdjust adjust_attack;
    /* Joy adjustment. */
    KingdomsAdjust adjust_joy;
    /* Armor, attack or joy record the range display uses, or none. */
    oa_ref32 show_range;
    /* Mogrium the unit can store. */
    float mogrium_storage;
    /* Mogrium the unit produces. */
    float mogrium_income;
    /* Mogrium spent to build the unit. A non-positive cost becomes the build time. */
    float build_cost;
    /* Time to build the unit. A non-positive time becomes 100. */
    float build_time;
    /* Fraction of the build completed per tick. */
    float build_rate;
    /* Time a worker spends on the unit. */
    float worker_time;
    /* Time to heal the unit. */
    float heal_time;
    /* Mogrium granted for destroying the unit. */
    float mogrium_bounty;
    /* Sight. Readers widen it as a signed value. */
    int16_t sight_distance;
    /* Radar. Readers widen it as a signed value. */
    int16_t radar_distance;
    /* Closest an enemy may be before the cloak drops. Widened as a signed value. */
    int16_t min_cloak_distance;
    /* Heading used when the unit is placed. */
    uint16_t orientation;
    /* Heading used when the unit is built. */
    uint16_t build_angle;
    /* How far the unit can build. */
    uint16_t build_distance;
    /* How far the unit may leave its order. */
    uint16_t maneuver_leash;
    /* Length of an attack run. */
    uint16_t attack_run_length;
    /* Distance at which a kamikaze unit detonates. */
    uint16_t kamikaze_distance;
    /* Draw-order bias. */
    uint16_t sort_bias;
    /* Altitude a flying unit holds. Sign-extended when OA_KINGDOMS_TRAIT_CRUISE_SIGNED is set. */
    int16_t cruise_alt;
    /* Steepest slope the unit climbs. */
    uint8_t max_slope;
    /* Steepest underwater slope the unit climbs. */
    uint8_t max_water_slope;
    /* How far the unit may carry cargo. */
    uint16_t transport_distance;
    /* Size of cargo the unit can pick up. */
    uint16_t transport_size;
    /* How many units the transport holds. */
    uint16_t transport_capacity;
    /* Total cargo size the transport holds. */
    uint16_t transport_size_capacity;
    /* Size of this unit when it is cargo. Zero becomes the footprint area. */
    uint16_t transported_size;
    /* How deep the unit sits in the water. */
    uint8_t waterline;
    /* Ticks one step of top speed takes. A flying unit stores the full byte. */
    uint8_t speed_byte;
    /* 0 or 1. 1 is cleared when the unit cannot turn or brake. */
    uint8_t bmcode;
    /* Default order. An empty order on an armed structure becomes guard. */
    uint8_t mission;
    /* Animation set. */
    uint16_t animate_type;
    /* Wreck left when the unit dies. */
    uint16_t corpse;
    /* Form left when the unit is turned to stone. */
    uint16_t stone;
    /* Form left when the unit is frozen. */
    uint16_t frozen;
    /* Copied between definitions. The loader leaves it zero. */
    uint16_t carried_word;
    /* Distance a hovering attacker holds. */
    uint16_t hover_attack_distance;
    /* Altitude a hovering attacker holds. */
    int16_t hover_attack_altitude;
    /* Distance an air unit engages another air unit. */
    uint16_t air_to_air_distance;
    /* Wreck offset. */
    int16_t corpse_adjust_x;
    /* Wreck offset. */
    int16_t corpse_adjust_z;
    /* Movement, cloak and body traits. See OA_KINGDOMS_TRAIT_. */
    uint32_t trait_flags;
    /* Orders and weapons the unit may use. See OA_KINGDOMS_CAP_. */
    uint32_t capability_flags;
    /* Stone, freeze and veteran traits. See OA_KINGDOMS_SPECIAL_. */
    uint32_t special_flags;
    /* First blood colour. */
    uint32_t blood_1;
    /* Second blood colour. */
    uint32_t blood_2;
    /* Third blood colour. */
    uint32_t blood_3;
    /* Body class. */
    char body_type[0x10];
    /* Shadow art. */
    oa_ref32 shadow;
    /* Mark from the object-name string. */
    uint8_t object_name_flag;
    /* Carried with the definition. */
    uint8_t block_after_object_name_flag[0x3];
    /* Object name. */
    oa_ref32 object_name;
    /* Length of the object name. */
    uint32_t object_name_length;
    /* Capacity of the object name. */
    uint32_t object_name_capacity;
    /* Script. */
    oa_ref32 script;
    /* Model. */
    oa_ref32 model;
} KingdomsUnitDef;

#pragma pack(pop)

OA_ASSERT_SIZE(KingdomsAdjust, 0x14);
OA_ASSERT_OFFSET(KingdomsAdjust, method, 0x0);
OA_ASSERT_OFFSET(KingdomsAdjust, adjustment, 0x4);
OA_ASSERT_OFFSET(KingdomsAdjust, radius, 0x8);
OA_ASSERT_OFFSET(KingdomsAdjust, edge_effectiveness, 0xc);
OA_ASSERT_OFFSET(KingdomsAdjust, affects_enemy, 0x10);
OA_ASSERT_OFFSET(KingdomsAdjust, kind, 0x11);
OA_ASSERT_OFFSET(KingdomsAdjust, carried, 0x12);

OA_ASSERT_SIZE(KingdomsWeaponSlot, 0x1c);
OA_ASSERT_OFFSET(KingdomsWeaponSlot, weapon, 0x0);
OA_ASSERT_OFFSET(KingdomsWeaponSlot, block_after_weapon, 0x4);
OA_ASSERT_OFFSET(KingdomsWeaponSlot, switch_reload, 0x14);
OA_ASSERT_OFFSET(KingdomsWeaponSlot, aim_a, 0x16);
OA_ASSERT_OFFSET(KingdomsWeaponSlot, aim_b, 0x18);
OA_ASSERT_OFFSET(KingdomsWeaponSlot, flags, 0x1a);

OA_ASSERT_SIZE(KingdomsSight, 0x20);
OA_ASSERT_OFFSET(KingdomsSight, selected_seat, 0x0);
OA_ASSERT_OFFSET(KingdomsSight, deadline, 0x4);
OA_ASSERT_OFFSET(KingdomsSight, pos_copy, 0x8);
OA_ASSERT_OFFSET(KingdomsSight, cell_x, 0x14);
OA_ASSERT_OFFSET(KingdomsSight, cell_z, 0x16);
OA_ASSERT_OFFSET(KingdomsSight, height, 0x18);
OA_ASSERT_OFFSET(KingdomsSight, sight_distance, 0x1c);
OA_ASSERT_OFFSET(KingdomsSight, extent, 0x1e);
OA_ASSERT_OFFSET(KingdomsSight, live, 0x1f);

OA_ASSERT_SIZE(KingdomsUnit, 0x138);
OA_ASSERT_OFFSET(KingdomsUnit, type_index, 0x0);
OA_ASSERT_OFFSET(KingdomsUnit, slot_index, 0x2);
OA_ASSERT_OFFSET(KingdomsUnit, heap_block, 0x4);
OA_ASSERT_OFFSET(KingdomsUnit, motion, 0x8);
OA_ASSERT_OFFSET(KingdomsUnit, weapons, 0xc);
OA_ASSERT_OFFSET(KingdomsUnit, node_list, 0x60);
OA_ASSERT_OFFSET(KingdomsUnit, flagged_node_list, 0x64);
OA_ASSERT_OFFSET(KingdomsUnit, pos_x, 0x68);
OA_ASSERT_OFFSET(KingdomsUnit, pos_y, 0x6c);
OA_ASSERT_OFFSET(KingdomsUnit, pos_z, 0x70);
OA_ASSERT_OFFSET(KingdomsUnit, cell, 0x74);
OA_ASSERT_OFFSET(KingdomsUnit, footprint_x, 0x78);
OA_ASSERT_OFFSET(KingdomsUnit, footprint_z, 0x7a);
OA_ASSERT_OFFSET(KingdomsUnit, bank, 0x7c);
OA_ASSERT_OFFSET(KingdomsUnit, heading, 0x7e);
OA_ASSERT_OFFSET(KingdomsUnit, pitch, 0x80);
OA_ASSERT_OFFSET(KingdomsUnit, drawn_word, 0x82);
OA_ASSERT_OFFSET(KingdomsUnit, sight, 0x84);
OA_ASSERT_OFFSET(KingdomsUnit, grid_cell, 0xa4);
OA_ASSERT_OFFSET(KingdomsUnit, held_altitude, 0xa4);
OA_ASSERT_OFFSET(KingdomsUnit, block_after_sight, 0xa4);
OA_ASSERT_OFFSET(KingdomsUnit, carrier, 0xa8);
OA_ASSERT_OFFSET(KingdomsUnit, chain, 0xac);
OA_ASSERT_OFFSET(KingdomsUnit, chain_next, 0xb0);
OA_ASSERT_OFFSET(KingdomsUnit, def, 0xb4);
OA_ASSERT_OFFSET(KingdomsUnit, seat, 0xb8);
OA_ASSERT_OFFSET(KingdomsUnit, script, 0xbc);
OA_ASSERT_OFFSET(KingdomsUnit, script_machine, 0xc0);
OA_ASSERT_OFFSET(KingdomsUnit, callback_list, 0xc4);
OA_ASSERT_OFFSET(KingdomsUnit, squad_index, 0xc8);
OA_ASSERT_OFFSET(KingdomsUnit, callback_cleared, 0xcc);
OA_ASSERT_OFFSET(KingdomsUnit, dirty_bits, 0xd0);
OA_ASSERT_OFFSET(KingdomsUnit, trigger_bits, 0xd4);
OA_ASSERT_OFFSET(KingdomsUnit, mana_current, 0xd8);
OA_ASSERT_OFFSET(KingdomsUnit, mana_max, 0xdc);
OA_ASSERT_OFFSET(KingdomsUnit, attack_work, 0xe0);
OA_ASSERT_OFFSET(KingdomsUnit, armor_work, 0xe4);
OA_ASSERT_OFFSET(KingdomsUnit, attack_scale, 0xe8);
OA_ASSERT_OFFSET(KingdomsUnit, armor_scale, 0xec);
OA_ASSERT_OFFSET(KingdomsUnit, experience, 0xf0);
OA_ASSERT_OFFSET(KingdomsUnit, level_override, 0xf4);
OA_ASSERT_OFFSET(KingdomsUnit, credit_unit, 0xf8);
OA_ASSERT_OFFSET(KingdomsUnit, credit_seat, 0xfc);
OA_ASSERT_OFFSET(KingdomsUnit, seat_byte, 0xfd);
OA_ASSERT_OFFSET(KingdomsUnit, kill_count, 0xfe);
OA_ASSERT_OFFSET(KingdomsUnit, sfx_occupy, 0x100);
OA_ASSERT_OFFSET(KingdomsUnit, occupy_follow, 0x104);
OA_ASSERT_OFFSET(KingdomsUnit, build_remaining, 0x108);
OA_ASSERT_OFFSET(KingdomsUnit, health, 0x10c);
OA_ASSERT_OFFSET(KingdomsUnit, health_extra, 0x10e);
OA_ASSERT_OFFSET(KingdomsUnit, credit_state, 0x10f);
OA_ASSERT_OFFSET(KingdomsUnit, place_mark_a, 0x110);
OA_ASSERT_OFFSET(KingdomsUnit, place_mark_b, 0x111);
OA_ASSERT_OFFSET(KingdomsUnit, attach_piece, 0x112);
OA_ASSERT_OFFSET(KingdomsUnit, attach_extra, 0x113);
OA_ASSERT_OFFSET(KingdomsUnit, activity, 0x114);
OA_ASSERT_OFFSET(KingdomsUnit, activity_gate, 0x115);
OA_ASSERT_OFFSET(KingdomsUnit, step_code, 0x116);
OA_ASSERT_OFFSET(KingdomsUnit, track_count, 0x117);
OA_ASSERT_OFFSET(KingdomsUnit, track_unit, 0x118);
OA_ASSERT_OFFSET(KingdomsUnit, saved_cell_x, 0x126);
OA_ASSERT_OFFSET(KingdomsUnit, saved_cell_z, 0x128);
OA_ASSERT_OFFSET(KingdomsUnit, stage, 0x12a);
OA_ASSERT_OFFSET(KingdomsUnit, speed_limit, 0x12b);
OA_ASSERT_OFFSET(KingdomsUnit, script_bits, 0x12f);
OA_ASSERT_OFFSET(KingdomsUnit, flags, 0x130);
OA_ASSERT_OFFSET(KingdomsUnit, flag_tail, 0x134);

OA_ASSERT_SIZE(KingdomsUnitDef, 0x2a4);
OA_ASSERT_OFFSET(KingdomsUnitDef, name, 0x0);
OA_ASSERT_OFFSET(KingdomsUnitDef, unitname, 0x20);
OA_ASSERT_OFFSET(KingdomsUnitDef, description, 0x40);
OA_ASSERT_OFFSET(KingdomsUnitDef, id, 0x80);
OA_ASSERT_OFFSET(KingdomsUnitDef, file_token, 0x82);
OA_ASSERT_OFFSET(KingdomsUnitDef, script_hash, 0x86);
OA_ASSERT_OFFSET(KingdomsUnitDef, side, 0x8a);
OA_ASSERT_OFFSET(KingdomsUnitDef, bad_target_primary, 0x8e);
OA_ASSERT_OFFSET(KingdomsUnitDef, bad_target_secondary, 0x92);
OA_ASSERT_OFFSET(KingdomsUnitDef, bad_target_special, 0x96);
OA_ASSERT_OFFSET(KingdomsUnitDef, no_target, 0x9a);
OA_ASSERT_OFFSET(KingdomsUnitDef, damage_category, 0x9e);
OA_ASSERT_OFFSET(KingdomsUnitDef, sound_class, 0xa2);
OA_ASSERT_OFFSET(KingdomsUnitDef, ai_weight, 0xa6);
OA_ASSERT_OFFSET(KingdomsUnitDef, ai_limit, 0xe6);
OA_ASSERT_OFFSET(KingdomsUnitDef, footprint_x, 0x126);
OA_ASSERT_OFFSET(KingdomsUnitDef, footprint_z, 0x128);
OA_ASSERT_OFFSET(KingdomsUnitDef, yard, 0x12a);
OA_ASSERT_OFFSET(KingdomsUnitDef, build_list_a, 0x12e);
OA_ASSERT_OFFSET(KingdomsUnitDef, build_list_b, 0x132);
OA_ASSERT_OFFSET(KingdomsUnitDef, total_allowed, 0x136);
OA_ASSERT_OFFSET(KingdomsUnitDef, extent_min_x, 0x13a);
OA_ASSERT_OFFSET(KingdomsUnitDef, extent_min_y, 0x13e);
OA_ASSERT_OFFSET(KingdomsUnitDef, extent_min_z, 0x142);
OA_ASSERT_OFFSET(KingdomsUnitDef, extent_max_x, 0x146);
OA_ASSERT_OFFSET(KingdomsUnitDef, extent_or_model, 0x14a);
OA_ASSERT_OFFSET(KingdomsUnitDef, extent_max_z, 0x14e);
OA_ASSERT_OFFSET(KingdomsUnitDef, extent_width_x, 0x152);
OA_ASSERT_OFFSET(KingdomsUnitDef, extent_width_y, 0x156);
OA_ASSERT_OFFSET(KingdomsUnitDef, extent_width_z, 0x15a);
OA_ASSERT_OFFSET(KingdomsUnitDef, extent_third, 0x15e);
OA_ASSERT_OFFSET(KingdomsUnitDef, max_velocity, 0x162);
OA_ASSERT_OFFSET(KingdomsUnitDef, brake_rate, 0x166);
OA_ASSERT_OFFSET(KingdomsUnitDef, acceleration, 0x16a);
OA_ASSERT_OFFSET(KingdomsUnitDef, water_multiplier, 0x16e);
OA_ASSERT_OFFSET(KingdomsUnitDef, road_multiplier, 0x172);
OA_ASSERT_OFFSET(KingdomsUnitDef, bank_scale, 0x176);
OA_ASSERT_OFFSET(KingdomsUnitDef, pitch_scale, 0x17a);
OA_ASSERT_OFFSET(KingdomsUnitDef, damage_modifier, 0x17e);
OA_ASSERT_OFFSET(KingdomsUnitDef, move_rate_1, 0x182);
OA_ASSERT_OFFSET(KingdomsUnitDef, move_rate_2, 0x186);
OA_ASSERT_OFFSET(KingdomsUnitDef, movement_class, 0x18a);
OA_ASSERT_OFFSET(KingdomsUnitDef, turn_rate, 0x18e);
OA_ASSERT_OFFSET(KingdomsUnitDef, turn_in_place_rate, 0x190);
OA_ASSERT_OFFSET(KingdomsUnitDef, max_water_depth, 0x192);
OA_ASSERT_OFFSET(KingdomsUnitDef, min_water_depth, 0x194);
OA_ASSERT_OFFSET(KingdomsUnitDef, bad_max_water_depth, 0x196);
OA_ASSERT_OFFSET(KingdomsUnitDef, bad_min_water_depth, 0x198);
OA_ASSERT_OFFSET(KingdomsUnitDef, cloak_cost, 0x19a);
OA_ASSERT_OFFSET(KingdomsUnitDef, cloak_cost_moving, 0x19e);
OA_ASSERT_OFFSET(KingdomsUnitDef, max_mana, 0x1a2);
OA_ASSERT_OFFSET(KingdomsUnitDef, mana_recharge, 0x1a6);
OA_ASSERT_OFFSET(KingdomsUnitDef, weapon_1, 0x1aa);
OA_ASSERT_OFFSET(KingdomsUnitDef, weapon_2, 0x1ae);
OA_ASSERT_OFFSET(KingdomsUnitDef, weapon_3, 0x1b2);
OA_ASSERT_OFFSET(KingdomsUnitDef, explode_as, 0x1b6);
OA_ASSERT_OFFSET(KingdomsUnitDef, self_destruct_as, 0x1ba);
OA_ASSERT_OFFSET(KingdomsUnitDef, max_damage, 0x1be);
OA_ASSERT_OFFSET(KingdomsUnitDef, experience, 0x1c2);
OA_ASSERT_OFFSET(KingdomsUnitDef, adjust_armor, 0x1c6);
OA_ASSERT_OFFSET(KingdomsUnitDef, adjust_attack, 0x1da);
OA_ASSERT_OFFSET(KingdomsUnitDef, adjust_joy, 0x1ee);
OA_ASSERT_OFFSET(KingdomsUnitDef, show_range, 0x202);
OA_ASSERT_OFFSET(KingdomsUnitDef, mogrium_storage, 0x206);
OA_ASSERT_OFFSET(KingdomsUnitDef, mogrium_income, 0x20a);
OA_ASSERT_OFFSET(KingdomsUnitDef, build_cost, 0x20e);
OA_ASSERT_OFFSET(KingdomsUnitDef, build_time, 0x212);
OA_ASSERT_OFFSET(KingdomsUnitDef, build_rate, 0x216);
OA_ASSERT_OFFSET(KingdomsUnitDef, worker_time, 0x21a);
OA_ASSERT_OFFSET(KingdomsUnitDef, heal_time, 0x21e);
OA_ASSERT_OFFSET(KingdomsUnitDef, mogrium_bounty, 0x222);
OA_ASSERT_OFFSET(KingdomsUnitDef, sight_distance, 0x226);
OA_ASSERT_OFFSET(KingdomsUnitDef, radar_distance, 0x228);
OA_ASSERT_OFFSET(KingdomsUnitDef, min_cloak_distance, 0x22a);
OA_ASSERT_OFFSET(KingdomsUnitDef, orientation, 0x22c);
OA_ASSERT_OFFSET(KingdomsUnitDef, build_angle, 0x22e);
OA_ASSERT_OFFSET(KingdomsUnitDef, build_distance, 0x230);
OA_ASSERT_OFFSET(KingdomsUnitDef, maneuver_leash, 0x232);
OA_ASSERT_OFFSET(KingdomsUnitDef, attack_run_length, 0x234);
OA_ASSERT_OFFSET(KingdomsUnitDef, kamikaze_distance, 0x236);
OA_ASSERT_OFFSET(KingdomsUnitDef, sort_bias, 0x238);
OA_ASSERT_OFFSET(KingdomsUnitDef, cruise_alt, 0x23a);
OA_ASSERT_OFFSET(KingdomsUnitDef, max_slope, 0x23c);
OA_ASSERT_OFFSET(KingdomsUnitDef, max_water_slope, 0x23d);
OA_ASSERT_OFFSET(KingdomsUnitDef, transport_distance, 0x23e);
OA_ASSERT_OFFSET(KingdomsUnitDef, transport_size, 0x240);
OA_ASSERT_OFFSET(KingdomsUnitDef, transport_capacity, 0x242);
OA_ASSERT_OFFSET(KingdomsUnitDef, transport_size_capacity, 0x244);
OA_ASSERT_OFFSET(KingdomsUnitDef, transported_size, 0x246);
OA_ASSERT_OFFSET(KingdomsUnitDef, waterline, 0x248);
OA_ASSERT_OFFSET(KingdomsUnitDef, speed_byte, 0x249);
OA_ASSERT_OFFSET(KingdomsUnitDef, bmcode, 0x24a);
OA_ASSERT_OFFSET(KingdomsUnitDef, mission, 0x24b);
OA_ASSERT_OFFSET(KingdomsUnitDef, animate_type, 0x24c);
OA_ASSERT_OFFSET(KingdomsUnitDef, corpse, 0x24e);
OA_ASSERT_OFFSET(KingdomsUnitDef, stone, 0x250);
OA_ASSERT_OFFSET(KingdomsUnitDef, frozen, 0x252);
OA_ASSERT_OFFSET(KingdomsUnitDef, carried_word, 0x254);
OA_ASSERT_OFFSET(KingdomsUnitDef, hover_attack_distance, 0x256);
OA_ASSERT_OFFSET(KingdomsUnitDef, hover_attack_altitude, 0x258);
OA_ASSERT_OFFSET(KingdomsUnitDef, air_to_air_distance, 0x25a);
OA_ASSERT_OFFSET(KingdomsUnitDef, corpse_adjust_x, 0x25c);
OA_ASSERT_OFFSET(KingdomsUnitDef, corpse_adjust_z, 0x25e);
OA_ASSERT_OFFSET(KingdomsUnitDef, trait_flags, 0x260);
OA_ASSERT_OFFSET(KingdomsUnitDef, capability_flags, 0x264);
OA_ASSERT_OFFSET(KingdomsUnitDef, special_flags, 0x268);
OA_ASSERT_OFFSET(KingdomsUnitDef, blood_1, 0x26c);
OA_ASSERT_OFFSET(KingdomsUnitDef, blood_2, 0x270);
OA_ASSERT_OFFSET(KingdomsUnitDef, blood_3, 0x274);
OA_ASSERT_OFFSET(KingdomsUnitDef, body_type, 0x278);
OA_ASSERT_OFFSET(KingdomsUnitDef, shadow, 0x288);
OA_ASSERT_OFFSET(KingdomsUnitDef, object_name_flag, 0x28c);
OA_ASSERT_OFFSET(KingdomsUnitDef, block_after_object_name_flag, 0x28d);
OA_ASSERT_OFFSET(KingdomsUnitDef, object_name, 0x290);
OA_ASSERT_OFFSET(KingdomsUnitDef, object_name_length, 0x294);
OA_ASSERT_OFFSET(KingdomsUnitDef, object_name_capacity, 0x298);
OA_ASSERT_OFFSET(KingdomsUnitDef, script, 0x29c);
OA_ASSERT_OFFSET(KingdomsUnitDef, model, 0x2a0);

OA_STATIC_ASSERT(sizeof(KingdomsWeaponSlot) == 0x1c, "weapon slot size");
OA_STATIC_ASSERT(offsetof(KingdomsUnit, weapons) == 0x0c, "weapons");
OA_STATIC_ASSERT(offsetof(KingdomsWeaponSlot, weapon) == 0x0, "weapon");
OA_STATIC_ASSERT(offsetof(KingdomsWeaponSlot, switch_reload) == 0x14, "switch reload");
OA_STATIC_ASSERT(offsetof(KingdomsWeaponSlot, flags) == 0x1a, "weapon flags");
OA_STATIC_ASSERT(
    offsetof(KingdomsUnit, weapons) + offsetof(KingdomsWeaponSlot, weapon) == 0x0c, "first weapon"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsUnit, weapons) + offsetof(KingdomsWeaponSlot, switch_reload) == 0x20,
    "first switch reload"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsUnit, weapons) + offsetof(KingdomsWeaponSlot, flags) == 0x26,
    "first weapon flags"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsUnit, sight) + offsetof(KingdomsSight, sight_distance) == 0xa0,
    "sight_distance"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsUnit, sight) + offsetof(KingdomsSight, pos_copy) == 0x8c, "pos_copy"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsUnit, sight) + offsetof(KingdomsSight, selected_seat) == 0x84, "selected_seat"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsUnitDef, adjust_armor) + offsetof(KingdomsAdjust, radius) == 0x1ce,
    "armor radius"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsUnitDef, adjust_attack) + offsetof(KingdomsAdjust, radius) == 0x1e2,
    "attack radius"
);
OA_STATIC_ASSERT(
    offsetof(KingdomsUnitDef, adjust_joy) + offsetof(KingdomsAdjust, radius) == 0x1f6, "joy radius"
);

OA_KINGDOMS_END

#endif

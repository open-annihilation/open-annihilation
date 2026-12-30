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
#include "oa/kingdoms/core/unit.h"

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
    KingdomsUnit unit;
    KingdomsUnitDef def;

    check_size("KingdomsUnit", sizeof(KingdomsUnit), 0x138);
    check_size("KingdomsUnitDef", sizeof(KingdomsUnitDef), 0x2a4);
    check_size("KingdomsAdjust", sizeof(KingdomsAdjust), 0x14);
    check_size("KingdomsWeaponSlot", sizeof(KingdomsWeaponSlot), 0x1c);
    check_size("KingdomsSight", sizeof(KingdomsSight), 0x20);
    check_size("Unit", sizeof(Unit), 0x118);
    check_size("UnitDef", sizeof(UnitDef), 0x249);
    check_size("WeaponDef", sizeof(WeaponDef), 0x115);
    check_size("KingdomsGame", sizeof(KingdomsGame), 0x19f98);

    memset(&unit, 0, sizeof unit);
    unit.type_index = 0x0102;
    unit.health = -2;
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.weapons[0].flags = OA_KINGDOMS_SLOT_ATTACHED;
    unit.sight.sight_distance = 0x30;
    unit.pos_x = 0x00100000;
    check_byte("type_index", &unit, 0x00, 0x02);
    check_byte("type_index high", &unit, 0x01, 0x01);
    check_byte("health", &unit, 0x10c, 0xfe);
    check_byte("health high", &unit, 0x10d, 0xff);
    check_byte("alive", &unit, 0x133, 0x01);
    check_byte("slot flag", &unit, 0x26, OA_KINGDOMS_SLOT_ATTACHED);
    check_byte("sight", &unit, 0xa0, 0x30);
    check_byte("pos_x", &unit, 0x68, 0x00);
    check_byte("pos_x top", &unit, 0x6a, 0x10);

    memset(&def, 0, sizeof def);
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    def.adjust_armor.radius = 0x04030201;
    def.adjust_armor.kind = 1;
    def.name[0] = 'Q';
    check_byte("can fly", &def, 0x261, 0x08);
    check_byte("armor radius", &def, 0x1ce, 0x01);
    check_byte("armor kind", &def, 0x1d7, 0x01);
    check_byte("name", &def, 0x00, 'Q');

    return failures == 0 ? 0 : 1;
}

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
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/combat/model.h"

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
    KingdomsWeapon weapon;
    KingdomsShot shot;
    KingdomsFeature feature;
    KingdomsEffect effect;
    KingdomsRemoteBolt bolt;
    KingdomsDamageNode node;
    KingdomsHailBehavior hail;
    static KingdomsShotPool pool;
    static Game game;
    WeaponDef other_weapon;
    Projectile projectile;
    FeatureDef other_feature;

    check_size("KingdomsWeapon", sizeof(KingdomsWeapon), 0xd8);
    check_size("KingdomsMeleeBehavior", sizeof(KingdomsMeleeBehavior), 4);
    check_size("KingdomsLineOfSightBehavior", sizeof(KingdomsLineOfSightBehavior), 4);
    check_size("KingdomsBallisticBehavior", sizeof(KingdomsBallisticBehavior), 0xc);
    check_size("KingdomsLightningWeapon", sizeof(KingdomsLightningWeapon), 0x38);
    check_size("KingdomsFlameWeapon", sizeof(KingdomsFlameWeapon), 0x2c);
    check_size("KingdomsRemoteBehavior", sizeof(KingdomsRemoteBehavior), 0x30);
    check_size("KingdomsHailBehavior", sizeof(KingdomsHailBehavior), 0x38);
    check_size("KingdomsRemoteBolt", sizeof(KingdomsRemoteBolt), 0x45);
    check_size("KingdomsGuidedBehavior", sizeof(KingdomsGuidedBehavior), 8);
    check_size("KingdomsWanderingBehavior", sizeof(KingdomsWanderingBehavior), 0x1c);
    check_size("KingdomsDamageHeader", sizeof(KingdomsDamageHeader), 0x14);
    check_size("KingdomsDamageNode", sizeof(KingdomsDamageNode), 0x18);
    check_size("KingdomsShot", sizeof(KingdomsShot), 0xdc);
    check_size("KingdomsShotPool", sizeof(KingdomsShotPool), 300u * 0xdcu);
    check_size("KingdomsExplosionClass", sizeof(KingdomsExplosionClass), 0xc);
    check_size("KingdomsDamageFlame", sizeof(KingdomsDamageFlame), 4);
    check_size("KingdomsDamageFlamePool", sizeof(KingdomsDamageFlamePool), 8);
    check_size("KingdomsEffect", sizeof(KingdomsEffect), 0x65a);
    check_size("KingdomsEmitterBurst", sizeof(KingdomsEmitterBurst), 0x34);
    check_size("KingdomsEmitterLightning", sizeof(KingdomsEmitterLightning), 0x41);
    check_size("KingdomsEmitterSpray", sizeof(KingdomsEmitterSpray), 0x44);
    check_size("KingdomsFeatureCursor", sizeof(KingdomsFeatureCursor), 0xc);
    check_size("KingdomsFeature", sizeof(KingdomsFeature), 0x140);
    check_size("WeaponDef", sizeof(WeaponDef), 0x115);
    check_size("Projectile", sizeof(Projectile), 0x6b);
    check_size("FeatureDef", sizeof(FeatureDef), 0x100);
    check_size("FeatureDefCursor", sizeof(FeatureDefCursor), 0xc);
    check_size("Game", sizeof(Game), 0x3924d);
    check_size("KingdomsGame", sizeof(KingdomsGame), 0x19f98);

    memset(&weapon, 0, sizeof weapon);
    weapon.mana_per_shot = 1.0f;
    weapon.flags = OA_KINGDOMS_WEAPON_DAMAGE_FIRE | OA_KINGDOMS_WEAPON_NO_RADAR;
    weapon.name[0] = 'W';
    check_byte("mana_per_shot", &weapon, 0xd4, 0x00);
    check_byte("mana_per_shot_hi", &weapon, 0xd7, 0x3f);
    check_byte("weapon.flags", &weapon, 0xc8, 0x12);
    check_byte("weapon.name", &weapon, 0x0, 'W');

    memset(&shot, 0, sizeof shot);
    shot.flags = OA_KINGDOMS_SHOT_DEAD;
    shot.owner_byte = 9;
    shot.palette = 0x12345678;
    shot.model = 0xab;
    shot.stopped = 1;
    shot.pos_a = 0x04030201;
    shot.wander_seed = 0x04030201;
    check_byte("shot.flags", &shot, 0xd8, 0x02);
    check_byte("shot.owner_byte", &shot, 0x92, 9);
    check_byte("shot.palette", &shot, 0x54, 0x78);
    check_byte("shot.model", &shot, 0x93, 0xab);
    check_byte("shot.stopped", &shot, 0x97, 1);
    check_byte("shot.pos_a", &shot, 0x28, 0x01);
    check_byte("shot.wander_seed", &shot, 0xb8, 0x01);

    memset(&feature, 0, sizeof feature);
    feature.flags = OA_KINGDOMS_FEATURE_PICTURE | OA_KINGDOMS_FEATURE_BLOCKING;
    feature.spread_chance = 7;
    feature.stone = 0x04030201;
    feature.animation_cursor.frame = 0x0201;
    check_byte("feature.flags", &feature, 0x13c, 0x21);
    check_byte("feature.spread_chance", &feature, 0x139, 7);
    check_byte("feature.stone", &feature, 0x114, 0x01);
    check_byte("feature.animation_cursor.frame", &feature, 0xf0, 0x01);

    memset(&effect, 0, sizeof effect);
    effect.palette[0] = 0x04030201;
    effect.emitters_begin = 0x04030201;
    check_byte("effect.palette", &effect, 0x3a, 0x01);
    check_byte("effect.emitters_begin", &effect, 0x2e, 0x01);

    memset(&bolt, 0, sizeof bolt);
    bolt.show_effect = 1;
    bolt.section_high_byte = 0x5a;
    check_byte("bolt.show_effect", &bolt, 0x44, 1);
    check_byte("bolt.section_high_byte", &bolt, 0x18, 0x5a);

    memset(&node, 0, sizeof node);
    node.nil_flag = 1;
    node.colour = 1;
    check_byte("node.nil_flag", &node, 0x15, 1);
    check_byte("node.colour", &node, 0x14, 1);

    memset(&hail, 0, sizeof hail);
    hail.duration = 30;
    hail.particles_per_second = 4;
    check_byte("hail.duration", &hail, 0x30, 30);
    check_byte("hail.particles_per_second", &hail, 0x34, 4);

    memset(&pool, 0, sizeof pool);
    pool.shots[299].flags = OA_KINGDOMS_SHOT_CREATOR_LOW;
    check_byte("pool.shots[299].flags", &pool, 299u * 0xdcu + 0xd8u, 0x04);

    memset(&game, 0, sizeof game);
    game.local_player_index = 6;
    check_byte("Game.local_player_index", &game, 0x2a42, 6);

    (void)other_weapon;
    (void)projectile;
    (void)other_feature;
    return failures == 0 ? 0 : 1;
}

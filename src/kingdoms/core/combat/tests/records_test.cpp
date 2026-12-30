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
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"

#include <cstdio>
#include <cstring>
#include <type_traits>

static_assert(!std::is_same_v<oa::WeaponDef, oa::kingdoms::KingdomsWeapon>);
static_assert(!std::is_same_v<oa::Projectile, oa::kingdoms::KingdomsShot>);
static_assert(!std::is_same_v<oa::FeatureDef, oa::kingdoms::KingdomsFeature>);
static_assert(!std::is_same_v<oa::Game, oa::kingdoms::KingdomsGame>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsWeapon>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsShot>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsEffect>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsFeature>);
static_assert(std::is_trivially_copyable_v<oa::kingdoms::KingdomsShot>);
static_assert(sizeof(oa::kingdoms::KingdomsWeapon) == 0xd8);
static_assert(sizeof(oa::kingdoms::KingdomsShot) == 0xdc);
static_assert(sizeof(oa::kingdoms::KingdomsShotPool) == 300 * 0xdc);
static_assert(sizeof(oa::kingdoms::KingdomsEffect) == 0x65a);
static_assert(sizeof(oa::kingdoms::KingdomsFeatureCursor) == 0xc);
static_assert(sizeof(oa::kingdoms::KingdomsFeature) == 0x140);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsFeatureCursor>);
static_assert(sizeof(oa::kingdoms::KingdomsRemoteBolt) == 0x45);
static_assert(sizeof(oa::kingdoms::KingdomsDamageFlamePool) == 8);
static_assert(sizeof(oa::WeaponDef) == 0x115);
static_assert(sizeof(oa::Projectile) == 0x6b);
static_assert(sizeof(oa::FeatureDef) == 0x100);
static_assert(sizeof(oa::FeatureDefCursor) == 0xc);
static_assert(sizeof(oa::Game) == 0x3924d);
static_assert(offsetof(oa::kingdoms::KingdomsWeapon, mana_per_shot) == 0xd4);
static_assert(offsetof(oa::kingdoms::KingdomsWeapon, flags) == 0xc8);
static_assert(offsetof(oa::kingdoms::KingdomsShot, flags) == 0xd8);
static_assert(offsetof(oa::kingdoms::KingdomsShot, wander_seed) == 0xb8);
static_assert(offsetof(oa::kingdoms::KingdomsFeature, animation_cursor) == 0xf0);
static_assert(offsetof(oa::kingdoms::KingdomsFeature, shadow_cursor) == 0xfc);
static_assert(offsetof(oa::kingdoms::KingdomsFeature, stone) == 0x114);
static_assert(offsetof(oa::kingdoms::KingdomsFeature, frozen) == 0x118);
static_assert(offsetof(oa::kingdoms::KingdomsFeature, palette) == 0x11c);
static_assert(offsetof(oa::kingdoms::KingdomsFeatureCursor, frame) == 0x0);
static_assert(offsetof(oa::kingdoms::KingdomsFeatureCursor, sequence) == 0x8);
static_assert(offsetof(oa::kingdoms::KingdomsShot, palette) == 0x54);
static_assert(offsetof(oa::kingdoms::KingdomsShot, model) == 0x93);
static_assert(offsetof(oa::kingdoms::KingdomsShot, stopped) == 0x97);
static_assert(offsetof(oa::kingdoms::KingdomsShot, owner_byte) == 0x92);
static_assert(offsetof(oa::kingdoms::KingdomsFeature, flags) == 0x13c);
static_assert(offsetof(oa::kingdoms::KingdomsEffect, palette) == 0x3a);
static_assert(offsetof(oa::kingdoms::KingdomsEffect, emitters_begin) == 0x2e);
static_assert(offsetof(oa::kingdoms::KingdomsRemoteBolt, show_effect) == 0x44);
static_assert(offsetof(oa::kingdoms::KingdomsDamageNode, nil_flag) == 0x15);
static_assert(offsetof(oa::kingdoms::KingdomsHailBehavior, duration) == 0x30);
static_assert(offsetof(oa::WeaponDef, key) == 0x0);
static_assert(offsetof(oa::Game, local_player_index) == 0x2a42);

int main() {
    oa::kingdoms::KingdomsWeapon weapon{};
    oa::kingdoms::KingdomsEffect effect{};
    int failures = 0;

    weapon.mana_per_shot = 1.0f;
    weapon.flags = OA_KINGDOMS_WEAPON_SOUND_TRIGGER;
    effect.palette[0] = 0x04030201;
    const auto* weapon_bytes = reinterpret_cast<const unsigned char*>(&weapon);
    const auto* effect_bytes = reinterpret_cast<const unsigned char*>(&effect);
    if (weapon_bytes[0xd4] != 0x00 || weapon_bytes[0xd7] != 0x3f || weapon_bytes[0xc8] != 0x00 ||
        weapon_bytes[0xc9] != 0x02) {
        std::fprintf(stderr, "KingdomsWeapon field bytes misplaced\n");
        ++failures;
    }
    if (effect_bytes[0x3a] != 0x01) {
        std::fprintf(stderr, "KingdomsEffect palette bytes misplaced\n");
        ++failures;
    }
    return failures == 0 ? 0 : 1;
}

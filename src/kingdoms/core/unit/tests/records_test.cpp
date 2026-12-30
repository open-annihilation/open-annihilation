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
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <cstddef>
#include <type_traits>

static_assert(!std::is_same_v<oa::Unit, oa::kingdoms::KingdomsUnit>);
static_assert(!std::is_same_v<oa::UnitDef, oa::kingdoms::KingdomsUnitDef>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsUnit>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsUnitDef>);
static_assert(std::is_trivially_copyable_v<oa::kingdoms::KingdomsUnit>);
static_assert(sizeof(oa::kingdoms::KingdomsUnit) == 0x138);
static_assert(sizeof(oa::kingdoms::KingdomsUnitDef) == 0x2a4);
static_assert(sizeof(oa::kingdoms::KingdomsAdjust) == 0x14);
static_assert(offsetof(oa::kingdoms::KingdomsUnit, health) == 0x10c);
static_assert(offsetof(oa::kingdoms::KingdomsUnit, flags) == 0x130);
static_assert(offsetof(oa::kingdoms::KingdomsUnit, weapons) == 0x0c);
static_assert(sizeof(oa::kingdoms::KingdomsWeaponSlot) == 0x1c);
static_assert(offsetof(oa::kingdoms::KingdomsWeaponSlot, weapon) == 0x0);
static_assert(offsetof(oa::kingdoms::KingdomsWeaponSlot, switch_reload) == 0x14);
static_assert(offsetof(oa::kingdoms::KingdomsWeaponSlot, flags) == 0x1a);
static_assert(
    offsetof(oa::kingdoms::KingdomsUnit, sight) +
        offsetof(oa::kingdoms::KingdomsSight, sight_distance) ==
    0xa0
);
static_assert(offsetof(oa::kingdoms::KingdomsUnitDef, trait_flags) == 0x260);
static_assert(offsetof(oa::kingdoms::KingdomsUnitDef, model) == 0x2a0);
static_assert(sizeof(oa::Unit) != sizeof(oa::kingdoms::KingdomsUnit));
static_assert(sizeof(oa::kingdoms::KingdomsGame) == 0x19f98);

int main() {
    return 0;
}

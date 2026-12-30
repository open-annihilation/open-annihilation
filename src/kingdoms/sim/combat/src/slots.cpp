// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/combat/slots.hpp"

#include <cstring>

namespace oa::kingdoms::sim::combat {

void clear_weapon_words(void*, KingdomsUnit& unit, int32_t slot) noexcept {
    auto& weapon = unit.weapons[slot];
    WeaponTarget target{};
    static_assert(sizeof(target) == sizeof(weapon.block_after_weapon));
    std::memcpy(&target, weapon.block_after_weapon, sizeof(target));
    target.unit_or_x = 0;
    target.marker_or_z = unit_target;
    std::memcpy(weapon.block_after_weapon, &target, sizeof(target));
}

} // namespace oa::kingdoms::sim::combat

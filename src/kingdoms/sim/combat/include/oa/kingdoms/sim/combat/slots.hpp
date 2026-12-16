// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Preparing the three weapon targets during unit placement.
#pragma once

#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/core/units.hpp"

namespace oa::kingdoms::sim::combat {

/// Clears a slot's target without starting TargetCleared.
///
/// @param[in,out] unit unit being placed
/// @param slot zero-based weapon index in the range 0 to 2
void clear_weapon_words(void*, KingdomsUnit& unit, int32_t slot) noexcept;

/// Installs the two weapon calls used while filling a unit slot.
///
/// The match supplies its target clearing function with the same context as
/// its other unit calls. An occupied slot becoming busy sees the cleared target.
///
/// @param[in,out] calls unit calls whose context and other entries stay unchanged
template <void (*clear_target)(void*, KingdomsUnit&, uint32_t)>
void bind_weapon_slots(core::units::UnitCalls& calls) noexcept {
    calls.clear_weapon_words = clear_weapon_words;
    calls.ready_weapon_slot = [](void* context, KingdomsUnit& unit, int32_t slot) {
        sim_set_weapon_busy(unit, static_cast<uint8_t>(slot), TargetHooks{context, clear_target});
    };
}

} // namespace oa::kingdoms::sim::combat

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shot updates during a simulation tick.
#pragma once

#include "oa/kingdoms/sim/combat/pulses.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"

namespace oa::kingdoms::data::defs_units {
struct LoadedWeapon;
}

namespace oa::kingdoms::sim::combat {

/// Services used by the shot walk. A missing call ends play when reached.
struct ShotWalkHooks {
    void* context{};
    /// Resolves the owner's pieces for the given slot and piece. A slot of three
    /// means no weapon matched. A flame asks for its current piece with -1.
    script::calls::PieceTable (*pieces)(void*, const KingdomsUnit&, uint32_t slot, int32_t piece){};
    /// Plays the burst sound at the source position in 16.16. The result is unused.
    void (*sound)(void*, uint16_t sound, int32_t priority, map::CellPoint position){};
    /// Steers the guided shot, then advances it through the line of sight step.
    void (*guided)(void*, const KingdomsGuidedBehavior&, KingdomsShot&, ShotEnv&){};
    /// Advances a remote effect, including its subtype's pulse and expiry.
    void (*remote)(void*, const data::defs_units::LoadedWeapon&, KingdomsShot&, ShotEnv&){};
    script::calls::ScriptCallHooks scripts{};
    FlightHooks flight{};
    TrailHooks trails{};
    HailHooks hail{};
};

/// Advances every shot in order and compacts the pool once after the walk.
///
/// A burst spends its round even when the pool is full. Newly claimed shots
/// take their first step in this walk. Spread changes the following round.
///
/// @param[in,out] env pool, match clock, units, weapons, random streams and impact calls
/// @param weapons loaded definitions in file order, starting at weapon reference one
/// @param hooks piece, sound, flight and effect services
void sim_step_shot_records(
    ShotEnv& env,
    std::span<const data::defs_units::LoadedWeapon> weapons,
    const ShotWalkHooks& hooks
);

} // namespace oa::kingdoms::sim::combat

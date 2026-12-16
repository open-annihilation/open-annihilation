// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit queries, flying pieces, lightning and flame trails.
#pragma once

#include "oa/kingdoms/data/defs_effects.hpp"
#include "oa/kingdoms/sim/combat/flight.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

namespace oa::kingdoms::sim::combat {

/// Calls made by a command on the hovered unit. Each is required when reached.
struct HoverHooks {
    void* context{};
    /// Tests both console switches on the current console. Only the low byte counts.
    uint8_t (*enabled)(void*){};
    /// Returns the unit under the cursor, or null for none.
    KingdomsUnit* (*hover)(void*){};
};

/// Marks a live, unflagged unit under the cursor and removes its kill credit
/// when both console switches allow it.
///
/// @param[in,out] hooks console and hover lookup
void sim_flag_queried_unit(const HoverHooks& hooks);

/// Chooses the active spell or the first occupied slot.
/// @param unit live selection and equipped spells
/// @param definition unit traits
/// @return slot in the low byte, retaining the upper bytes of the first or second
/// spell reference when falling back to either of those slots
[[nodiscard]] uint32_t
sim_selected_spell(const KingdomsUnit& unit, const KingdomsUnitDef& definition) noexcept;

/// Tests whether the unit has weapons and a usable slot selected.
///
/// @param unit unit whose top two flag bits select the slot
/// @param definition that unit's definition
/// @return one for slots zero through two on an armed unit, otherwise zero
[[nodiscard]] uint32_t
sim_weapon_slot_ready(const KingdomsUnit& unit, const KingdomsUnitDef& definition) noexcept;

/// Sends the piece request to the match's flying-piece pool.
///
/// @param[in,out] store pool and its cache
/// @param request piece index, motion and lifetime
/// @param unit unit named by the request
/// @param definition that unit's definition
/// @param[in,out] machine unit's script machine
/// @param[in,out] pieces live pieces of that machine
/// @param blood nonzero to ask the script for a blood effect
/// @param links model and vertex references
/// @param scripts synchronous script queries
/// @param hooks emitter operations
void sim_forward_unit_blood(
    script::calls::FlyingStore store,
    const script::calls::FlyingRequest& request,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    script::calls::PieceMachine& machine,
    script::calls::ScriptPiece* pieces,
    uint8_t blood,
    const script::calls::PieceLinks& links,
    const script::calls::ScriptCallHooks& scripts,
    const script::calls::FlyingHooks& hooks
) noexcept;

#pragma pack(push, 1)

/// A flame's contact latch and predicted end point in 16.16 units.
struct FlameImpact {
    uint8_t stopped{};
    map::CellPoint goal{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(FlameImpact, 13);
OA_ASSERT_OFFSET(FlameImpact, stopped, 0);
OA_ASSERT_OFFSET(FlameImpact, goal, 1);

/// Shot actions supplied by the match. Each is required when reached.
struct TrailHooks {
    void* context{};
    /// Copies the named effect into the destination object and returns its full reference.
    oa_ref32 (*copy_effect)(void*, KingdomsEffect&, const KingdomsEffect&){};
    /// Advances the emitter and removes spent particles. The low byte says whether any remain.
    uint8_t (*step)(void*, oa_ref32 emitter){};
    /// Appends up to count particles on that emitter with a 16.16 origin and velocity.
    void (*emit)(
        void*,
        oa_ref32 emitter,
        uint32_t count,
        const map::CellPoint& origin,
        const map::CellPoint& velocity,
        int32_t ticks
    ){};
};

/// Initializes a lightning shot and binds the first exact match for its effect name.
///
/// @param behavior lightning settings and optional picture name
/// @param[in,out] shot shot to initialize, retaining its effect if no name matches
/// @param unit firing unit
/// @param slot firing slot and aim
/// @param site resolved pieces, script and side
/// @param[in,out] env clock, weapon table, definitions and veteran call
/// @param flight nimbus picture call
/// @param effects definitions in load order
/// @param[out] destination one free effect per shot, or null when no space remains
/// @param hooks effect copy operation
void sim_bind_named_weapon(
    const KingdomsLightningWeapon& behavior,
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const LaunchSite& site,
    ShotEnv& env,
    const FlightHooks& flight,
    const data::defs_effects::EffectTable& effects,
    KingdomsEffect* destination,
    const TrailHooks& hooks
);

/// Releases the shot if its owner died or was flagged, otherwise steps it.
///
/// @param[in,out] shot shot to release or step
/// @param[in,out] env match, units, map, pictures, damage and release operation
/// @param flight particle grid call
void sim_step_owned_shot(KingdomsShot& shot, ShotEnv& env, const FlightHooks& flight);

/// Predicts a flame's destination, then emits a particle each tick until expiry.
///
/// @param[in,out] shot live position, predicted impact and particle lifetime
/// @param[in,out] env match clock, units, map, pictures, impacts and random stream
/// @param pieces owner's script pieces
/// @param scripts synchronous weapon piece query
/// @param hooks particle operations
/// @quirk Without a collision the particle lifetime includes one extra tick.
/// A lost owner with no emitter leaves the shot alone.
void sim_step_wobble_shot(
    KingdomsShot& shot,
    ShotEnv& env,
    const script::calls::PieceTable& pieces,
    const script::calls::ScriptCallHooks& scripts,
    const TrailHooks& hooks
);

/// Resolves the unit's death explosion without allocating a projectile slot.
/// @param unit position and owning seat
/// @param definition explosion spells
/// @param self_destruct nonzero selects the self-destruct spell
/// @param[in,out] env map, weapons and area hit services
void sim_detonate_unit(
    const KingdomsUnit& unit, const KingdomsUnitDef& definition, int32_t self_destruct, ShotEnv& env
);

} // namespace oa::kingdoms::sim::combat

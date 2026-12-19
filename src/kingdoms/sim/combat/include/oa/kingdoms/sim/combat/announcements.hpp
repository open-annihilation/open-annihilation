// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A unit's death told to the other players, and the shot this machine creates.
#pragma once

#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::combat {

/// Reads the mana cost at the caster's current strength.
/// @param spell definition supplying the unscaled cost
/// @param unit caster, or null for a zero cost
/// @param walk live unit definitions and veteran settings
/// @return the full quotient before the caller rounds it to a pool value
[[nodiscard]] double mana_per_shot(
    const KingdomsWeapon& spell, const KingdomsUnit* unit, const core::walk::WalkHooks& walk
);

#pragma pack(push, 1)

/// A hit sent to the owner of the target. Direction is the high byte of a heading.
struct HitRecord {
    uint8_t record_type{};
    uint16_t target{};
    uint16_t source{};
    int16_t amount{};
    uint8_t direction{};
    uint8_t kind{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(HitRecord, 9);
OA_ASSERT_OFFSET(HitRecord, record_type, 0);
OA_ASSERT_OFFSET(HitRecord, target, 1);
OA_ASSERT_OFFSET(HitRecord, source, 3);
OA_ASSERT_OFFSET(HitRecord, amount, 5);
OA_ASSERT_OFFSET(HitRecord, direction, 7);
OA_ASSERT_OFFSET(HitRecord, kind, 8);

/// Match calls. Each missing call ends the program and names the call when reached.
struct AnnouncementHooks {
    void* context{};
    /// Returns the network id of a seat, or all bits set for a free or absent seat.
    uint32_t (*credit_id)(void*, uint8_t seat){};
    /// Returns the first local network id or all bits set if none is playing.
    uint32_t (*local_route)(void*){};
    /// Applies a non-healing hit on this machine before checking the owner's status.
    void (*apply_hit)(void*, const HitRecord&){};
    /// Broadcast the indicated record on the given network id before returning.
    void (*send_hit)(void*, uint32_t route, const HitRecord&){};
    /// Broadcasts the complete eleven-byte record before the local death.
    void (*send_death)(void*, uint32_t route, const core::pool::KillRecord&){};
    /// Broadcasts the shot after the behavior has positioned it.
    void (*send_projectile)(void*, uint32_t route, const ProjectileNotice&){};
    /// Starts the unit's explosion, selecting SelfDestructAs when the second value is 1.
    void (*explode)(void*, KingdomsUnit&, int32_t self_destruct){};
    /// Returns the selected live target or null, clearing an invalid aim on the unit.
    KingdomsUnit* (*weapon_target)(void*, KingdomsUnit&, uint32_t index){};
    /// Reads the slot's three 16.16 coordinates after the target check.
    map::CellPoint (*slot_position)(void*, const KingdomsWeaponSlot&){};
    /// Queries the behavior. Only the low byte decides whether the shot stays local.
    int32_t (*keep_shot)(void*, oa_ref32 behavior){};
    /// Resolve a target and start aiming, then check the live aim and mana.
    bool (*aim)(void*, oa_ref32 behavior, KingdomsUnit&, KingdomsWeaponSlot&){};
    bool (*ready)(void*, oa_ref32 behavior, KingdomsUnit&, KingdomsWeaponSlot&){};
    /// Resolves a unit's script machine and model pieces. Required for piece queries.
    script::calls::PieceTable (*pieces)(void*, const KingdomsUnit&){};
    /// Reads the behavior's low byte. Nonzero aims directly at the unit origin.
    int32_t (*direct_aim)(void*, oa_ref32 behavior){};
    /// Computes both aim words for the displacement from the firing piece in 16.16.
    void (*solve_aim)(
        void*, oa_ref32 behavior, KingdomsUnit&, KingdomsWeaponSlot&, const map::CellPoint&
    ){};
    /// Checks the behavior's range and target restrictions. A nonzero word allows aiming.
    int32_t (*unit_range)(
        void*, oa_ref32, const KingdomsUnit&, const KingdomsUnit&, const KingdomsWeapon&
    ){};
    /// Checks the ground point with the equipped behavior. A nonzero word allows aiming.
    int32_t (*point_range)(
        void*, oa_ref32, const KingdomsUnit&, const map::CellPoint&, const KingdomsWeapon&
    ){};
    /// Announces the two updated angles and the slot after AimWeapon returns.
    void (*send_aim)(void*, const KingdomsUnit&, uint16_t, uint16_t, uint8_t){};
};

/// The same unit pool and script calls serve a death and the sweep it can start.
struct Announcements {
    core::units::UnitEnv& units;
    core::pool::DeathHooks death{};
    script::calls::ScriptCallHooks scripts{};
    AnnouncementHooks calls{};
};

/// Marks the unit tables for release during shutdown.
///
/// @param[out] cleanup_pending unit-table cleanup flag, set to one
void sim_enable_meteors(uint32_t& cleanup_pending) noexcept;

/// Announces a death, applies it locally and handles the loss of a monarch.
///
/// @param[in,out] env match, unit pool, script calls and network routes
/// @param[in,out] unit dying unit, possibly removed before the call returns
/// @param kind whole death kind passed to Killed
/// @quirk Killed can change the kind as well as the percentage and wreck level.
void net_send_unit_death(Announcements& env, KingdomsUnit& unit, int32_t kind);

/// Removes the units left on a seat after the loss of its monarch.
///
/// @param[in,out] env match and unit pool, including the seat's inclusive slot range
/// @param seat player index in the low byte
void sim_destroy_player_units(Announcements& env, uint32_t seat);

/// Applies a hit, then shares it when a remote seat owns the victim.
///
/// @param[in,out] env match, unit definitions and network calls
/// @param attacker source of the hit, possibly absent
/// @param[in,out] victim unit hit or healed
/// @param amount signed damage before the activity scale
/// @param kind whole hit kind, stored in one byte
/// @param heading direction in turns of 65536
void net_send_weapon_hit(
    Announcements& env,
    const KingdomsUnit* attacker,
    KingdomsUnit& victim,
    int32_t amount,
    uint32_t kind,
    uint32_t heading
);

/// Asks the equipped spell whether the unit may target this world position.
/// @param env live weapon table and point range dispatch
/// @param unit caster
/// @param point destination in 16.16 world units
/// @param slot only the low byte selects a weapon
/// @return the full range result, or zero for an empty slot
[[nodiscard]] int32_t sim_weapon_accepts_point(
    const Announcements& env, const KingdomsUnit& unit, const map::CellPoint& point, uint32_t slot
);

/// Sets the active weapon's ground coordinates and clears pending targeting flags.
/// @param env unit definitions
/// @param[in,out] unit caster
/// @param point world position whose whole X and Z are stored
/// @param slot zero-based weapon index
/// @quirk The smallest Z coordinate is reserved for a unit target and advances by one.
void sim_aim_ground(
    const ShotEnv& env, KingdomsUnit& unit, const map::CellPoint& point, uint32_t slot
);

/// Resolves the ground or unit point for a spell and leads a moving target.
/// @param[in,out] env match, terrain, movement and model state
/// @param[in,out] unit caster, whose stale target is cleared
/// @param[in,out] point world position in 16.16, unchanged if no target remains
/// @param slot zero-based spell index
/// @return whether the slot has a target
[[nodiscard]] bool
sim_weapon_point(Announcements& env, KingdomsUnit& unit, map::CellPoint& point, uint32_t slot);

/// Updates the slot's target point and angles from the firing piece.
/// @param[in,out] env live piece, target and behavior services
/// @param behavior equipped spell's behavior
/// @param[in,out] unit casting unit
/// @param[in,out] slot equipped spell
void sim_refresh_weapon_aim(
    Announcements& env, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot
);

/// Checks mana, reload, aim tolerance and facing before a spell can fire.
/// @param[in,out] env live match and movement pool
/// @param behavior equipped spell's behavior
/// @param[in,out] unit casting unit
/// @param[in,out] slot equipped spell
/// @return whether the new aim was accepted
/// @quirk A rejected aim keeps the updated target position but restores both old angles.
[[nodiscard]] bool sim_weapon_ready(
    Announcements& env, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot
);

/// Checks whether the horizontal distance is below the spell's minimum.
/// @param unit casting unit
/// @param point ground point or target position, in 16.16
/// @param spell equipped definition
/// @return true only for a point strictly inside the minimum
[[nodiscard]] bool inside_minimum_range(
    const KingdomsUnit& unit, const map::CellPoint& point, const KingdomsWeapon& spell
) noexcept;

/// Checks an equipped spell against a unit, first for damage and then for range.
/// @param env live slots, damage table and spell behaviors
/// @param unit casting unit
/// @param target unit to test
/// @param slot low byte selects the equipped spell
/// @return the behavior's full result, or zero for an empty slot or nonpositive damage
[[nodiscard]] int32_t sim_slot_target_range(
    const Announcements& env, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t slot
);

/// Tests an equipped spell's minimum distance against another unit.
/// @param table live spell definitions
/// @param unit casting unit
/// @param target unit to test
/// @param slot low byte selects the equipped spell
/// @return true for an empty slot or a target strictly inside the minimum
[[nodiscard]] bool sim_slot_inside_minimum_range(
    const WeaponTable& table, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t slot
) noexcept;

/// Tests an equipped spell's minimum distance against a world position.
/// @param table live spell definitions
/// @param unit casting unit
/// @param point position to test, in 16.16
/// @param slot low byte selects the equipped spell
/// @return true for an empty slot or a point strictly inside the minimum
[[nodiscard]] bool sim_slot_point_inside_minimum_range(
    const WeaponTable& table, const KingdomsUnit& unit, const map::CellPoint& point, uint32_t slot
) noexcept;

/// Chooses a unit or ground target, sets the rest heading and starts AimWeapon.
/// @param[in,out] env live match, model, path and behavior services
/// @param behavior equipped spell's behavior
/// @param[in,out] unit casting unit
/// @param[in,out] slot equipped spell
/// @return whether the target is valid, including while an earlier aim is pending
[[nodiscard]] bool
sim_aim_weapon(Announcements& env, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot);

/// Advances the equipped spells, including pending releases and selection changes.
/// @param[in,out] env live definitions, unit walk, shot storage, aim and script services
/// @param[in,out] unit caster whose slots are due this tick
/// @quirk An already requested release can proceed without starting a new firing script.
void sim_step_weapon_slots(Announcements& env, KingdomsUnit& unit);

/// Claims a shot, starts its behavior, spends mana, shares it and runs RockUnit.
///
/// @param[in,out] env match with the shot pool and weapon table in units.shots
/// @param behavior weapon behavior that places the shot and decides whether to share
/// @param[in,out] unit firing unit
/// @param[in,out] slot weapon slot whose firing flags are cleared after placement
void net_send_projectile(
    Announcements& env, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot
);

/// Names of the combat routines declared here that have no body yet.
///
/// @return those names, in declaration order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::combat

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A unit's death told to the other players, and the shot this machine creates.
#pragma once

#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::combat {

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
    /// Returns the weapon's mana cost at the firing unit's level, rounded to float.
    float (*shot_cost)(void*, const KingdomsWeapon&, const KingdomsUnit&){};
    /// Queries the behavior. Only the low byte decides whether the shot stays local.
    int32_t (*keep_shot)(void*, oa_ref32 behavior){};
};

/// The same unit pool and script calls serve a death and the sweep it can start.
struct Announcements {
    core::units::UnitEnv& units;
    core::pool::DeathHooks death{};
    script::calls::ScriptCallHooks scripts{};
    core::commands::ManaHooks mana{};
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

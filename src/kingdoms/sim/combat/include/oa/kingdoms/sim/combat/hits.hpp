// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Weapon targets, paralysis and the receiving side of a hit.
#pragma once

#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

namespace oa::kingdoms::sim::combat {

#pragma pack(push, 1)

/// Marks the second target word as a unit id selector instead of a ground coordinate.
inline constexpr uint16_t unit_target = 0x8000;

/// Target words and the last resolved world point of an equipped spell.
struct WeaponTarget {
    int16_t unit_or_x{};
    uint16_t marker_or_z{};
    map::CellPoint position{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(WeaponTarget, 16);
OA_ASSERT_OFFSET(WeaponTarget, unit_or_x, 0);
OA_ASSERT_OFFSET(WeaponTarget, marker_or_z, 2);
OA_ASSERT_OFFSET(WeaponTarget, position, 4);

struct ShotEnv;

/// Checks the selected weapon against the unit's traits.
/// @param env unit definitions
/// @param unit caster
/// @param slot zero-based spell index
/// @return whether this slot may resolve a target
[[nodiscard]] bool selected_slot(const ShotEnv& env, const KingdomsUnit& unit, uint32_t slot);

/// Reads a target without exposing the packed slot's storage.
/// @param slot equipped spell
/// @return the two target words and the last resolved point
[[nodiscard]] WeaponTarget read_target(const KingdomsWeaponSlot& slot);

/// Finds the live unit selected by a spell, including the last unit in the pool.
/// @param env live units, definitions and script service
/// @param[in,out] unit caster, whose invalid target is cleared
/// @param slot zero-based spell index
/// @return the target or null for a ground point, empty slot or unavailable unit
[[nodiscard]] KingdomsUnit*
sim_weapon_target(const ShotEnv& env, KingdomsUnit& unit, uint32_t slot);

/// Stores the target's unit index and resets targeting state for an active slot.
///
/// @param env unit definitions
/// @param[in,out] unit caster
/// @param target unit to follow
/// @param slot zero-based spell index
/// @quirk A repeated target still resets the dirty bits.
void sim_set_weapon_target(
    const ShotEnv& env, KingdomsUnit& unit, const KingdomsUnit& target, uint32_t slot
);

/// Clears a weapon's current target and signals TargetCleared for the active slot.
///
/// @param env definitions and the match's named script service
/// @param[in,out] unit holder of the target and script
/// @param slot zero-based weapon slot
/// @quirk An already clear target needs neither a definition nor a script.
void sim_clear_weapon_target(const ShotEnv& env, KingdomsUnit& unit, uint32_t slot);

/// Calls made when a weapon becomes busy or ready.
struct TargetHooks {
    void* context{};
    /// Clears the unit's target words for the whole slot index and runs TargetCleared
    /// when appropriate. No result. A missing call ends play.
    void (*clear_weapon_target)(void*, KingdomsUnit&, uint32_t slot){};
};

/// Script machine and model pieces belonging to one unit.
struct HitModel {
    script::calls::PieceMachine* machine{};
    const script::calls::ScriptPiece* pieces{};
};

/// Calls that supply the model and the directed spray. Missing calls end play when reached.
struct HitHooks {
    void* context{};
    /// Resolves the unit's machine reference and the pieces that follow it.
    HitModel (*model)(void*, oa_ref32 machine){};
    /// Adds up to count particles to the emitter, using the world point and direction
    /// in 16.16 units. The emitter is the receiving object. No result.
    void (*emit)(
        void*,
        oa_ref32 emitter,
        int32_t count,
        const map::CellPoint& point,
        const map::CellPoint& direction
    ){};
};

/// Match records and services for a received hit. The order queue owns the unit pool,
/// seat and definition lookups, order store and simulation random state.
struct HitEnv {
    orders::OrderQueueEnv& queue;
    const orders::BuilderSquadHooks& reactions;
    script::calls::ScriptCallHooks scripts{};
    script::calls::FlyingHooks effects{};
    HitHooks calls{};
    uint8_t blood{};
};

/// Marks occupied weapons busy and clears each newly busy target in slot order.
///
/// @param[in,out] unit unit holding the weapons
/// @param slot zero-based slot or 3 for all three
/// @param hooks target clearing and script notification
void sim_set_weapon_busy(KingdomsUnit& unit, uint8_t slot, const TargetHooks& hooks);

/// Readies occupied weapons and clears each newly ready target in slot order.
///
/// @param[in,out] unit unit holding the weapons
/// @param slot zero-based slot or 3 for all three
/// @param hooks target clearing and script notification
void sim_clear_weapon_busy(KingdomsUnit& unit, uint8_t slot, const TargetHooks& hooks);

/// Tests the three weapon slots for a unit target.
///
/// @param unit unit whose slots are searched
/// @param other unit whose pool index is sought
/// @return one for a matching unit target, zero otherwise
/// @quirk The stored index is signed, so an index above 32767 never matches.
[[nodiscard]] int32_t
sim_weapon_slot_holds_id(const KingdomsUnit& unit, const KingdomsUnit& other) noexcept;

/// Extends a matching paralysis order or puts a new one at the head of the queue.
///
/// @param[in,out] queue match owning the unit and its orders
/// @param[in,out] unit local unit to paralyze unless immune or held for removal
/// @param ticks duration to add, wrapping at 32 bits
void sim_apply_paralyze(orders::OrderQueueEnv& queue, KingdomsUnit& unit, int32_t ticks);

/// Applies healing, paralysis or damage to a live slot and starts its hit effects.
///
/// @param[in,out] env match, orders, scripts and particle calls
/// @param hit decoded nine-byte hit
/// @quirk A local lethal hit keeps negative health and skips HitByWeapon. A remote
/// death clamps health to zero and may spray blood both before and after the script.
void net_handle_weapon_hit(HitEnv& env, const HitRecord& hit);

} // namespace oa::kingdoms::sim::combat

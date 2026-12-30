// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Aiming, launching and stepping shots.
#pragma once

#include "oa/base/geometry.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

#include <span>

namespace oa::kingdoms::sim::combat {

struct Announcements;

/// Calls supplied by the match for the active shot.
struct FlightHooks {
    void* context{};
    /// Dispatches a shot to its weapon behavior, which can change the pool. Null ends play.
    void (*step)(void*, oa_ref32 behavior, KingdomsShot& shot){};
    /// Starts the side's nimbus picture on the firing unit's machine at frame zero. Null ends play.
    void (*start_nimbus)(void*, oa_ref32 machine, oa_ref32 art, int32_t frame){};
    /// Advances the effect grid, adding particles when active. Its low byte reports
    /// remaining particles. Null ends play.
    uint8_t (*step_grid)(void*, oa_ref32 effect, int32_t active){};
};

/// One side with its owner's reference to the palette member.
struct LaunchSide {
    const KingdomsSide* side{};
    oa_ref32 palette{};
};

/// The firing unit's piece table, script calls and sides in load order.
/// A zero or absent side slot, missing side or missing palette reference ends play.
struct LaunchSite {
    script::calls::PieceTable pieces{};
    script::calls::ScriptCallHooks script_calls{};
    std::span<const LaunchSide> sides{};
};

/// Measures a guided shot's turn from its velocity to the target displacement.
/// @param step velocity in pixels per tick
/// @param target displacement in pixels
/// @return radians, or zero for a vector of zero length
/// @quirk The first length and the dot product round to single precision.
[[nodiscard]] double
defs_angle_between_vectors(base::geometry::Vec3f step, base::geometry::Vec3f target) noexcept;

/// Steps shots whose burst counts are zero, rechecking the count after each slot.
///
/// @param[in,out] env shot pool and weapon table
/// @param hooks weapon behavior dispatch
void sim_step_idle_shots(ShotEnv& env, const FlightHooks& hooks);

/// Tests the point's cell against the unit's rounded footprint on both axes.
///
/// @param unit unit with position in 16.16 and dimensions in cells
/// @param point world point in 16.16
/// @return one inside the footprint, zero outside
[[nodiscard]] int32_t
sim_point_in_footprint(const KingdomsUnit& unit, const map::CellPoint& point) noexcept;

/// Resolves a direct hit if the shot connects, then releases it in every case.
///
/// @param[in,out] shot shot at the point to probe
/// @param[in,out] env map, unit window, damage and picture calls
void sim_strike_and_release(KingdomsShot& shot, ShotEnv& env);

/// Chooses the higher or lower of the two possible arcs.
///
/// @param arc gravity adjustment and preference for the high arc
/// @param delta displacement in world units, rounded to single precision
/// @param speed world units per tick
/// @param game match supplying gravity in 16.16
/// @return angle truncated toward zero in turns of 65536, or 0x8000 for no solution
[[nodiscard]] uint16_t sim_ballistic_elevation(
    const KingdomsBallisticBehavior& arc,
    base::geometry::Vec3f delta,
    float speed,
    const KingdomsGame& game
) noexcept;

/// Checks the arc to a point before checking the weapon's horizontal range.
///
/// @param arc gravity and lob settings
/// @param unit firing unit
/// @param point target in 16.16
/// @param weapon weapon with speed and range
/// @param game match supplying gravity
/// @return one when reachable and in range, zero otherwise
[[nodiscard]] int32_t sim_ballistic_point_in_range(
    const KingdomsBallisticBehavior& arc,
    const KingdomsUnit& unit,
    const map::CellPoint& point,
    const KingdomsWeapon& weapon,
    const KingdomsGame& game
) noexcept;

/// Checks the arc to a unit before checking target class and horizontal range.
///
/// @param arc gravity and lob settings
/// @param unit firing unit
/// @param target unit under fire
/// @param weapon weapon with speed, targeting flags and range
/// @param game match supplying gravity
/// @return one when the weapon can reach and attack the target, zero otherwise
[[nodiscard]] int32_t sim_ballistic_target_in_range(
    const KingdomsBallisticBehavior& arc,
    const KingdomsUnit& unit,
    const KingdomsUnit& target,
    const KingdomsWeapon& weapon,
    const KingdomsGame& game
) noexcept;

/// Sets the ballistic pitch and relative yaw. An unreachable target gives zero pitch.
///
/// @param arc gravity and lob settings
/// @param unit firing unit
/// @param[in,out] slot weapon and aim words
/// @param delta displacement in 16.16
/// @param env weapon table and match gravity
void sim_store_ballistic_aim(
    const KingdomsBallisticBehavior& arc,
    const KingdomsUnit& unit,
    KingdomsWeaponSlot& slot,
    const map::CellPoint& delta,
    const ShotEnv& env
);

/// Stores relative yaw and downward pitch from the displacement.
///
/// @param unit firing unit
/// @param[in,out] slot destination for the two aim words
/// @param delta displacement in 16.16
/// @quirk Pitch uses the signed high halves of height and truncated horizontal length.
void sim_store_aim_angles(
    const KingdomsUnit& unit, KingdomsWeaponSlot& slot, const map::CellPoint& delta
) noexcept;

/// Sets the first smoke tick at launch.
///
/// @param[out] shot shot whose smoke clock starts now
/// @param env match clock
void sim_stamp_shot(KingdomsShot& shot, const ShotEnv& env);

/// Starts a melee shot at the live target or the selected ground point.
///
/// @param[in,out] shot live position and smoke clock
/// @param[in,out] unit caster whose stale target may be cleared
/// @param slot low two flag bits select the caster's spell
/// @param[in,out] env live targets, map and match clock
/// @quirk If neither target is available the shot starts at the caster.
void sim_launch_melee_shot(
    KingdomsShot& shot, KingdomsUnit& unit, const KingdomsWeaponSlot& slot, Announcements& env
);

/// Starts a ballistic shot at the weapon piece with its world heading and pitch.
///
/// @param[in,out] shot shot to launch
/// @param unit firing unit
/// @param slot selected weapon and aim words
/// @param site resolved pieces and script
/// @param[in,out] env definitions, clock, veteran and picture calls
void sim_init_ballistic_velocity(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const LaunchSite& site,
    ShotEnv& env
);

/// Divides horizontal travel over the fall time, with at least one step.
///
/// @param[in,out] shot shot holding the destination in 16.16
/// @param unit firing unit
/// @param slot selected weapon
/// @param site resolved pieces and script
/// @param[in,out] env definitions, gravity, clock, veteran and picture calls
void sim_init_interpolated_shot(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const LaunchSite& site,
    ShotEnv& env
);

/// Sets the velocity and start and end ticks of a timed shot.
///
/// @param[in,out] shot shot to launch
/// @param unit firing unit
/// @param slot selected weapon and aim words
/// @param site resolved pieces, script and side
/// @param[in,out] env definitions, clock and veteran call
/// @param hooks nimbus picture call
/// @quirk The heading stays relative until the start tick.
void sim_init_timed_shot(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const LaunchSite& site,
    ShotEnv& env,
    const FlightHooks& hooks
);

/// Applies gravity before each move, stopping on a hit or outside the map.
///
/// @param arc adjustment to match gravity
/// @param[in,out] shot position, velocity, angles and pictures
/// @param[in,out] env match, map, definitions, damage and picture calls
/// @quirk The pictures and smoke still advance on the last tick.
void sim_step_ballistic_shot(
    const KingdomsBallisticBehavior& arc, KingdomsShot& shot, ShotEnv& env
);

/// Waits for launch, turns and moves until impact or expiry, then drains the effect.
///
/// @param[in,out] shot shot with its start and end ticks
/// @param[in,out] env match, map, unit window, damage and picture calls
/// @param hooks particle grid call
/// @quirk Only the launch tick clears the shot's stopped flag. Later ticks
/// drain the effect without moving a stopped shot.
void sim_step_turned_shot(KingdomsShot& shot, ShotEnv& env, const FlightHooks& hooks);

struct Announcements;

/// Turns a guided shot toward the target's SweetSpot, then advances its flight.
/// @param guide maximum turn per tick in radians
/// @param[in,out] shot active shot with a 16.16 velocity
/// @param[in,out] env match, units, weapon definitions and impact services
/// @param calls target model and script services
/// @param hooks particle grid update
void sim_step_guided_shot(
    const KingdomsGuidedBehavior& guide,
    KingdomsShot& shot,
    ShotEnv& env,
    const Announcements& calls,
    const FlightHooks& hooks
);

} // namespace oa::kingdoms::sim::combat

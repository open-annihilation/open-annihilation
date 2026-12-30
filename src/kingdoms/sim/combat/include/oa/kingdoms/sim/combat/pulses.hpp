// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/combat/flight.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"

namespace oa::kingdoms::sim::combat {

#pragma pack(push, 1)

/// Hail counts down to each event. A beam stores absolute ticks instead.
struct PulseTimes {
    uint32_t impact_or_visit{};
    uint32_t burst_or_strike{};
};

/// Horizontal variation in world units and the unperturbed 16.16 step.
struct WanderPath {
    float spread_x{};
    float spread_z{};
    int32_t base_x{};
    int32_t base_y{};
    int32_t base_z{};
    uint8_t trailing[8]{};
};

/// Schedule for the impact rings of a remote shot.
struct RingSchedule {
    uint8_t preceding[20]{};
    int32_t remaining{};
    uint32_t deadline{};
};

/// Particle ring owned by a hail shot.
struct HailEmitter {
    oa_ref32 operations{};
    uint32_t list_state{};
    oa_ref32 head{};
    uint32_t count{};
    uint32_t limit{};
};

/// Sentinel of the circular particle list.
struct HailNode {
    oa_ref32 next{};
    oa_ref32 previous{};
    uint8_t particle[48]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PulseTimes, 8);
OA_ASSERT_OFFSET(PulseTimes, impact_or_visit, 0);
OA_ASSERT_OFFSET(PulseTimes, burst_or_strike, 4);
OA_ASSERT_SIZE(WanderPath, 28);
OA_ASSERT_OFFSET(WanderPath, spread_x, 0);
OA_ASSERT_OFFSET(WanderPath, spread_z, 4);
OA_ASSERT_OFFSET(WanderPath, base_x, 8);
OA_ASSERT_OFFSET(WanderPath, base_y, 12);
OA_ASSERT_OFFSET(WanderPath, base_z, 16);
OA_ASSERT_OFFSET(WanderPath, trailing, 20);
OA_ASSERT_SIZE(RingSchedule, 28);
OA_ASSERT_OFFSET(RingSchedule, preceding, 0);
OA_ASSERT_OFFSET(RingSchedule, remaining, 20);
OA_ASSERT_OFFSET(RingSchedule, deadline, 24);
OA_ASSERT_SIZE(HailEmitter, 20);
OA_ASSERT_OFFSET(HailEmitter, operations, 0);
OA_ASSERT_OFFSET(HailEmitter, list_state, 4);
OA_ASSERT_OFFSET(HailEmitter, head, 8);
OA_ASSERT_OFFSET(HailEmitter, count, 12);
OA_ASSERT_OFFSET(HailEmitter, limit, 16);
OA_ASSERT_SIZE(HailNode, 56);
OA_ASSERT_OFFSET(HailNode, next, 0);
OA_ASSERT_OFFSET(HailNode, previous, 4);
OA_ASSERT_OFFSET(HailNode, particle, 8);

/// The match reserves at most one emitter and sentinel per shot slot.
/// A null emitter means the claim failed. Both references are match slots.
struct HailSlot {
    HailEmitter* emitter{};
    HailNode* sentinel{};
    oa_ref32 emitter_ref{};
    oa_ref32 sentinel_ref{};
    oa_ref32 operations{};
};

/// Particle and remote launch operations supplied by the match.
struct HailHooks {
    void* context{};
    /// Sets the remote shot's position, palette, smoke and launch ticks. Null ends play.
    void (*launch)(
        void*,
        const KingdomsHailBehavior&,
        KingdomsShot&,
        const KingdomsUnit&,
        const KingdomsWeaponSlot&
    ){};
    /// Appends up to count particles to the child list at a 16.16 point. Null ends play.
    void (*burst)(
        void*,
        oa_ref32 child,
        int32_t count,
        const map::CellPoint&,
        oa_ref32 art,
        int32_t explosion,
        int32_t smoke_delay
    ){};
    /// Steps the child list and removes expired particles. Its low byte is nonzero
    /// while particles remain. Null ends play.
    uint8_t (*reap)(void*, oa_ref32 child){};
    /// Draws each particle in the child list in order. Null ends play.
    void (*draw)(void*, oa_ref32 child){};
};

/// A remote shot owns one emitter for all of its concentric rings.
struct RingHooks {
    /// Match state owning the art list and the particle store.
    void* context{};
    /// Claims an empty emitter for at most limit sprites and returns its slot. Null ends play.
    oa_ref32 (*create)(void*, uint32_t limit){};
    /// Adds a ring at a 16.16 point. Duration is in ticks and speed in 16.16 per tick.
    /// The emitter owns the radius art list. Null ends play.
    void (*emit)(
        void*,
        oa_ref32 emitter,
        int32_t count,
        const map::CellPoint&,
        int32_t duration,
        int32_t speed
    ){};
    /// Advances survivors and removes expired particles. Null ends play.
    void (*step)(void*, oa_ref32 emitter){};
    /// Selects the ring drawing state and draws the emitter under the display lock. Null ends play.
    void (*draw)(void*, oa_ref32 emitter){};
    /// Projects, clips and draws a travelling spell picture. Null ends play during flight.
    void (*picture)(void*, map::CellPoint, KingdomsFeatureCursor){};
    /// Draws the area bolt before the rings. Required by conversion and freeze spells.
    void (*bolt)(void*){};
};

/// Emits the first ring and schedules any later rings.
///
/// @param remote art range and ring settings
/// @param[in,out] shot destination, emitter slot and schedule
/// @param env match clock and weapon area
/// @param hooks match particle operations
void sim_start_remote_rings(
    const KingdomsRemoteBehavior& remote,
    KingdomsShot& shot,
    const ShotEnv& env,
    const RingHooks& hooks
);

/// Emits a ring only on its scheduled tick, then advances all the particles.
///
/// @param remote art range and ring settings
/// @param[in,out] shot destination, emitter slot and schedule
/// @param env match clock and weapon area
/// @param hooks match particle operations
void sim_step_remote_rings(
    const KingdomsRemoteBehavior& remote,
    KingdomsShot& shot,
    const ShotEnv& env,
    const RingHooks& hooks
);

/// Draws a remote shot's particle rings when it has radius art.
///
/// @param remote art range of the shot
/// @param shot emitter slot
/// @param hooks match particle operations
void render_draw_remote_rings(
    const KingdomsRemoteBehavior& remote, const KingdomsShot& shot, const RingHooks& hooks
);

/// Starts a remote spell at the caster and delays it for the side's nimbus.
///
/// @param[out] shot new shot with an assigned weapon
/// @param unit caster
/// @param site side palettes and pictures
/// @param env match clock and definitions
/// @param hooks starts the caster's nimbus
void sim_launch_remote_shot(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const LaunchSite& site,
    const ShotEnv& env,
    const FlightHooks& hooks
);

/// Applies a wave's area impact only on its strike tick.
/// @param[in,out] shot active spell
/// @param[in,out] env match clock and map
void sim_pulse_wave(KingdomsShot& shot, ShotEnv& env);

/// Applies a shock at each shake interval since the rings began.
/// @param[in,out] shot active earthquake
/// @param[in,out] env match clock, spell and map
void sim_pulse_earthquake(KingdomsShot& shot, ShotEnv& env);

/// Selects the impact schedule while the rings expand.
enum class WaveImpact { strike, earthquake, convert, freeze };

struct BeamHooks;

/// Moves a wave to its target and follows its rings until expiry.
/// @param remote timings and art for the wave
/// @param[in,out] shot active spell
/// @param[in,out] env match clock, caster and map
/// @param hooks particle operations
/// @param schedule impact and target selection for this spell
/// @param area map walk and target store for conversion and freeze
void sim_step_wave(
    const KingdomsRemoteBehavior& remote,
    KingdomsShot& shot,
    ShotEnv& env,
    const RingHooks& hooks,
    WaveImpact schedule = WaveImpact::strike,
    const BeamHooks* area = nullptr
);

/// Draws the travelling picture or the rings once the caster has finished summoning.
/// @param remote ring art
/// @param shot active spell
/// @param env match clock
/// @param hooks particle operations
/// @param schedule selects the spells that also draw a bolt
void render_draw_wave(
    const KingdomsRemoteBehavior& remote,
    const KingdomsShot& shot,
    const ShotEnv& env,
    const RingHooks& hooks,
    WaveImpact schedule = WaveImpact::strike
);

/// Map walk and scratch space for one beam.
struct BeamHooks {
    void* context{};
    /// Visits units and their chains in the 16.16 radius, in map order. Null ends play.
    void (*visit)(
        void*,
        const map::CellPoint&,
        int32_t radius,
        void (*accept)(void*, const KingdomsUnit&),
        void*
    ){};
    /// One entry per possible unit, up to core::battle::foreign_unit_limit.
    std::span<const KingdomsUnit*> storage{};
};

/// Starts a remote hail shot and initialises its empty particle ring.
///
/// @param hail duration in ticks
/// @param[in,out] shot destination and new live position
/// @param unit firing unit
/// @param slot selected weapon
/// @param[in,out] child reserved emitter and sentinel
/// @param game match clock
/// @param hooks remote launch call
void sim_attach_hail_emitter(
    const KingdomsHailBehavior& hail,
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    HailSlot child,
    const KingdomsGame& game,
    const HailHooks& hooks
);

/// Dispatches the hail shot's simulation step.
///
/// @param hail particle rate per second
/// @param[in,out] shot active hail shot
/// @param[in,out] env match clock, draws and impact calls
/// @param hooks particle calls
void sim_forward_hail_slot_34(
    const KingdomsHailBehavior& hail, KingdomsShot& shot, ShotEnv& env, const HailHooks& hooks
);

/// Dispatches the hail shot's picture step.
///
/// @param shot shot with an attached emitter
/// @param hooks particle calls
void sim_forward_hail_slot_38(const KingdomsShot& shot, const HailHooks& hooks);

/// Emits hail, reaps expired particles and applies any due area impact.
///
/// @param hail particle rate per second
/// @param[in,out] shot countdowns and burst centre
/// @param[in,out] env match clock, draws and impact calls
/// @param hooks particle calls
/// @quirk An impact can still fall on the tick the last particle disappears.
void sim_pulse_area_shot(
    const KingdomsHailBehavior& hail, KingdomsShot& shot, ShotEnv& env, const HailHooks& hooks
);

/// Draws the hail shot's attached particle list.
///
/// @param shot shot with an attached emitter
/// @param hooks particle calls
void sim_step_hail_child(const KingdomsShot& shot, const HailHooks& hooks);

/// Applies the conversion roll on the strike tick and renews the beam target.
///
/// @param[in,out] shot strike and visit ticks, selected index or fallback point
/// @param[in,out] env match, owners, draws and impact calls
/// @param hooks map visit and unit storage
void sim_pulse_convert_beam(KingdomsShot& shot, ShotEnv& env, const BeamHooks& hooks);

/// Applies the freeze roll on the strike tick and renews the beam target.
///
/// @param[in,out] shot strike and visit ticks, selected index or fallback point
/// @param[in,out] env match, owners, draws and impact calls
/// @param hooks map visit and unit storage
void sim_pulse_kind15_beam(KingdomsShot& shot, ShotEnv& env, const BeamHooks& hooks);

/// Starts the looping picture, sets both deadlines and varies the first step.
///
/// @param wander flight duration and variation interval in ticks
/// @param[in,out] shot picture, clock, random state and velocity
/// @param[in,out] env match clock and picture calls
void sim_arm_shot_effect(const KingdomsWanderingBehavior& wander, KingdomsShot& shot, ShotEnv& env);

/// Places a wandering shot on the ground ahead of the firing unit.
///
/// @param wander maximum variation in world units
/// @param[in,out] shot destination, base velocity and starting tick
/// @param unit firing unit
/// @param slot two aim words that seed the shot
/// @param site sides in load order
/// @param env terrain, definitions and clock
/// @param hooks nimbus picture call
/// @quirk Only the X direction rounds to single precision before scaling.
void sim_launch_ground_shot(
    const KingdomsWanderingBehavior& wander,
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const LaunchSite& site,
    const ShotEnv& env,
    const FlightHooks& hooks
);

/// Advances the start, flight and ending pictures of a wandering shot.
///
/// @param wander picture sequences and variation interval in ticks
/// @param[in,out] shot position, velocity, deadlines and picture
/// @param[in,out] env match, owner, weapon, picture and impact calls
/// @quirk Motion continues during the ending picture without further hits.
void sim_step_phased_shot(
    const KingdomsWanderingBehavior& wander, KingdomsShot& shot, ShotEnv& env
);

} // namespace oa::kingdoms::sim::combat

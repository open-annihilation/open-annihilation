// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/sim/projectiles_shared/burst.hpp"
#include "oa/sim/projectiles_shared/shot_pool.hpp"
#include "shot_records.hpp"

#include <iterator>

namespace oa::kingdoms::sim::combat {
namespace {
namespace math = oa::base::game_math;
namespace shared = oa::sim::projectiles_shared;
using data::defs_units::BehaviorKind;
using data::defs_units::LoadedWeapon;

constexpr int32_t burst_priority = 4;

/// Requires the match to supply a record or operation when reached.
template <typename T>
T need(T value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// Dispatches the simulation step using the behavior that owns this weapon.
void advance(
    KingdomsShot& shot, ShotEnv& env, const LoadedWeapon& loaded, const ShotWalkHooks& hooks
) {
    const auto& assets = loaded.assets;
    using enum BehaviorKind;
    switch (assets.kind) {
    case melee:
        return sim_strike_and_release(shot, env);
    case ballistic:
    case dropped:
        return sim_step_ballistic_shot(assets.ballistic, shot, env);
    case lightning:
        return sim_step_owned_shot(shot, env, hooks.flight);
    case fire:
    case bluefire:
    case dieselflame:
        return sim_step_wobble_shot(shot, env, hooks);
    case line_mind:
        return sim_step_convert_shot(shot, env);
    case line_stone:
        return sim_step_kind14_shot(shot, env);
    case line_frozen:
        return sim_step_kind15_shot(shot, env);
    case line_other:
        return sim_step_turned_shot(shot, env, hooks.flight);
    case hail:
        return sim_forward_hail_slot_34(assets.hail, shot, env, hooks.hail);
    case wandering:
        return sim_step_phased_shot(assets.wandering, shot, env);
    case guided:
        return need(hooks.guided, "guided shot")(hooks.context, assets.guided, shot, env);
    case remote_mind:
    case remote_frozen:
    case remote_other:
    case earthquake:
        return need(hooks.remote, "remote effect")(hooks.context, loaded, shot, env);
    case unset:
        break;
    }
    not_implemented("weapon behavior");
}

/// Refreshes the firing position. The piece number uses the whole unsigned word.
void locate(KingdomsShot& shot, const ShotEnv& env, const ShotWalkHooks& hooks) {
    const auto& owner = *need(unit_from(env.units, shot.owner), "shot owner");
    uint32_t slot = 0;
    while (slot < std::size(owner.weapons) && owner.weapons[slot].weapon != shot.weapon)
        ++slot;
    const auto piece = static_cast<uint16_t>(shot.script_arg);
    const auto pieces = need(hooks.pieces, "weapon pieces")(hooks.context, owner, slot, piece);
    const auto point = script::calls::query_weapon_world(owner, pieces, slot, piece, hooks.scripts);
    shot.live_x = point.x;
    shot.live_y = point.y;
    shot.live_z = point.z;
}

/// One launcher of the match, as the shared burst reads it.
struct Launcher {
    using Shot = KingdomsShot;

    KingdomsShot& shot;
    const KingdomsWeapon& weapon;
    ShotEnv& env;
    const ShotWalkHooks& hooks;

    shared::BurstClock clock() const { return {shot.burst_left, shot.tick}; }

    void set_clock(shared::BurstClock clock) {
        shot.burst_left = clock.left;
        shot.tick = clock.tick;
    }

    shared::Aim aim() const {
        return {
            shot.step_numer,
            shot.step_divisor_src,
            static_cast<uint16_t>(shot.spray_base),
            static_cast<uint16_t>(shot.spray_heading)
        };
    }

    void find_muzzle() { locate(shot, env, hooks); }

    KingdomsShot* claim() { return sim_claim_shot(*env.pool); }

    void copy(KingdomsShot& round, uint32_t now) {
        round = shot;
        round.burst_left = 0;
        round.tick = now;
    }

    void sound() {
        if (weapon.flags & OA_KINGDOMS_WEAPON_SOUND_TRIGGER)
            need(hooks.sound, "audio_play_positional")(
                hooks.context,
                weapon.sound_start,
                burst_priority,
                {shot.live_x, shot.live_y, shot.live_z}
            );
    }

    uint32_t random(uint32_t bound) {
        return math::random_bounded(*need(env.draw_state, "draw_state"), bound);
    }

    void turn(int32_t x, int32_t z) {
        shot.step_component_a = x;
        shot.step_component_b = z;
    }

    void launched(KingdomsShot& round, uint32_t expiry) { round.next_tick = expiry; }

    void retire() { need(env.calls.release_shot, "release_shot")(env.calls.context, shot); }
};

/// The pool with the match's own way to end a shot.
struct MatchShots : ShotRecords {
    ShotEnv& env;

    void retire(KingdomsShot& shot) const {
        need(env.calls.release_shot, "release_shot")(env.calls.context, shot);
    }

    void compact() const { sim_compact_shots(env); }
};

} // namespace

void sim_step_shot_records(
    ShotEnv& env, std::span<const LoadedWeapon> weapons, const ShotWalkHooks& hooks
) {
    MatchShots pool{{need(env.pool, "shot_pool")}, env};
    shared::walk_shots(pool, shared::Walk::live, [&](KingdomsShot& shot) {
        const oa_ref32 ref = shot.weapon;
        const auto& weapon = *need(weapon_from(env.weapons, ref), "shot weapon");
        if (!shot.burst_left) {
            if (ref > weapons.size())
                not_implemented("weapon behavior");
            advance(shot, env, weapons[ref - 1], hooks);
            return;
        }
        Launcher launcher{shot, weapon, env, hooks};
        const shared::BurstWeapon burst{
            weapon.burst_rate,
            weapon.weapon_timer,
            weapon.random_decay,
            weapon.spray_angle,
            static_cast<int32_t>(
                weapon.velocity_step * static_cast<uint32_t>(weapon.velocity_divisor)
            )
        };
        shared::step_burst(launcher, burst, need(env.game, "game")->sim_tick);
    });
    pool.compact();
}

void sim_retire_owned_shots(ShotEnv& env, oa_ref32 owner, int32_t all) {
    MatchShots pool{{need(env.pool, "shot_pool")}, env};
    shared::cancel_shots(pool, shared::Compaction::at_end, [&](const KingdomsShot& shot) {
        return shot.owner == owner && (all || shot.burst_left);
    });
}

} // namespace oa::kingdoms::sim::combat

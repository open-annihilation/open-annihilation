// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/data/defs_units.hpp"

#include <iterator>

namespace oa::kingdoms::sim::combat {
namespace {
namespace math = oa::base::game_math;
using data::defs_units::BehaviorKind;
using data::defs_units::LoadedWeapon;

constexpr uint16_t quick_burst = 4;
constexpr int32_t burst_priority = 4;
constexpr uint32_t cell_width = 0x100000;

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
    case dieselflame: {
        const auto& owner = *need(unit_from(env.units, shot.owner), "shot owner");
        constexpr uint32_t slot_shift = 2;
        constexpr uint32_t slot_mask = 3;
        constexpr int32_t current_piece = -1;
        const auto pieces = need(hooks.pieces, "weapon pieces")(
            hooks.context, owner, (shot.flags >> slot_shift) & slot_mask, current_piece
        );
        return sim_step_wobble_shot(shot, env, pieces, hooks.scripts, hooks.trails);
    }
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

/// Draws a displacement around half the range, with unsigned wrap at zero.
uint32_t spread(ShotEnv& env, uint16_t range) {
    return math::random_bounded(*need(env.draw_state, "draw_state"), range) - range / 2u;
}

/// Copies the round before changing the source's direction for its next launch.
void launch(
    KingdomsShot& shot,
    KingdomsShot& round,
    const KingdomsWeapon& weapon,
    ShotEnv& env,
    const ShotWalkHooks& hooks
) {
    round = shot;
    round.burst_left = 0;
    round.tick = env.game->sim_tick;
    if (weapon.flags & OA_KINGDOMS_WEAPON_SOUND_TRIGGER)
        need(hooks.sound, "audio_play_positional")(
            hooks.context,
            weapon.sound_start,
            burst_priority,
            {shot.live_x, shot.live_y, shot.live_z}
        );
    const uint32_t lifetime = weapon.weapon_timer
                                  ? weapon.weapon_timer
                                  : (shot.step_numer + cell_width) / shot.step_divisor_src;
    round.next_tick = env.game->sim_tick + lifetime;
    if (weapon.random_decay)
        round.next_tick += spread(env, weapon.random_decay);
    if (weapon.spray_angle) {
        const auto heading = static_cast<uint16_t>(
            static_cast<uint32_t>(shot.spray_base) + spread(env, weapon.spray_angle)
        );
        const auto speed = static_cast<int32_t>(
            weapon.velocity_step * static_cast<uint32_t>(weapon.velocity_divisor)
        );
        const auto horizontal =
            math::cosine_scaled(static_cast<uint16_t>(shot.spray_heading), speed);
        shot.step_component_a = static_cast<int32_t>(
            0u - static_cast<uint32_t>(math::sine_scaled(heading, horizontal))
        );
        shot.step_component_b = static_cast<int32_t>(
            0u - static_cast<uint32_t>(math::cosine_scaled(heading, horizontal))
        );
    }
}
} // namespace

void sim_step_shot_records(
    ShotEnv& env, std::span<const LoadedWeapon> weapons, const ShotWalkHooks& hooks
) {
    auto& pool = *need(env.pool, "shot_pool");
    for (int32_t i = 0; i < pool.count; ++i) {
        auto& shot = pool.shots[i];
        const oa_ref32 ref = shot.weapon;
        const auto& weapon = *need(weapon_from(env.weapons, ref), "shot weapon");
        if (!shot.burst_left) {
            if (ref > weapons.size())
                not_implemented("weapon behavior");
            advance(shot, env, weapons[ref - 1], hooks);
            continue;
        }
        if (shot.tick + weapon.burst_rate > need(env.game, "game")->sim_tick)
            continue;
        if (weapon.burst_rate > quick_burst || shot.burst_left % 2)
            locate(shot, env, hooks);
        --shot.burst_left;
        shot.tick += weapon.burst_rate;
        if (auto* round = sim_claim_shot(pool))
            launch(shot, *round, weapon, env, hooks);
        if (!shot.burst_left)
            need(env.calls.release_shot, "release_shot")(env.calls.context, shot);
    }
    sim_compact_shots(env);
}

void sim_retire_owned_shots(ShotEnv& env, oa_ref32 owner, int32_t all) {
    auto& pool = *need(env.pool, "shot_pool");
    for (int32_t i = 0; i < pool.count; ++i) {
        auto& shot = pool.shots[i];
        if (shot.owner == owner && (all || shot.burst_left))
            need(env.calls.release_shot, "release_shot")(env.calls.context, shot);
    }
    sim_compact_shots(env);
}

} // namespace oa::kingdoms::sim::combat

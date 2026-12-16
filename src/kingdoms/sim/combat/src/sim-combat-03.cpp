// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Commands on the hovered unit, flying pieces and shots with lingering effects.
#include "oa/kingdoms/sim/combat.hpp"

#include "oa/base/rand15.hpp"

#include <algorithm>
#include <bit>
#include <cstring>

namespace oa::kingdoms::sim::combat {

namespace {

constexpr uint32_t owner_flagged = 0x1000u;
constexpr uint8_t no_credit = 10;
constexpr uint32_t fraction_bits = 16;
constexpr uint32_t slot_shift = 2;
constexpr uint32_t slot_mask = 3;
constexpr int32_t query_piece = -1;
constexpr int32_t contact = 2;
constexpr int32_t spread_divisor = 20;
constexpr int32_t draw_range = 32768;
constexpr uint32_t particles_per_tick = 1;

/// Names a missing match operation at the point where it is needed.
template <typename T>
T required(T value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// Tests whether a unit is alive and has not been flagged.
bool active_owner(const KingdomsUnit& unit) {
    return (unit.flags & (OA_KINGDOMS_UNIT_ALIVE | owner_flagged)) == OA_KINGDOMS_UNIT_ALIVE;
}

/// Returns the definition currently bound to this shot.
const KingdomsWeapon& weapon_for(const KingdomsShot& shot, const ShotEnv& env) {
    if (!shot.weapon || shot.weapon >= static_cast<oa_ref32>(env.weapons.count))
        not_implemented("shot weapon");
    return env.weapons.items[shot.weapon];
}

/// Advances a full tick unless a substep makes contact. Off-map probes continue.
bool advance(KingdomsShot& shot, ShotEnv& env) {
    for (uint32_t n = 0; n < static_cast<uint32_t>(weapon_for(shot, env).velocity_divisor); ++n) {
        shot.live_x = static_cast<int32_t>(uint32_t(shot.live_x) + uint32_t(shot.step_component_a));
        shot.live_y = static_cast<int32_t>(uint32_t(shot.live_y) + uint32_t(shot.step_y));
        shot.live_z = static_cast<int32_t>(uint32_t(shot.live_z) + uint32_t(shot.step_component_b));
        if (sim_probe_shot_cell(shot, env) == contact)
            return true;
    }
    return false;
}

/// Saves the predicted contact but restores only the three live coordinates.
/// The last probe's other effects, including any bounce, stand.
void predict(KingdomsShot& shot, ShotEnv& env) {
    const map::CellPoint start{shot.live_x, shot.live_y, shot.live_z};
    const auto& weapon = weapon_for(shot, env);
    const uint32_t speed = uint32_t(weapon.velocity_divisor) * uint32_t(weapon.velocity_step);
    if (!speed)
        not_implemented("flame speed");
    const uint32_t range = (uint32_t(weapon.range) << fraction_bits) / speed;
    uint32_t left = range;
    while (left-- != 0) {
        if (advance(shot, env))
            break;
    }
    const FlameImpact impact{0, {shot.live_x, shot.live_y, shot.live_z}};
    std::memcpy(shot.block_after_cleared, &impact, sizeof impact);
    shot.live_x = start.x;
    shot.live_y = start.y;
    shot.live_z = start.z;
    const int32_t ticks = std::max(1, static_cast<int32_t>(range - left));
    std::memcpy(shot.block_after_objects, &ticks, sizeof ticks);
}

/// Resolves the first contact without releasing the trail.
void strike(KingdomsShot& shot, ShotEnv& env) {
    auto* hit = unit_from(env.units, shot.hit_unit);
    const KingdomsUnitDef* definition = nullptr;
    if (hit && hit->def && hit->def < static_cast<oa_ref32>(env.definitions.count))
        definition = &env.definitions.items[hit->def];
    const auto* seat = shot.owner_byte < OA_KINGDOMS_PLAYER_RECORD_COUNT
                           ? &env.game->players[shot.owner_byte]
                           : nullptr;
    map::ImpactHooks hooks{env.effects};
    hooks.context = &env;
    hooks.scatter = [](void* context, KingdomsShot& source, KingdomsUnit& victim, float scale) {
        return sim_scatter_weapon_damage(source, victim, scale, *static_cast<ShotEnv*>(context));
    };
    hooks.mark = [](void* context, oa_ref32, KingdomsShot& source, int32_t second, int32_t third) {
        sim_mark_weapon_bits(source, second, third, *static_cast<ShotEnv*>(context));
    };
    map::sim_resolve_area_impact(
        *env.game,
        env.plots,
        shot,
        weapon_for(shot, env),
        hit,
        definition,
        seat,
        static_cast<int32_t>(env.mission_water),
        0,
        1,
        nullptr,
        hooks
    );
}

/// Varies a velocity by a twentieth on either side. The doubled component
/// wraps before division, and both signed divisions truncate toward zero.
int32_t wobble(int32_t goal, int32_t origin, int32_t ticks, uint32_t* state) {
    const int32_t distance = static_cast<int32_t>(uint32_t(goal) - uint32_t(origin));
    const int32_t velocity = distance / ticks;
    const int32_t width = static_cast<int32_t>(uint32_t(velocity) * 2u) / spread_divisor;
    const int64_t draw = oa::base::rand15::rand15_step(state);
    const auto offset = static_cast<int32_t>((draw * width) / draw_range);
    return static_cast<int32_t>(
        uint32_t(velocity) + uint32_t(offset) - uint32_t(velocity / spread_divisor)
    );
}

} // namespace

void sim_flag_queried_unit(const HoverHooks& hooks) {
    if (!required(hooks.enabled, "console_test_two_flags")(hooks.context))
        return;
    auto* unit = required(hooks.hover, "hover_unit")(hooks.context);
    if (unit && active_owner(*unit)) {
        unit->credit_seat = no_credit;
        unit->credit_unit = 0;
        unit->flags |= owner_flagged;
    }
}

uint32_t
sim_weapon_slot_ready(const KingdomsUnit& unit, const KingdomsUnitDef& definition) noexcept {
    return (definition.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0 &&
           (unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) != OA_KINGDOMS_UNIT_WEAPON_SELECT;
}

uint32_t sim_selected_spell(const KingdomsUnit& unit, const KingdomsUnitDef& definition) noexcept {
    if (sim_weapon_slot_ready(unit, definition))
        return unit.flags >> std::countr_zero(OA_KINGDOMS_UNIT_WEAPON_SELECT);
    for (uint32_t i = 0; i < 2; ++i) {
        if (const auto spell = unit.weapons[i].weapon)
            return (spell & ~0xffu) | i;
    }
    return unit.weapons[2].weapon ? 2u : 0u;
}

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
) noexcept {
    script::calls::launch_flying_piece(
        store, request, unit, definition, machine, pieces, blood, links, scripts, hooks
    );
}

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
) {
    sim_init_timed_shot(shot, unit, slot, site, env, flight);
    if (!behavior.hardware_effect[0])
        return;
    for (int32_t i = 0; i < effects.count; ++i) {
        const auto& effect = effects.effects[i];
        if (std::strcmp(behavior.hardware_effect, effect.name) != 0)
            continue;
        shot.effect = destination ? required(hooks.copy_effect, "render_copy_effect")(
                                        hooks.context, *destination, effect.fields
                                    )
                                  : 0;
        return;
    }
}

void sim_step_owned_shot(KingdomsShot& shot, ShotEnv& env, const FlightHooks& flight) {
    if (!active_owner(*required(unit_from(env.units, shot.owner), "shot owner"))) {
        required(env.calls.release_shot, "release_shot")(env.calls.context, shot);
        return;
    }
    sim_step_turned_shot(shot, env, flight);
}

void sim_step_wobble_shot(KingdomsShot& shot, ShotEnv& env, const ShotWalkHooks& walk) {
    const auto& hooks = walk.trails;
    auto& owner = *required(unit_from(env.units, shot.owner), "shot owner");
    if (!active_owner(owner)) {
        if (shot.object_a && !required(hooks.step, "step_emitter")(hooks.context, shot.object_a))
            required(env.calls.release_shot, "release_shot")(env.calls.context, shot);
        return;
    }
    const auto& game = *required(env.game, "game");
    if (game.sim_tick < shot.ready_tick)
        return;
    const oa_ref32 art = weapon_for(shot, env).weapon_art;
    if (game.sim_tick == shot.ready_tick) {
        if (art)
            required(env.calls.start_art, "start_art")(
                env.calls.context, shot.weapon_art_state, art, 0
            );
        predict(shot, env);
        return;
    }
    if (art)
        required(env.calls.step_art, "step_art")(env.calls.context, shot.weapon_art_state);
    sim_pulse_weapon_effect(shot, env);
    if (game.sim_tick >= shot.next_tick) {
        if (!required(hooks.step, "step_emitter")(hooks.context, shot.object_a))
            required(env.calls.release_shot, "release_shot")(env.calls.context, shot);
        return;
    }
    const auto slot = (shot.flags >> slot_shift) & slot_mask;
    // A flame can outlive the model that launched it. Only emission needs the piece.
    const auto pieces =
        required(walk.pieces, "weapon pieces")(walk.context, owner, slot, query_piece);
    const auto origin =
        script::calls::query_weapon_world(owner, pieces, slot, query_piece, walk.scripts);
    std::memcpy(shot.block_after_live, &origin, sizeof origin);
    FlameImpact impact{};
    std::memcpy(&impact, shot.block_after_cleared, sizeof impact);
    if (!impact.stopped && advance(shot, env)) {
        strike(shot, env);
        impact.stopped = 1;
        std::memcpy(shot.block_after_cleared, &impact, sizeof impact);
    }
    int32_t ticks{};
    std::memcpy(&ticks, shot.block_after_objects, sizeof ticks);
    if (ticks <= 0)
        not_implemented("flame lifetime");
    auto* state = required(env.random_state, "random_state");
    const map::CellPoint velocity{
        wobble(impact.goal.x, origin.x, ticks, state),
        wobble(impact.goal.y, origin.y, ticks, state),
        wobble(impact.goal.z, origin.z, ticks, state)
    };
    required(hooks.step, "step_emitter")(hooks.context, shot.object_a);
    required(hooks.emit, "render_splice_particle_records")(
        hooks.context, shot.object_a, particles_per_tick, origin, velocity, ticks
    );
}

void sim_detonate_unit(
    const KingdomsUnit& unit, const KingdomsUnitDef& definition, int32_t self_destruct, ShotEnv& env
) {
    const auto weapon = self_destruct ? definition.self_destruct_as : definition.explode_as;
    if (!weapon)
        return;
    KingdomsShot shot{};
    shot.weapon = weapon;
    shot.owner_byte = unit.seat_byte;
    shot.live_x = unit.pos_x;
    shot.live_y = unit.pos_y;
    shot.live_z = unit.pos_z;
    const map::CellPoint origin{unit.pos_x, unit.pos_y, unit.pos_z};
    std::memcpy(shot.block_after_live, &origin, sizeof origin);
    strike(shot, env);
}

} // namespace oa::kingdoms::sim::combat

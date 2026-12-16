// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/rand15.hpp"

#include <cmath>
#include <cstring>
#include <limits>

namespace oa::kingdoms::sim::combat {
namespace {
namespace math = oa::base::game_math;
namespace battle = oa::kingdoms::sim::core::battle;

constexpr uint32_t hail_delay = 20;
constexpr uint32_t particle_limit = 30;
constexpr int32_t ticks_per_second = 30;
constexpr uint32_t visit_interval = 5;
constexpr uint32_t point_target = 0x7fffffff;
constexpr uint32_t disabled = 0x1000;
constexpr int fractional_bits = 16;
constexpr int32_t fixed_unit = 65536;
constexpr double launch_distance = 32.0;
constexpr int32_t no_trail = -1;

/// Requires a match operation or record on the path that uses it.
template <class T>
T require(T value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// Reads one complete packed part of the shot by value.
template <class T, size_t N>
T read_part(const uint8_t (&bytes)[N]) noexcept {
    static_assert(sizeof(T) == N);
    T part{};
    std::memcpy(&part, bytes, N);
    return part;
}

/// Replaces one complete packed part of the shot.
template <class T, size_t N>
void store_part(uint8_t (&bytes)[N], T part) noexcept {
    static_assert(sizeof(T) == N);
    std::memcpy(bytes, &part, N);
}

/// Adds a fixed-point displacement with 32-bit wraparound.
int32_t add(int32_t origin, int32_t step) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(origin) + static_cast<uint32_t>(step));
}

/// Reads the current match tick.
uint32_t now(const ShotEnv& env) {
    return require(env.game, "game")->sim_tick;
}

/// Resolves the shot's nonzero weapon reference.
const KingdomsWeapon& weapon_of(const KingdomsShot& shot, const ShotEnv& env) {
    if (!shot.weapon || shot.weapon >= static_cast<uint32_t>(env.weapons.count))
        not_implemented("weapon");
    return require(env.weapons.items, "weapons")[shot.weapon];
}

/// Tests whether the shot can stay attached to its owner.
bool active(const KingdomsUnit* unit) noexcept {
    return unit && (unit->flags & (OA_KINGDOMS_UNIT_ALIVE | disabled)) == OA_KINGDOMS_UNIT_ALIVE;
}

/// Drops the shot and its attached effects.
void release(KingdomsShot& shot, ShotEnv& env) {
    require(env.calls.release_shot, "release_shot")(env.calls.context, shot);
}

/// Applies an area hit without releasing the shot. Only waves spawn the explosion.
void impact(KingdomsShot& shot, ShotEnv& env, map::ImpactScore score, bool spawn = false) {
    map::ImpactHooks hooks{env.effects};
    hooks.context = &env;
    hooks.scatter = [](void* context, KingdomsShot& hit, KingdomsUnit& unit, float scale) {
        return sim_scatter_weapon_damage(hit, unit, scale, *static_cast<ShotEnv*>(context));
    };
    hooks.mark = [](void* context, oa_ref32, KingdomsShot& hit, int32_t second, int32_t third) {
        sim_mark_weapon_bits(hit, second, third, *static_cast<ShotEnv*>(context));
    };
    map::sim_resolve_area_impact(
        *require(env.game, "game"),
        env.plots,
        shot,
        weapon_of(shot, env),
        nullptr,
        nullptr,
        nullptr,
        static_cast<int32_t>(env.mission_water),
        0,
        spawn,
        score,
        hooks
    );
}

/// Draws an index from the match stream, scaling before division.
int32_t draw(ShotEnv& env, int32_t count) {
    const int32_t sample = base::rand15::rand15_step(require(env.random_state, "random_state"));
    return static_cast<int32_t>(int64_t{sample} * count / (base::rand15::kRand15Max + 1));
}

/// Draws the angle first, then a whole-world-unit distance within half the area.
map::CellPoint random_point(map::CellPoint centre, const KingdomsWeapon& weapon, ShotEnv& env) {
    // A 15-bit draw covers a turn in even angle words.
    const auto angle = static_cast<uint16_t>(
        2 * base::rand15::rand15_step(require(env.random_state, "random_state"))
    );
    const int32_t radius = draw(env, weapon.area_of_effect / 2) * fixed_unit;
    centre.x = add(centre.x, -math::sine_scaled(angle, radius));
    centre.z = add(centre.z, -math::cosine_scaled(angle, radius));
    return centre;
}

/// Counts ticks between consecutive bursts or impacts, truncating toward zero.
uint32_t period(const KingdomsHailBehavior& hail) {
    return static_cast<uint32_t>(
        ticks_per_second / require(hail.particles_per_second, "particles_per_second")
    );
}

/// Carries one visit's list and seat filter.
struct BeamVisit {
    battle::ForeignUnitList units{};
    const KingdomsGame* game{};
};

/// Filters the map walk in visit order before selecting a target index.
void collect(void* context, const KingdomsUnit& unit) {
    auto& visit = *static_cast<BeamVisit*>(context);
    battle::sim_push_unit_if_foreign(visit.units, *visit.game, unit);
}

/// Checks the strike tick independently of the five-tick target cycle.
void pulse_beam(KingdomsShot& shot, ShotEnv& env, const BeamHooks& hooks, map::ImpactScore score) {
    if (!active(unit_from(env.units, shot.owner))) {
        release(shot, env);
        return;
    }
    if (read_part<PulseTimes>(shot.block_after_tick).burst_or_strike == now(env))
        impact(shot, env, score);
    auto times = read_part<PulseTimes>(shot.block_after_tick);
    if (times.impact_or_visit > now(env))
        return;
    times.impact_or_visit += visit_interval;
    store_part(shot.block_after_tick, times);
    const auto& weapon = weapon_of(shot, env);
    const auto& owner = *require(unit_from(env.units, shot.owner), "beam owner");
    const map::CellPoint centre{owner.pos_x, owner.pos_y, owner.pos_z};
    BeamVisit visit{{hooks.storage}, env.game};
    require(hooks.visit, "visit_area")(
        hooks.context, centre, (weapon.area_of_effect / 2) * fixed_unit, collect, &visit
    );
    if (visit.units.count) {
        store_part(shot.block_after_objects, draw(env, visit.units.count));
    } else {
        const auto point = random_point(centre, weapon, env);
        store_part(shot.block_after_objects, point_target);
        store_part(shot.block_after_live, point);
    }
}

/// Starts a shot picture at frame zero.
void start(KingdomsShot& shot, ShotEnv& env, oa_ref32 sequence) {
    require(env.calls.start_art, "start_art")(
        env.calls.context, shot.weapon_art_state, sequence, 0
    );
}

/// Applies a centred draw to a base component, truncating after conversion to 16.16.
int32_t vary(int32_t base, float spread, uint32_t& seed) noexcept {
    const auto sample = battle::sim_park_miller_next(seed, spread + spread);
    return add(base, math::truncate_low32((math::to_double(sample) - spread) * fixed_unit));
}

/// Draws X then Z, leaving vertical velocity untouched during flight.
void vary_step(KingdomsShot& shot, bool initial) noexcept {
    const auto path = read_part<WanderPath>(shot.block_after_wander_seed);
    uint32_t seed = shot.wander_seed;
    shot.step_component_a = vary(path.base_x, path.spread_x, seed);
    if (initial)
        shot.step_y = path.base_y;
    shot.step_component_b = vary(path.base_z, path.spread_z, seed);
    shot.wander_seed = seed;
}

/// Advances once per velocity subdivision without probing for a collision.
void move(KingdomsShot& shot, const ShotEnv& env) {
    const auto steps = static_cast<uint32_t>(weapon_of(shot, env).velocity_divisor);
    for (uint32_t i = 0; i < steps; ++i) {
        shot.live_x = add(shot.live_x, shot.step_component_a);
        shot.live_y = add(shot.live_y, shot.step_y);
        shot.live_z = add(shot.live_z, shot.step_component_b);
    }
}

/// Finds the firing side's palette and pictures.
const LaunchSide&
launch_side(const KingdomsUnit& unit, const LaunchSite& site, const ShotEnv& env) {
    if (!unit.def || unit.def >= static_cast<uint32_t>(env.definitions.count))
        not_implemented("unit_def");
    const auto side = require(env.definitions.items, "definitions")[unit.def].side;
    if (!side || side > site.sides.size())
        not_implemented("side");
    return site.sides[side - 1];
}

/// The first active tick follows the cast and any nimbus animation.
void summon(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeapon& weapon,
    const LaunchSite& site,
    const ShotEnv& env,
    const FlightHooks& hooks
) {
    shot.ready_tick = now(env) + 1;
    if (weapon.flags & OA_KINGDOMS_WEAPON_NIMBUS) {
        if (const auto art = require(launch_side(unit, site, env).side, "side")->nimbus) {
            shot.ready_tick += static_cast<uint32_t>(weapon.nimbus_time);
            require(hooks.start_nimbus, "start_nimbus")(hooks.context, unit.script_machine, art, 0);
        }
    }
}

/// The radius list is a byte range of art references.
bool has_ring_art(const KingdomsRemoteBehavior& remote) noexcept {
    return remote.radius_begin && remote.radius_end - remote.radius_begin >= sizeof(oa_ref32);
}

/// The radius is half the whole area, rounded down. Convert the duration to signed
/// 16.16 before dividing in double precision and truncating the result toward zero.
void emit_ring(
    const KingdomsRemoteBehavior& remote,
    const KingdomsShot& shot,
    const ShotEnv& env,
    const RingHooks& hooks,
    oa_ref32 emitter
) {
    const double radius = weapon_of(shot, env).area_of_effect / 2;
    const auto duration =
        static_cast<int32_t>(static_cast<uint32_t>(remote.ring_duration) << fractional_bits);
    const double ticks = static_cast<double>(duration) / fixed_unit;
    const auto speed = ticks == 0.0 ? 0 : math::truncate_low32((radius / ticks) * fixed_unit);
    require(hooks.emit, "ring burst")(
        hooks.context,
        emitter,
        remote.sprite_count,
        {shot.pos_a, shot.pos_b, shot.pos_c},
        remote.ring_duration,
        speed
    );
}

} // namespace

void sim_start_remote_rings(
    const KingdomsRemoteBehavior& remote,
    KingdomsShot& shot,
    const ShotEnv& env,
    const RingHooks& hooks
) {
    if (!has_ring_art(remote))
        return;
    auto schedule = read_part<RingSchedule>(shot.block_after_wander_seed);
    schedule.deadline = now(env) + static_cast<uint32_t>(remote.ring_delay);
    schedule.remaining = add(remote.ring_count, -1);
    store_part(shot.block_after_wander_seed, schedule);
    const auto limit =
        static_cast<uint32_t>(remote.sprite_count) * static_cast<uint32_t>(remote.ring_count);
    const auto emitter = require(hooks.create, "ring emitter")(hooks.context, limit);
    emit_ring(remote, shot, env, hooks, emitter);
    shot.object_c = emitter;
}

void sim_step_remote_rings(
    const KingdomsRemoteBehavior& remote,
    KingdomsShot& shot,
    const ShotEnv& env,
    const RingHooks& hooks
) {
    if (!has_ring_art(remote))
        return;
    const auto emitter = shot.object_c;
    auto schedule = read_part<RingSchedule>(shot.block_after_wander_seed);
    if (now(env) == schedule.deadline && schedule.remaining > 0) {
        --schedule.remaining;
        schedule.deadline = now(env) + static_cast<uint32_t>(remote.ring_delay);
        store_part(shot.block_after_wander_seed, schedule);
        emit_ring(remote, shot, env, hooks, emitter);
    }
    require(hooks.step, "ring step")(hooks.context, emitter);
}

void render_draw_remote_rings(
    const KingdomsRemoteBehavior& remote, const KingdomsShot& shot, const RingHooks& hooks
) {
    if (has_ring_art(remote))
        require(hooks.draw, "ring draw")(hooks.context, shot.object_c);
}

void sim_launch_remote_shot(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const LaunchSite& site,
    const ShotEnv& env,
    const FlightHooks& hooks
) {
    sim_stamp_shot(shot, env);
    shot.live_x = unit.pos_x;
    shot.live_y = unit.pos_y;
    shot.live_z = unit.pos_z;
    shot.palette = require(launch_side(unit, site, env).palette, "side_palette");
    summon(shot, unit, weapon_of(shot, env), site, env, hooks);
}

void sim_pulse_wave(KingdomsShot& shot, ShotEnv& env) {
    if (read_part<PulseTimes>(shot.block_after_tick).burst_or_strike == now(env))
        impact(shot, env, nullptr, true);
}

void sim_pulse_earthquake(KingdomsShot& shot, ShotEnv& env) {
    const auto began = read_part<PulseTimes>(shot.block_after_tick).impact_or_visit;
    const auto interval = static_cast<uint32_t>(weapon_of(shot, env).shake_duration);
    if ((now(env) - began) % require(interval, "earthquake interval") == 0)
        impact(shot, env, nullptr, true);
}

namespace {
/// Measures travel in whole pixels, then applies one truncated 16.16 reciprocal to all axes.
bool begin_wave_flight(KingdomsShot& shot, const ShotEnv& env) {
    const auto square = [](int32_t target, int32_t from) {
        const auto delta =
            static_cast<uint32_t>((target >> fractional_bits) - (from >> fractional_bits));
        return delta * delta;
    };
    const auto squared = static_cast<int32_t>(
        square(shot.pos_a, shot.live_x) + square(shot.pos_b, shot.live_y) +
        square(shot.pos_c, shot.live_z)
    );
    const auto pixels = math::truncate_low32(math::square_root(static_cast<double>(squared)));
    const auto& weapon = weapon_of(shot, env);
    const auto speed = weapon.velocity_step * static_cast<uint32_t>(weapon.velocity_divisor);
    const auto ticks =
        (static_cast<uint32_t>(pixels) << fractional_bits) / require(speed, "wave speed");
    if (!ticks)
        return false;
    const auto duration = static_cast<int32_t>(ticks << fractional_bits);
    const auto scale =
        math::truncate_low32((1.0 / (static_cast<double>(duration) / fixed_unit)) * fixed_unit);
    const auto step = [scale](int32_t target, int32_t from) {
        const auto delta =
            static_cast<int32_t>(static_cast<uint32_t>(target) - static_cast<uint32_t>(from));
        return static_cast<int32_t>((int64_t{delta} * scale) >> fractional_bits);
    };
    shot.step_component_a = step(shot.pos_a, shot.live_x);
    shot.step_y = step(shot.pos_b, shot.live_y);
    shot.step_component_b = step(shot.pos_c, shot.live_z);
    shot.next_tick = now(env) + ticks;
    return true;
}
} // namespace

void sim_step_wave(
    const KingdomsRemoteBehavior& remote,
    KingdomsShot& shot,
    ShotEnv& env,
    const RingHooks& hooks,
    WaveImpact schedule,
    const BeamHooks* area
) {
    const auto tick = now(env);
    if (tick < shot.ready_tick) {
        if (!active(unit_from(env.units, shot.owner)))
            release(shot, env);
        return;
    }
    auto cursor = read_part<KingdomsFeatureCursor>(shot.weapon_art_state);
    if (tick == shot.ready_tick || cursor.sequence) {
        if (tick == shot.ready_tick && remote.shot_art) {
            start(shot, env, remote.shot_art);
            if (begin_wave_flight(shot, env))
                return;
        } else {
            if (tick != shot.ready_tick) {
                require(env.calls.step_art, "step_art")(env.calls.context, shot.weapon_art_state);
                shot.live_x = add(shot.live_x, shot.step_component_a);
                shot.live_y = add(shot.live_y, shot.step_y);
                shot.live_z = add(shot.live_z, shot.step_component_b);
                if (tick < shot.next_tick)
                    return;
                cursor = read_part<KingdomsFeatureCursor>(shot.weapon_art_state);
            }
            cursor.sequence = 0;
            store_part(shot.weapon_art_state, cursor);
        }
        shot.live_x = shot.pos_a;
        shot.live_y = shot.pos_b;
        shot.live_z = shot.pos_c;
        const auto strike = tick + static_cast<uint32_t>(remote.buildup_time);
        store_part(shot.block_after_tick, PulseTimes{tick, strike});
        shot.next_tick = strike + static_cast<uint32_t>(remote.decay_time);
        sim_start_remote_rings(remote, shot, env, hooks);
        return;
    }
    if (tick >= shot.next_tick)
        return release(shot, env);
    sim_step_remote_rings(remote, shot, env, hooks);
    switch (schedule) {
    case WaveImpact::convert:
        return sim_pulse_convert_beam(shot, env, *require(area, "conversion area"));
    case WaveImpact::freeze:
        return sim_pulse_kind15_beam(shot, env, *require(area, "freezing area"));
    case WaveImpact::earthquake:
        return sim_pulse_earthquake(shot, env);
    case WaveImpact::strike:
        return sim_pulse_wave(shot, env);
    }
}

void render_draw_wave(
    const KingdomsRemoteBehavior& remote,
    const KingdomsShot& shot,
    const ShotEnv& env,
    const RingHooks& hooks,
    WaveImpact schedule
) {
    if (now(env) < shot.ready_tick)
        return;
    const auto cursor = read_part<KingdomsFeatureCursor>(shot.weapon_art_state);
    if (cursor.sequence)
        require(hooks.picture, "wave picture")(
            hooks.context, {shot.live_x, shot.live_y, shot.live_z}, cursor
        );
    else {
        if (schedule == WaveImpact::convert || schedule == WaveImpact::freeze)
            require(hooks.bolt, "area bolt")(hooks.context);
        render_draw_remote_rings(remote, shot, hooks);
    }
}

void sim_attach_hail_emitter(
    const KingdomsHailBehavior& hail,
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    HailSlot child,
    const KingdomsGame& game,
    const HailHooks& hooks
) {
    require(hooks.launch, "remote launch")(hooks.context, hail, shot, unit, slot);
    if (child.emitter) {
        auto& head = *require(child.sentinel, "hail sentinel");
        head.next = child.sentinel_ref;
        head.previous = child.sentinel_ref;
        child.emitter->head = child.sentinel_ref;
        child.emitter->count = 0;
        child.emitter->limit = particle_limit;
        child.emitter->operations = child.operations;
    }
    shot.object_b = child.emitter ? child.emitter_ref : 0;
    shot.live_x = shot.pos_a;
    shot.live_y = shot.pos_b;
    shot.live_z = shot.pos_c;
    shot.tick = game.sim_tick;
    shot.next_tick = game.sim_tick + static_cast<uint32_t>(hail.duration);
    store_part(shot.block_after_tick, PulseTimes{hail_delay, 0});
}

void sim_forward_hail_slot_34(
    const KingdomsHailBehavior& hail, KingdomsShot& shot, ShotEnv& env, const HailHooks& hooks
) {
    sim_pulse_area_shot(hail, shot, env, hooks);
}

void sim_forward_hail_slot_38(const KingdomsShot& shot, const HailHooks& hooks) {
    sim_step_hail_child(shot, hooks);
}

void sim_pulse_area_shot(
    const KingdomsHailBehavior& hail, KingdomsShot& shot, ShotEnv& env, const HailHooks& hooks
) {
    auto times = read_part<PulseTimes>(shot.block_after_tick);
    --times.burst_or_strike;
    store_part(shot.block_after_tick, times);
    if (now(env) <= shot.next_tick && static_cast<int32_t>(times.burst_or_strike) <= 0) {
        const auto& weapon = weapon_of(shot, env);
        const auto point = random_point({shot.pos_a, shot.pos_b, shot.pos_c}, weapon, env);
        const int32_t delay =
            (weapon.flags & OA_KINGDOMS_WEAPON_SMOKE_TRAIL) ? weapon.smoke_delay : no_trail;
        require(hooks.burst, "hail burst")(
            hooks.context, shot.object_b, 1, point, weapon.weapon_art, weapon.explosion_class, delay
        );
        times.burst_or_strike = period(hail);
        store_part(shot.block_after_tick, times);
    }
    if (!require(hooks.reap, "hail reap")(hooks.context, shot.object_b))
        release(shot, env);
    --times.impact_or_visit;
    store_part(shot.block_after_tick, times);
    if (now(env) <= shot.next_tick + hail_delay &&
        static_cast<int32_t>(times.impact_or_visit) <= 0) {
        impact(shot, env, nullptr);
        times.impact_or_visit = period(hail);
        store_part(shot.block_after_tick, times);
    }
}

void sim_step_hail_child(const KingdomsShot& shot, const HailHooks& hooks) {
    require(hooks.draw, "hail draw")(hooks.context, shot.object_b);
}

void sim_pulse_convert_beam(KingdomsShot& shot, ShotEnv& env, const BeamHooks& hooks) {
    pulse_beam(
        shot, env, hooks, [](void* context, KingdomsShot& hit, KingdomsUnit& unit, float scale) {
            return sim_roll_convert_target(hit, &unit, scale, *static_cast<ShotEnv*>(context));
        }
    );
}

void sim_pulse_kind15_beam(KingdomsShot& shot, ShotEnv& env, const BeamHooks& hooks) {
    pulse_beam(
        shot, env, hooks, [](void* context, KingdomsShot& hit, KingdomsUnit& unit, float scale) {
            return sim_roll_kind15_damage(hit, &unit, scale, *static_cast<ShotEnv*>(context));
        }
    );
}

void sim_arm_shot_effect(
    const KingdomsWanderingBehavior& wander, KingdomsShot& shot, ShotEnv& env
) {
    start(shot, env, wander.wander_loop_art);
    shot.next_tick = now(env) + static_cast<uint32_t>(wander.wander_duration);
    shot.tick = now(env) + static_cast<uint32_t>(wander.variation_time);
    vary_step(shot, true);
}

void sim_launch_ground_shot(
    const KingdomsWanderingBehavior& wander,
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const LaunchSite& site,
    const ShotEnv& env,
    const FlightHooks& hooks
) {
    sim_stamp_shot(shot, env);
    const int32_t dx = (shot.pos_a >> fractional_bits) - (unit.pos_x >> fractional_bits);
    const int32_t dz = (shot.pos_c >> fractional_bits) - (unit.pos_z >> fractional_bits);
    const auto square =
        static_cast<int32_t>(static_cast<uint32_t>(dx) * dx + static_cast<uint32_t>(dz) * dz);
    const double length = math::square_root(static_cast<double>(square));
    // Integral squared distances give a normal length, zero, or a NaN after
    // wraparound. Keep the same negative NaN on every host for invalid directions.
    const double invalid = -std::numeric_limits<double>::quiet_NaN();
    const double x = std::isnormal(length) ? static_cast<float>(dx / length) : invalid;
    const double z = std::isnormal(length) ? dz / length : invalid;
    const auto& weapon = weapon_of(shot, env);
    const double speed = weapon.velocity_step * static_cast<uint32_t>(weapon.velocity_divisor);
    auto path = read_part<WanderPath>(shot.block_after_wander_seed);
    path.base_x = math::truncate_low32(speed * x);
    path.base_y = 0;
    path.base_z = math::truncate_low32(speed * z);
    path.spread_x = static_cast<float>(wander.max_variation * z);
    path.spread_z = static_cast<float>(wander.max_variation * x);
    store_part(shot.block_after_wander_seed, path);
    shot.live_x = add(unit.pos_x, math::truncate_low32(x * launch_distance * fixed_unit));
    shot.live_z = add(unit.pos_z, math::truncate_low32(z * launch_distance * fixed_unit));
    const auto height =
        map::map_ground_height(*env.game, env.plots, {shot.live_x, shot.live_y, shot.live_z});
    shot.live_y = static_cast<int32_t>(static_cast<uint32_t>(height) << fractional_bits);
    shot.wander_seed = (static_cast<uint32_t>(slot.aim_b) << fractional_bits) | slot.aim_a;
    summon(shot, unit, weapon, site, env, hooks);
}

void sim_step_phased_shot(
    const KingdomsWanderingBehavior& wander, KingdomsShot& shot, ShotEnv& env
) {
    if (now(env) < shot.ready_tick) {
        if (!active(unit_from(env.units, shot.owner)))
            release(shot, env);
        return;
    }
    if (now(env) == shot.ready_tick) {
        if (wander.wander_start_art)
            start(shot, env, wander.wander_start_art);
        else
            sim_arm_shot_effect(wander, shot, env);
        return;
    }
    const auto sequence = read_part<KingdomsFeatureCursor>(shot.weapon_art_state).sequence;
    require(env.calls.step_art, "step_art")(env.calls.context, shot.weapon_art_state);
    if (sequence == wander.wander_start_art) {
        if (!read_part<KingdomsFeatureCursor>(shot.weapon_art_state).sequence)
            sim_arm_shot_effect(wander, shot, env);
        return;
    }
    if (sequence == wander.wander_end_art) {
        if (read_part<KingdomsFeatureCursor>(shot.weapon_art_state).sequence)
            move(shot, env);
        else
            release(shot, env);
        return;
    }
    move(shot, env);
    if (shot.tick <= now(env)) {
        vary_step(shot, false);
        shot.tick += static_cast<uint32_t>(wander.variation_time);
    }
    impact(shot, env, nullptr);
    if (now(env) >= shot.next_tick) {
        if (wander.wander_end_art)
            start(shot, env, wander.wander_end_art);
        else
            release(shot, env);
    }
}
} // namespace oa::kingdoms::sim::combat

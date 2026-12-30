// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/sim/particle_steps.hpp"
#include "oa/sim/particles_shared/pool.hpp"

#include <bit>
#include <cstddef>
#include <iterator>

namespace oa::sim::particles_shared {

using base::game_math::wrap_add;
using base::game_math::wrap_sub;
using base::game_math::wrap_mul;

/// Offsets the whole part of a coordinate with 16-bit wrap.
/// @param fixed coordinate
/// @param units signed whole units
/// @return the shifted coordinate
inline int32_t jitter_units(int32_t fixed, int32_t units) noexcept {
    const auto bits = std::bit_cast<uint32_t>(fixed);
    const auto high = static_cast<uint16_t>((bits >> 16) + static_cast<uint32_t>(units));
    return std::bit_cast<int32_t>((static_cast<uint32_t>(high) << 16) | (bits & 0xffffU));
}

/// Scatters each whole coordinate independently in x, y, z order.
/// @param origin position in 16.16 units
/// @param span number of possible offsets
/// @param draw returns a sample in the half-open interval from zero to span
/// @return position retaining all three fractions
template <class Point, class Draw>
Point jitter_position(Point origin, int32_t span, Draw draw) {
    origin.x = jitter_units(origin.x, draw(span) - span / 2);
    origin.y = jitter_units(origin.y, draw(span) - span / 2);
    origin.z = jitter_units(origin.z, draw(span) - span / 2);
    return origin;
}

/// Scales a displacement by a fixed-point reciprocal.
/// @param[out] delta movement per tick
/// @param displacement destination minus origin
/// @param divisor travel time or twice the distance in 16.16 units
/// @param stationary whether to keep a particle with a zero divisor
/// @return whether to emit the particle
template <class Point>
bool set_segment_delta(
    Point& delta, Point displacement, int32_t divisor, bool stationary
) noexcept {
    if (!divisor) {
        delta = {};
        return stationary;
    }
    const auto factor = static_cast<int32_t>((int64_t{1} << 32) / divisor);
    int32_t components[3]{displacement.x, displacement.y, displacement.z};
    base::game_math::scale_vector_fixed(components, components, factor);
    delta = {components[0], components[1], components[2]};
    return true;
}

/// Aims a wake at half a unit per tick.
/// @param[out] delta movement per tick
/// @param displacement destination minus origin in 16.16 units
/// @param stationary whether to emit when the doubled distance is zero
/// @return whether to emit the particle
template <class Point>
bool wake_velocity(Point& delta, Point displacement, bool stationary) noexcept {
    const auto length =
        base::game_math::truncated_length(displacement.x, displacement.y, displacement.z);
    const auto doubled = static_cast<int32_t>(static_cast<uint32_t>(length) * 2u);
    return set_segment_delta(delta, displacement, doubled, stationary);
}

/// Starts a puff at frame zero with the caller's limit and a full initial delay.
/// @param[out] p puff to initialise
/// @param position origin in 16.16 world coordinates
/// @param period initial delay in ticks
/// @param limit first frame past the animation
/// @param kind sprite selector for puffs that store flags
/// @param steam steam selector for puffs that store flags
/// @return the initialised puff
template <class Puff, class Point>
Puff& init_puff(
    Puff& p, Point position, int32_t period, int32_t limit, uint8_t kind = 0, uint8_t steam = 0
) noexcept {
    p.position = position;
    p.frame = 0;
    if constexpr (requires { p.countdown; }) {
        p.kind = kind;
        p.steam = steam;
        p.period = period;
        p.limit = limit;
        p.countdown = period;
    } else {
        p.hold = period;
        p.remaining = period;
        if constexpr (requires { p.frame_limit; })
            p.frame_limit = limit;
        else
            p.last_frame = limit;
    }
    return p;
}

/// Choose a puff lifetime and start the animation with a full delay.
/// @param[out] puff new smoke or steam record
/// @param position world position
/// @param period ticks before the first frame change
/// @param cap number of frames available before the final frame
/// @param scale one signed scaled random draw
/// @param kind smoke animation selector
/// @param steam steam animation selector
template <class Puff, class Point, class Scale>
void start_puff(
    Puff& puff,
    Point position,
    int32_t period,
    int32_t cap,
    Scale scale,
    uint8_t kind = 0,
    uint8_t steam = 0
) {
    init_puff(puff, position, period, scale(cap - 2) + 2, kind, steam);
}

/// Advances and draws the emitter rings of one game. Records supplies the
/// particle types, class tags, sprite handles and timing and colour rules.
/// The world owns the storage and sets the eviction and allocation limits.
///
/// A game whose nano streams may take a team's colours also gives set_nano_team,
/// which keeps the team on a new emitter, tint_nano, which colours a particle as
/// it starts, and nano_keeps_colour, which stops the colour cycle of one.
template <class Records>
struct System {
    using Game = typename Records::Game;
    using FixedVec3 = typename Records::FixedVec3;
    using Sequence = typename Records::Sequence;
    using EffectWorld = typename Records::EffectWorld;
    using EffectHost = typename Records::EffectHost;
    using Emitter = typename Records::Emitter;
    using EmitterKind = typename Records::EmitterKind;
    using TrailParticle = typename Records::TrailParticle;
    using NanoParticle = typename Records::NanoParticle;
    using FlameParticle = typename Records::FlameParticle;
    using WakeParticle = typename Records::WakeParticle;
    using SmokeParticle = typename Records::SmokeParticle;
    using Fx = typename Records::Fx;
    using Box = typename Records::Box;
    using ParticleDraw = typename Records::ParticleDraw;
    using DrawKind = typename Records::DrawKind;
    using ParticleVisitor = void (*)(void*, const ParticleDraw&);

    static constexpr int32_t lcg_rand_range = 0x8000;
    static constexpr int32_t fixed_one = 0x10000;
    static constexpr int32_t nano_colors = 7;

    /// Moves a point by a displacement.
    /// @param a point
    /// @param b displacement
    /// @return the new position
    static FixedVec3 add(const FixedVec3& a, const FixedVec3& b) noexcept {
        return {wrap_add(a.x, b.x), wrap_add(a.y, b.y), wrap_add(a.z, b.z)};
    }

    /// Finds the displacement between points.
    /// @param a end
    /// @param b start
    /// @return the displacement
    static FixedVec3 sub(const FixedVec3& a, const FixedVec3& b) noexcept {
        return {wrap_sub(a.x, b.x), wrap_sub(a.y, b.y), wrap_sub(a.z, b.z)};
    }

    /// Draws once from the effect stream.
    /// @param host random stream
    /// @return the next 15-bit value
    static int32_t lcg_rand(const EffectHost& host) { return host.lcg_rand(host.context); }

    /// Scales one random draw, truncating towards zero.
    /// @param host random stream
    /// @param n scale
    /// @return the scaled draw
    static int32_t rand_scaled(const EffectHost& host, int32_t n) {
        return static_cast<int32_t>(static_cast<int64_t>(lcg_rand(host)) * n / lcg_rand_range);
    }

    /// Measures a displacement.
    /// @param v displacement
    /// @return the length truncated to whole fixed-point steps
    static int32_t length_of(const FixedVec3& v) noexcept {
        return base::game_math::truncated_length(v.x, v.y, v.z);
    }

    /// Counts whole steps in a distance.
    /// @param length distance, 16.16
    /// @param step step length, 16.16
    /// @return the signed high word of the fixed-point quotient
    static int32_t step_count(int32_t length, int32_t step) noexcept {
        const auto quotient = (static_cast<int64_t>(length) << 16) / step;
        return static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint64_t>(quotient) >> 16));
    }

    /// Reads the tick for signed expiry comparisons.
    /// @param game current clock
    /// @return the signed tick
    static int32_t now(const Game& game) noexcept { return static_cast<int32_t>(game.tick); }

    /// Takes a slot of the shared emitter pool for a new emitter.
    ///
    /// @param[in,out] world emitter pool count and SFX toggle
    /// @return false while the SFX toggle refuses emitters or once every slot is out; the
    ///         caller then creates nothing and draws no random numbers
    static bool take_emitter_slot(EffectWorld& world) noexcept {
        if (world.emitters_refused || world.pooled_emitters >= world.pool_capacity)
            return false;
        ++world.pooled_emitters;
        return true;
    }

    /// Returns a slot to the shared emitter pool.
    ///
    /// @param[in,out] world emitter pool count
    static void give_back_emitter_slot(EffectWorld& world) noexcept { --world.pooled_emitters; }

    /// Creates an emitter with no deadline and an empty particle list.
    ///
    /// The trail, nano, flame and wake emitters are built this way.
    ///
    /// @param kind emitter class
    /// @return the new emitter
    static Emitter make_emitter(EmitterKind kind) noexcept {
        Emitter e{};
        e.kind = kind;
        return e;
    }

    /// Creates a smoke emitter that is due at once; its first puff sets the next spawn.
    ///
    /// @param kind smoke or feature_smoke
    /// @param game current tick
    /// @return the new emitter
    static Emitter make_smoke_emitter(EmitterKind kind, const Game& game) noexcept {
        auto e = make_emitter(kind);
        e.next_spawn = game.tick;
        return e;
    }

    /// Deletes a finished or evicted emitter.
    ///
    /// Its particles return to their pool and its slot to the emitter pool. The classes
    /// differ only in particle size.
    ///
    /// @param[in,out] world particle pools and emitter pool count
    /// @param[in,out] emitter emitter whose particles are released
    static void release_emitter(EffectWorld& world, Emitter& emitter) noexcept {
        switch (emitter.kind) {
        case EmitterKind::teleport_trail:
            clear_particles(world.trail, emitter.particles);
            break;
        case EmitterKind::nano:
            clear_particles(world.nano, emitter.particles);
            break;
        case EmitterKind::flame:
            clear_particles(world.flame, emitter.particles);
            break;
        case EmitterKind::wake:
            clear_particles(world.wake, emitter.particles);
            break;
        case EmitterKind::smoke:
        case EmitterKind::feature_smoke:
            clear_particles(world.smoke, emitter.particles);
            break;
        }
        give_back_emitter_slot(world);
    }

    /// Returns the ring slot of a layer's emitter.
    ///
    /// @param world layers and their emitter block
    /// @param layer_index layer index
    /// @param index position in the layer, oldest first
    /// @return index into the world's emitter block
    static std::size_t
    ring_slot(const EffectWorld& world, uint16_t layer_index, uint32_t index) noexcept {
        const auto& layer = world.layers[layer_index];
        const uint32_t slot =
            static_cast<uint32_t>((uint64_t{layer.head} + index) % world.layer_slots);
        return std::size_t{layer_index} * world.layer_slots + slot;
    }

    /// Sets an emitter's deadline a number of ticks from now.
    ///
    /// @param[in,out] emitter emitter to update
    /// @param game current tick
    /// @param duration ticks until the deadline; the sum wraps
    static void set_deadline(Emitter& emitter, const Game& game, int32_t duration) noexcept {
        emitter.deadline = static_cast<uint32_t>(wrap_add(now(game), duration));
    }

    /// Tests whether an emitter should spawn this tick.
    ///
    /// @param emitter emitter to test
    /// @param game current tick
    /// @return true while the next spawn is inside the deadline (signed compare) and has
    ///         been reached (unsigned compare)
    static bool spawn_due(const Emitter& emitter, const Game& game) noexcept {
        return static_cast<int32_t>(emitter.next_spawn) <= static_cast<int32_t>(emitter.deadline) &&
               emitter.next_spawn <= game.tick;
    }

    /// Tests whether a feature smoke emitter should spawn this tick.
    ///
    /// @param emitter emitter to test
    /// @param game current tick
    /// @return true once the next spawn tick is reached; feature smoke has no deadline
    static bool feature_spawn_due(const Emitter& emitter, const Game& game) noexcept {
        return game.tick >= emitter.next_spawn;
    }

    // ---- teleport trail ----

    /// Adds one flamestream sprite at a random frame, living one step count.
    ///
    /// The next follows after the trail delay.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e trail emitter
    /// @param game current tick
    /// @param host rand() stream
    static void
    spawn_trail_particle(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        const auto flame = world.fx[static_cast<uint32_t>(Fx::flamestream)];
        TrailParticle p{};
        p.sequence = flame;
        p.position = e.origin;
        p.target = e.target;
        p.delta = e.delta;
        p.expire_tick = wrap_add(now(game), e.interval);
        p.period = Records::frame_count(flame) - 1;
        p.frame = rand_scaled(host, p.period);
        push_particle(world.trail, e.particles, p);
        e.next_spawn = game.tick + Records::trail_respawn_ticks;
    }

    /// Starts a teleport trail emitter and its first sprite.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e new trail emitter
    /// @param game current tick
    /// @param host rand() stream
    /// @param from old position, 16.16 world coordinates
    /// @param to new position, 16.16 world coordinates
    /// @param lifetime ticks until the deadline
    /// @return false when the move is shorter than one trail step
    static bool init_trail(
        EffectWorld& world,
        Emitter& e,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& from,
        const FixedVec3& to,
        int32_t lifetime
    ) {
        set_deadline(e, game, lifetime);
        e.origin = from;
        e.target = to;
        e.delta = sub(to, from);
        const auto steps = step_count(length_of(e.delta), Records::trail_step_length);
        if (steps == 0)
            return false;
        e.interval = steps;
        e.delta = {e.delta.x / steps, e.delta.y / steps, e.delta.z / steps};
        spawn_trail_particle(world, e, game, host);
        return true;
    }

    /// Tests whether a trail particle has outlived its expiry tick.
    ///
    /// @param p trail particle
    /// @param game current tick
    /// @return true once the expiry tick is behind the current tick
    static bool trail_expired(const TrailParticle& p, const Game& game) noexcept {
        return p.expire_tick < now(game);
    }

    /// Steps a trail emitter's particles and spawns the next when due.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e trail emitter
    /// @param game current tick
    /// @param host rand() stream
    static void
    tick_trail(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        step_particles(world.trail, e.particles, [&](TrailParticle& p) {
            (void)step_trail_particle(p);
            return trail_expired(p, game);
        });
        if (spawn_due(e, game))
            spawn_trail_particle(world, e, game, host);
    }

    // ---- nano stream ----

    /// Adds a group of nano particles flying from the source box to the target box.
    ///
    /// Each flies from a random point of the source box to a random point of the target
    /// box. A pair closer than one step is skipped after drawing both positions.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e nano emitter
    /// @param game current tick
    /// @param host rand() stream
    static void
    spawn_nano_particles(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        for (int32_t i = 0; i < Records::nano_stream_count; ++i) {
            NanoParticle p{};
            p.position.x = wrap_add(rand_scaled(host, e.origin_extent.x), e.origin.x);
            p.position.y = wrap_add(rand_scaled(host, e.origin_extent.y), e.origin.y);
            p.position.z = wrap_add(rand_scaled(host, e.origin_extent.z), e.origin.z);
            p.target.x = wrap_add(rand_scaled(host, e.target_extent.x), e.target.x);
            p.target.y = wrap_add(rand_scaled(host, e.target_extent.y), e.target.y);
            p.target.z = wrap_add(rand_scaled(host, e.target_extent.z), e.target.z);
            p.delta = sub(p.target, p.position);
            const auto steps = step_count(length_of(p.delta), Records::nano_step_length);
            if (steps == 0)
                continue;
            p.delta = {p.delta.x / steps, p.delta.y / steps, p.delta.z / steps};
            p.unread_word = Records::nano_unread_word;
            p.expire_tick = wrap_add(now(game), steps);
            p.color = Records::nano_palette_base + i % nano_colors;
            if constexpr (requires { Records::tint_nano(world, e, i, p); })
                Records::tint_nano(world, e, i, p);
            push_particle(world.nano, e.particles, p);
        }
        e.next_spawn = game.tick + 1;
    }

    /// Keeps the middle three elevenths of a box axis.
    /// @param low lower bound
    /// @param high upper bound
    /// @param[out] origin start of the middle range
    /// @param[out] extent length of that range
    static void middle_of(int32_t low, int32_t high, int32_t& origin, int32_t& extent) noexcept {
        const auto span = wrap_sub(high, low);
        const auto start = wrap_add(wrap_mul(span, 4) / 11, low);
        const auto end = wrap_add(wrap_mul(span, 7) / 11, low);
        origin = start;
        extent = wrap_sub(end, start);
    }

    /// Starts a nano emitter between the middles of two boxes, and its first particles.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e new nano emitter
    /// @param game current tick
    /// @param host rand() stream
    /// @param from source box; the middle 3/11 of each axis is used
    /// @param to target box; the middle 3/11 of each axis is used
    /// @param lifetime ticks until the deadline
    static void init_nano(
        EffectWorld& world,
        Emitter& e,
        const Game& game,
        const EffectHost& host,
        const Box& from,
        const Box& to,
        int32_t lifetime
    ) {
        set_deadline(e, game, lifetime);
        middle_of(to.low.x, to.high.x, e.target.x, e.target_extent.x);
        middle_of(to.low.y, to.high.y, e.target.y, e.target_extent.y);
        middle_of(to.low.z, to.high.z, e.target.z, e.target_extent.z);
        middle_of(from.low.x, from.high.x, e.origin.x, e.origin_extent.x);
        middle_of(from.low.y, from.high.y, e.origin.y, e.origin_extent.y);
        middle_of(from.low.z, from.high.z, e.origin.z, e.origin_extent.z);
        spawn_nano_particles(world, e, game, host);
    }

    /// Advances a nano particle and cycles the low nibble of its colour through 1..7;
    /// one in a team's colour keeps it.
    ///
    /// @param[in,out] p nano particle
    static void step_nano(NanoParticle& p) noexcept {
        p.position = add(p.position, p.delta);
        if constexpr (requires { Records::nano_keeps_colour(p); }) {
            if (Records::nano_keeps_colour(p))
                return;
        }
        auto low = static_cast<uint16_t>((static_cast<uint32_t>(p.color) & 0xfU) + 1U);
        if (low > nano_colors)
            low = 1U;
        p.color = static_cast<int32_t>((static_cast<uint32_t>(p.color) & 0xfff0U) + low);
    }

    /// Tests whether a nano particle has outlived its expiry tick.
    ///
    /// @param p nano particle
    /// @param game current tick
    /// @return true once the expiry tick is behind the current tick
    static bool nano_expired(const NanoParticle& p, const Game& game) noexcept {
        return p.expire_tick < now(game);
    }

    /// Steps a nano emitter's particles and spawns the next group when due.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e nano emitter
    /// @param game current tick
    /// @param host rand() stream
    static void
    tick_nano(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        step_particles(world.nano, e.particles, [&](NanoParticle& p) {
            step_nano(p);
            return nano_expired(p, game);
        });
        if (spawn_due(e, game))
            spawn_nano_particles(world, e, game, host);
    }

    // ---- flame ----

    /// Adds one flamestream sprite living until the emitter's deadline.
    ///
    /// The next follows a tick later.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e flame emitter
    /// @param game current tick
    static void spawn_flame_particle(EffectWorld& world, Emitter& e, const Game& game) {
        const auto flame = world.fx[static_cast<uint32_t>(Fx::flamestream)];
        FlameParticle p{};
        p.step_period = e.interval;
        p.step = 0;
        p.expire_tick = static_cast<int32_t>(e.deadline);
        p.position = e.origin;
        p.target = e.target;
        p.delta = e.delta;
        p.sequence = flame;
        p.frame = 0;
        p.frame_period = Records::frame_count(flame) - 1;
        push_particle(world.flame, e.particles, p);
        e.next_spawn = game.tick + 1;
    }

    /// Starts a flame emitter carrying sprites between two points, and its first sprite.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e new flame emitter
    /// @param game current tick
    /// @param from start point, 16.16 world coordinates
    /// @param to end point, 16.16 world coordinates
    /// @param period ticks per animation frame
    /// @param travel ticks to cover the distance, and the emitter's lifetime
    /// @return false if the game refuses zero travel after scaling to 16.16
    static bool init_flame(
        EffectWorld& world,
        Emitter& e,
        const Game& game,
        const FixedVec3& from,
        const FixedVec3& to,
        int32_t period,
        int32_t travel
    ) {
        set_deadline(e, game, travel);
        e.interval = period;
        e.origin = from;
        e.target = to;
        const auto divisor = wrap_mul(travel, fixed_one);
        if (!set_segment_delta(
                e.delta, sub(to, from), divisor, Records::spawn_stationary_on_zero_divisor
            ))
            return false;
        spawn_flame_particle(world, e, game);
        return true;
    }

    /// Moves a flame particle one step and, every step_period steps, advances its frame.
    ///
    /// @param[in,out] p flame particle; the frame wraps at the frame period
    static void step_flame(FlameParticle& p) noexcept {
        p.position = add(p.position, p.delta);
        const auto step = static_cast<int32_t>(static_cast<uint32_t>(p.step) + 1U);
        p.step = step % p.step_period;
        if (p.step == 0) {
            const auto frame = static_cast<int32_t>(static_cast<uint32_t>(p.frame) + 1U);
            p.frame = frame % p.frame_period;
        }
    }

    /// Tests whether a flame particle has outlived its expiry tick.
    ///
    /// @param p flame particle
    /// @param game current tick
    /// @return true once the expiry tick is behind the current tick
    static bool flame_expired(const FlameParticle& p, const Game& game) noexcept {
        return p.expire_tick < now(game);
    }

    /// Steps a flame emitter's particles and spawns the next when due.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e flame emitter
    /// @param game current tick
    static void tick_flame(EffectWorld& world, Emitter& e, const Game& game) {
        step_particles(world.flame, e.particles, [&](FlameParticle& p) {
            step_flame(p);
            return flame_expired(p, game);
        });
        if (spawn_due(e, game))
            spawn_flame_particle(world, e, game);
    }

    // ---- wake ----

    /// Adds one wake pixel with a random offset on each axis.
    ///
    /// It cycles through the colour ramp upwards when lit, downwards otherwise.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e wake emitter
    /// @param game current tick
    /// @param host rand() stream
    static void
    spawn_wake_particle(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        WakeParticle p{};
        p.period = e.interval;
        p.phase = 0;
        p.expire_tick = wrap_add(now(game), wrap_mul(e.interval, Records::wake_lifetime_periods));
        p.position = jitter_position(e.origin, Records::wake_jitter_span, [&](int32_t span) {
            return rand_scaled(host, span);
        });
        p.target = e.target;
        p.delta = e.delta;
        p.sequence = world.fx[static_cast<uint32_t>(Fx::smoke_1)];
        p.low = Records::wake_ramp_low;
        p.high = Records::wake_ramp_high;
        if (e.variant == 0) {
            p.value_delta = -1;
            p.value = Records::wake_ramp_high;
        } else {
            p.value = Records::wake_ramp_low;
            p.value_delta = 1;
        }
        push_particle(world.wake, e.particles, p);
        e.next_spawn = game.tick + 1;
    }

    /// Starts a wake emitter drifting half a unit a tick between two points, and its first pixel.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e new wake emitter
    /// @param game current tick
    /// @param host rand() stream
    /// @param from start point, 16.16 world coordinates
    /// @param to point the pixels drift towards
    /// @param period ticks per colour step
    /// @param lifetime ticks until the deadline
    /// @param lit true to brighten through the ramp, false to darken
    /// @return false if the game refuses a zero doubled distance
    static bool init_wake(
        EffectWorld& world,
        Emitter& e,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& from,
        const FixedVec3& to,
        int32_t period,
        int32_t lifetime,
        bool lit
    ) {
        set_deadline(e, game, lifetime);
        e.interval = period;
        e.origin = from;
        e.target = to;
        if (!wake_velocity(e.delta, sub(to, from), Records::spawn_stationary_on_zero_divisor))
            return false;
        e.variant = lit ? 1 : 0;
        spawn_wake_particle(world, e, game, host);
        return true;
    }

    /// Tests whether a wake pixel is spent.
    ///
    /// @param p wake particle
    /// @param game current tick and sea level
    /// @param host terrain grid height query
    /// @return false while its lifetime holds and the ground under it is below sea level
    static bool wake_expired(const WakeParticle& p, const Game& game, const EffectHost& host) {
        if (now(game) <= p.expire_tick &&
            host.grid_height(host.context, p.position) < game.sea_level)
            return false;
        return true;
    }

    /// Steps a wake emitter's pixels and spawns the next when due.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e wake emitter
    /// @param game current tick and sea level
    /// @param host random stream and terrain grid height
    static void
    tick_wake(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        step_particles(world.wake, e.particles, [&](WakeParticle& p) {
            (void)step_wake_particle(p);
            return wake_expired(p, game, host);
        });
        if (spawn_due(e, game))
            spawn_wake_particle(world, e, game, host);
    }

    // ---- smoke and feature smoke ----

    /// Starts a puff at frame zero with the caller's limit and a full initial delay.
    /// @param[out] p puff to initialise
    /// @param position origin in 16.16 world coordinates
    /// @param period initial delay in ticks
    /// @param limit first frame past the animation
    /// @param kind sprite selector for puffs that store flags
    /// @param steam steam selector for puffs that store flags
    /// @return the initialised puff
    template <class Puff, class Point>
    static Puff& init_puff(
        Puff& p, Point position, int32_t period, int32_t limit, uint8_t kind = 0, uint8_t steam = 0
    ) noexcept {
        return particles_shared::init_puff(p, position, period, limit, kind, steam);
    }

    /// Chooses the frame limit and initial delay of a puff.
    /// @param e smoke emitter
    /// @param sequence loaded sprite
    /// @param host random stream
    /// @return the new puff
    static SmokeParticle make_puff(const Emitter& e, Sequence sequence, const EffectHost& host) {
        SmokeParticle p{};
        p.sequence = sequence;
        start_puff(p, e.origin, e.hold, e.frame_cap, [&](int32_t range) {
            return rand_scaled(host, range);
        });
        return p;
    }

    /// Selects the light or dark smoke sprite.
    /// @param world effect sprites
    /// @param variant zero for light smoke
    /// @return the sprite handle
    static Sequence smoke_sequence(const EffectWorld& world, int32_t variant) noexcept {
        return world.fx[static_cast<uint32_t>(variant == 0 ? Fx::smoke_1 : Fx::smoke_2)];
    }

    /// Adds one puff showing two to frame_cap - 1 frames, and schedules the next.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e smoke emitter
    /// @param game current tick
    /// @param host rand() stream
    static void
    spawn_smoke_puff(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        push_particle(
            world.smoke, e.particles, make_puff(e, smoke_sequence(world, e.variant), host)
        );
        e.next_spawn = game.tick + static_cast<uint32_t>(e.interval);
    }

    /// Adds one light feature-smoke puff and schedules the next.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e feature smoke emitter
    /// @param game current tick
    /// @param host rand() stream
    static void
    spawn_feature_puff(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        push_particle(
            world.smoke,
            e.particles,
            make_puff(e, world.fx[static_cast<uint32_t>(Fx::smoke_1)], host)
        );
        e.next_spawn = game.tick + static_cast<uint32_t>(e.interval);
    }

    /// Starts a smoke emitter and its first puff.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e new smoke emitter
    /// @param game current tick
    /// @param host rand() stream
    /// @param position where the puffs start, 16.16 world coordinates
    /// @param frame_cap frames a puff may show; 0 or more than the sequence has means all
    ///        but the last
    /// @param interval ticks between puffs
    /// @param hold ticks per frame; 0 selects the default
    /// @param duration ticks until the deadline
    /// @param dark true for smoke 2, false for smoke 1
    static void init_smoke(
        EffectWorld& world,
        Emitter& e,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& position,
        int32_t frame_cap,
        int32_t interval,
        int32_t hold,
        int32_t duration,
        bool dark
    ) {
        set_deadline(e, game, duration);
        e.origin = position;
        e.interval = interval;
        e.variant = dark ? 1 : 0;
        auto cap = Records::frame_count(smoke_sequence(world, e.variant)) - 1;
        if (frame_cap != 0 && frame_cap < cap)
            cap = frame_cap;
        e.frame_cap = cap;
        e.hold = hold == 0 ? Records::default_smoke_hold : hold;
        spawn_smoke_puff(world, e, game, host);
    }

    /// Starts a feature smoke emitter and its first puff.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e new feature smoke emitter
    /// @param game current tick
    /// @param host rand() stream
    /// @param position where the puffs start, 16.16 world coordinates
    /// @param interval ticks between puffs
    /// @param hold ticks per frame; 0 selects the default
    /// @param duration ticks until the deadline
    static void init_feature_smoke(
        EffectWorld& world,
        Emitter& e,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& position,
        int32_t interval,
        int32_t hold,
        int32_t duration
    ) {
        set_deadline(e, game, duration);
        e.origin = position;
        e.interval = interval;
        e.frame_cap = Records::frame_count(world.fx[static_cast<uint32_t>(Fx::smoke_1)]) - 1;
        e.hold = hold == 0 ? Records::default_smoke_hold : hold;
        spawn_feature_puff(world, e, game, host);
    }

    /// Moves a puff with the wind and starts a fresh delay on each new frame.
    /// @param[in,out] p puff to advance
    /// @param game wind and gravity
    /// @param host random stream
    /// @param rise gravity multiplier
    /// @return true while the puff lives. Flagged puffs end only on reaching
    /// the limit during a frame change. Sequence puffs end at or past the limit.
    template <class Puff>
    static bool drift_puff(Puff& p, const Game& game, const EffectHost& host, int32_t rise) {
        const auto advance = [&](int32_t remaining, int32_t period) {
            return effect_particles::steps::drift_puff(
                p,
                remaining,
                period,
                game.wind_vector.x,
                game.gravity,
                game.wind_vector.z,
                rise,
                [&](int32_t half) { return rand_scaled(host, half); },
                Records::smoke_wind_drift
            );
        };
        if constexpr (requires { p.countdown; }) {
            const bool changes = p.countdown == 1;
            p.countdown = advance(p.countdown, p.period);
            return !changes || p.frame != p.limit;
        } else {
            p.remaining = advance(p.remaining, p.hold);
            if constexpr (requires { p.frame_limit; })
                return p.frame < p.frame_limit;
            else
                return p.frame < p.last_frame;
        }
    }

    /// Drifts a smoke puff with the wind, raises it and ages its frame.
    ///
    /// @param[in,out] p smoke puff
    /// @param game wind and gravity
    /// @param host rand() stream for the next frame's hold
    /// @return true while the puff lives
    static bool step_smoke_puff(SmokeParticle& p, const Game& game, const EffectHost& host) {
        return drift_puff(p, game, host, Records::smoke_rise);
    }

    /// Drifts a feature-smoke puff with the wind, raises it and ages its frame.
    ///
    /// @param[in,out] p smoke puff
    /// @param game wind and gravity
    /// @param host rand() stream for the next frame's hold
    /// @return true while the puff lives
    static bool step_feature_puff(SmokeParticle& p, const Game& game, const EffectHost& host) {
        return drift_puff(p, game, host, Records::feature_smoke_rise);
    }

    /// Steps a smoke emitter's puffs and spawns the next when due.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e smoke emitter
    /// @param game current tick, wind and gravity
    /// @param host rand() stream
    static void
    tick_smoke(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        step_particles(world.smoke, e.particles, [&](SmokeParticle& p) {
            return !step_smoke_puff(p, game, host);
        });
        if (spawn_due(e, game))
            spawn_smoke_puff(world, e, game, host);
    }

    /// Steps a feature smoke emitter's puffs and spawns the next when due.
    ///
    /// @param[in,out] world particle pools
    /// @param[in,out] e feature smoke emitter
    /// @param game current tick, wind and gravity
    /// @param host rand() stream
    static void
    tick_feature_smoke(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        step_particles(world.smoke, e.particles, [&](SmokeParticle& p) {
            return !step_feature_puff(p, game, host);
        });
        if (feature_spawn_due(e, game))
            spawn_feature_puff(world, e, game, host);
    }

    /// Tests whether an emitter's particle list is empty.
    ///
    /// @param e emitter
    /// @return true when no particle is left
    static bool particles_gone(const Emitter& e) noexcept { return e.particles.count == 0; }

    /// Tests whether a smoke emitter is done.
    ///
    /// @param e smoke emitter
    /// @param game current tick
    /// @return true once its puffs are gone and its deadline has passed
    static bool smoke_finished(const Emitter& e, const Game& game) noexcept {
        return particles_gone(e) && e.deadline < game.tick;
    }

    /// Tests whether to release the emitter before this tick.
    /// @param e emitter to test
    /// @param game current clock
    /// @return false for continuous feature smoke, otherwise the class expiry test
    static bool finished(const Emitter& e, const Game& game) noexcept {
        switch (e.kind) {
        case EmitterKind::teleport_trail:
        case EmitterKind::nano:
        case EmitterKind::flame:
        case EmitterKind::wake:
            return particles_gone(e);
        case EmitterKind::smoke:
            return smoke_finished(e, game);
        case EmitterKind::feature_smoke:
            return false;
        }
        return true;
    }

    /// Advances the particles and spawn timer of one emitter.
    /// @param[in,out] world particle pools
    /// @param[in,out] e emitter to advance
    /// @param game clock and environment
    /// @param host random stream and terrain queries
    static void
    tick_emitter(EffectWorld& world, Emitter& e, const Game& game, const EffectHost& host) {
        switch (e.kind) {
        case EmitterKind::teleport_trail:
            tick_trail(world, e, game, host);
            break;
        case EmitterKind::nano:
            tick_nano(world, e, game, host);
            break;
        case EmitterKind::flame:
            tick_flame(world, e, game);
            break;
        case EmitterKind::wake:
            tick_wake(world, e, game, host);
            break;
        case EmitterKind::smoke:
            tick_smoke(world, e, game, host);
            break;
        case EmitterKind::feature_smoke:
            tick_feature_smoke(world, e, game, host);
            break;
        }
    }

    /// Builds the draw item of a particle's sprite.
    ///
    /// The host tests the sight grid, projects the point and blits the frame.
    ///
    /// @param sequence sprite to draw from
    /// @param frame frame index in the sequence
    /// @param position 16.16 world coordinates
    /// @param gated true to draw only where the viewer's sight grid shows the point
    ///        (everything but feature smoke)
    /// @return the draw item
    static ParticleDraw
    sprite_item(Sequence sequence, int32_t frame, const FixedVec3& position, bool gated) {
        ParticleDraw item{};
        item.kind = DrawKind::sprite;
        item.sight_gated = gated;
        item.position = position;
        item.sequence = sequence;
        item.frame = frame;
        return item;
    }

    /// Builds the draw item of a nano or wake pixel.
    ///
    /// It is drawn where the viewer's sight grid shows its position, as a square
    /// pixel_item_side battlefield pixels on a side; the host tests and fills it.
    ///
    /// @param color palette index
    /// @param position 16.16 world coordinates
    /// @return the draw item
    static ParticleDraw pixel_item(int32_t color, const FixedVec3& position) {
        ParticleDraw item{};
        item.kind = DrawKind::pixel;
        item.position = position;
        item.color = static_cast<uint8_t>(color);
        return item;
    }

    /// Visits one draw item per particle of an emitter, oldest first.
    ///
    /// @param world particle pools
    /// @param e emitter to draw
    /// @param context passed through to `visit`
    /// @param visit called once per particle
    static void
    draw_emitter(const EffectWorld& world, const Emitter& e, void* context, ParticleVisitor visit) {
        // Each particle that steps by its delta tells the step as its motion.
        const auto moving = [](ParticleDraw item, const FixedVec3& delta) {
            item.motion = delta;
            return item;
        };
        switch (e.kind) {
        case EmitterKind::teleport_trail:
            each_particle(world.trail, e.particles, [&](const TrailParticle& p) {
                visit(context, moving(sprite_item(p.sequence, p.frame, p.position, true), p.delta));
            });
            break;
        case EmitterKind::nano:
            each_particle(world.nano, e.particles, [&](const NanoParticle& p) {
                visit(context, moving(pixel_item(p.color, p.position), p.delta));
            });
            break;
        case EmitterKind::flame:
            each_particle(world.flame, e.particles, [&](const FlameParticle& p) {
                visit(context, moving(sprite_item(p.sequence, p.frame, p.position, true), p.delta));
            });
            break;
        case EmitterKind::wake:
            each_particle(world.wake, e.particles, [&](const WakeParticle& p) {
                visit(context, moving(pixel_item(p.value, p.position), p.delta));
            });
            break;
        case EmitterKind::smoke:
        case EmitterKind::feature_smoke:
            each_particle(world.smoke, e.particles, [&](const SmokeParticle& p) {
                visit(
                    context,
                    sprite_item(p.sequence, p.frame, p.position, e.kind == EmitterKind::smoke)
                );
            });
            break;
        }
    }

    /// Checks for a usable sprite.
    /// @param world effect sprites
    /// @param entry sprite slot
    /// @return true when the sprite is loaded
    static bool fx_loaded(const EffectWorld& world, Fx entry) noexcept {
        return world.fx[static_cast<uint32_t>(entry)] != Sequence{};
    }

    /// Creates a smoke emitter, starts it and appends it to a layer.
    ///
    /// Nothing happens when the smoke sequence is not loaded or the emitter pool refuses.
    ///
    /// @param[in,out] world layers and pools
    /// @param game current tick
    /// @param host rand() stream
    /// @param position where the puffs start, 16.16 world coordinates
    /// @param frame_cap frames a puff may show; 0 means all but the last
    /// @param interval ticks between puffs
    /// @param hold ticks per frame; 0 selects the default
    /// @param duration ticks until the deadline
    /// @param layer layer index
    /// @param dark true for smoke 2, false for smoke 1
    static void queue_smoke(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& position,
        int32_t frame_cap,
        int32_t interval,
        int32_t hold,
        int32_t duration,
        uint16_t layer,
        bool dark
    ) {
        if (!fx_loaded(world, dark ? Fx::smoke_2 : Fx::smoke_1) || !take_emitter_slot(world))
            return;
        auto e = make_smoke_emitter(EmitterKind::smoke, game);
        init_smoke(world, e, game, host, position, frame_cap, interval, hold, duration, dark);
        queue_emitter(world, layer, e);
    }

    /// Creates a wake emitter, starts it and appends it to a layer.
    ///
    /// @param[in,out] world layers and pools
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param from start point, 16.16 world coordinates
    /// @param to point the pixels drift towards
    /// @param period ticks per colour step
    /// @param layer layer index
    /// @param lit true to brighten through the ramp
    /// @param lifetime ticks until the deadline
    static void queue_wake(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& from,
        const FixedVec3& to,
        int32_t period,
        uint16_t layer,
        bool lit,
        int32_t lifetime = Records::wake_lifetime
    ) {
        if (!take_emitter_slot(world))
            return;
        auto e = make_emitter(EmitterKind::wake);
        if (init_wake(world, e, game, host, from, to, period, lifetime, lit))
            queue_emitter(world, layer, e);
        else
            give_back_emitter_slot(world);
    }

    /// Creates a nano emitter between two boxes, starts it and appends it to a layer.
    ///
    /// @param[in,out] world layers and pools
    /// @param game current tick
    /// @param host rand() stream
    /// @param from source box
    /// @param to target box
    /// @param layer layer index
    /// @param lifetime ticks until the deadline
    /// @param team the sprayer's team colour, or -1
    static void queue_nano(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const Box& from,
        const Box& to,
        uint16_t layer,
        int32_t lifetime = Records::nano_lifetime,
        [[maybe_unused]] int32_t team = -1
    ) {
        if (!take_emitter_slot(world))
            return;
        auto e = make_emitter(EmitterKind::nano);
        if constexpr (requires { Records::set_nano_team(e, team); })
            Records::set_nano_team(e, team);
        init_nano(world, e, game, host, from, to, lifetime);
        queue_emitter(world, layer, e);
    }

    /// Makes a box that always yields the same point.
    /// @param point nozzle position
    /// @return a box of zero extent
    static Box point_box(const FixedVec3& point) noexcept { return {point, point}; }

    /// Creates a flame emitter, starts it and appends it to a layer.
    ///
    /// Nothing happens when flamestream is not loaded or the emitter pool refuses.
    ///
    /// @param[in,out] world layers and pools
    /// @param game current tick
    /// @param from start point, 16.16 world coordinates
    /// @param to end point, 16.16 world coordinates
    /// @param period ticks per animation frame
    /// @param travel ticks to cover the distance
    /// @param layer layer index
    static void queue_flame(
        EffectWorld& world,
        const Game& game,
        const FixedVec3& from,
        const FixedVec3& to,
        int32_t period,
        int32_t travel,
        uint16_t layer
    ) {
        if (!fx_loaded(world, Fx::flamestream) || !take_emitter_slot(world))
            return;
        auto e = make_emitter(EmitterKind::flame);
        if (init_flame(world, e, game, from, to, period, travel))
            queue_emitter(world, layer, e);
        else
            give_back_emitter_slot(world);
    }

    /// Creates a teleport trail emitter, starts it and appends it to a layer.
    ///
    /// @param[in,out] world layers and pools
    /// @param game current tick
    /// @param host rand() stream
    /// @param from old position, 16.16 world coordinates
    /// @param to new position, 16.16 world coordinates
    /// @param lifetime ticks the trail keeps spawning
    /// @param layer layer index
    static void queue_trail(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& from,
        const FixedVec3& to,
        int32_t lifetime,
        uint16_t layer
    ) {
        if (!fx_loaded(world, Fx::flamestream) || !take_emitter_slot(world))
            return;
        auto e = make_emitter(EmitterKind::teleport_trail);
        if (init_trail(world, e, game, host, from, to, lifetime))
            queue_emitter(world, layer, e);
        else
            give_back_emitter_slot(world);
    }

    /// Creates a feature smoke emitter, starts it and appends it to a layer.
    ///
    /// @param[in,out] world layers and pools
    /// @param game current tick
    /// @param host rand() stream
    /// @param position where the puffs start, 16.16 world coordinates
    /// @param interval ticks between puffs
    /// @param duration ticks until the deadline
    /// @param layer layer index
    /// @param hold ticks per frame, zero for the default
    static void queue_feature_smoke(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& position,
        int32_t interval,
        int32_t duration,
        uint16_t layer,
        int32_t hold = 0
    ) {
        if (!fx_loaded(world, Fx::smoke_1) || !take_emitter_slot(world))
            return;
        auto e = make_smoke_emitter(EmitterKind::feature_smoke, game);
        init_feature_smoke(world, e, game, host, position, interval, hold, duration);
        queue_emitter(world, layer, e);
    }

    /// Moves a trail particle one step and advances its frame.
    ///
    /// The particle's period must be nonzero.
    ///
    /// @param[in,out] p position advances by its delta; the frame becomes the signed
    ///        remainder of (frame + 1) / period
    /// @return the quotient of (frame + 1) / period
    static int32_t step_trail_particle(TrailParticle& p) noexcept {
        p.position = add(p.position, p.delta);
        const auto next = static_cast<int32_t>(static_cast<uint32_t>(p.frame) + 1U);
        p.frame = next % p.period;
        return next / p.period;
    }

    /// Moves a wake particle one step and advances its colour phase.
    ///
    /// The phase becomes the signed remainder of (phase + 1) / period; on a zero remainder
    /// the value moves by value_delta, wrapping to low above high and to high below low.
    ///
    /// @param[in,out] p wake particle to step
    /// @return `high` when the value moved, otherwise the quotient of (phase + 1) / period
    /// @quirk Both compares are signed.
    static int32_t step_wake_particle(WakeParticle& p) noexcept {
        p.position = add(p.position, p.delta);
        const auto next = static_cast<int32_t>(static_cast<uint32_t>(p.phase) + 1U);
        const auto quotient = next / p.period;
        p.phase = next % p.period;
        if (p.phase != 0)
            return quotient;
        p.value = wrap_add(p.value, p.value_delta);
        if (p.value > p.high)
            p.value = p.low;
        if (p.value < p.low)
            p.value = p.high;
        return p.high;
    }

    /// Returns one emitter of a layer, oldest first.
    ///
    /// @param world layers
    /// @param layer layer index
    /// @param index position in the layer, below Layer::count
    /// @return the emitter
    static const Emitter&
    layer_emitter(const EffectWorld& world, uint16_t layer, uint32_t index) noexcept {
        return world.emitter_block.slots[ring_slot(world, layer, index)];
    }

    /// Returns one emitter of a layer, oldest first.
    ///
    /// @param[in,out] world layers
    /// @param layer layer index
    /// @param index position in the layer, below Layer::count
    /// @return the emitter
    static Emitter& layer_emitter(EffectWorld& world, uint16_t layer, uint32_t index) noexcept {
        return world.emitter_block.slots[ring_slot(world, layer, index)];
    }

    /// Advances every emitter layer by one tick.
    ///
    /// Deletes every emitter whose particles are gone, and ticks the rest: advances and
    /// expires their particles, then spawns when the emitter is due.
    ///
    /// @param[in,out] world emitter layers and particle pools
    /// @param game current tick, wind, gravity and sea level
    /// @param host random stream and terrain queries
    static void tick_particles(EffectWorld& world, const Game& game, const EffectHost& host) {
        for (uint16_t layer_index = 0; layer_index < std::size(world.layers); ++layer_index) {
            auto& layer = world.layers[layer_index];
            uint32_t kept = 0;
            effect_particles::steps::tick_layer(
                [&](uint32_t index) { return index < layer.count; },
                [&](uint32_t index) -> Emitter& {
                    return layer_emitter(world, layer_index, index);
                },
                [&](const Emitter& emitter) { return finished(emitter, game); },
                [&](uint32_t index, Emitter& emitter) {
                    release_emitter(world, emitter);
                    return index + 1;
                },
                [&](uint32_t index, Emitter& emitter) {
                    tick_emitter(world, emitter, game, host);
                    if (kept != index)
                        layer_emitter(world, layer_index, kept) = emitter;
                    ++kept;
                }
            );
            layer.count = kept;
        }
    }

    /// Appends an emitter to a layer.
    ///
    /// The emitter must already hold an emitter pool slot. When the layer holds more
    /// than EffectWorld::evict_above emitters its oldest is deleted
    /// first; an emitter for a layer out of range, or for a world whose rings could
    /// not be allocated, is deleted instead.
    ///
    /// @param[in,out] world layers and pools
    /// @param layer_index layer index
    /// @param emitter emitter to append, copied
    static void queue_emitter(EffectWorld& world, uint16_t layer_index, const Emitter& emitter) {
        if (layer_index >= std::size(world.layers) || world.layer_slots == 0) {
            auto dropped = emitter;
            release_emitter(world, dropped);
            return;
        }
        auto& layer = world.layers[layer_index];
        if (layer.count > world.evict_above || layer.count == world.layer_slots) {
            release_emitter(world, layer_emitter(world, layer_index, 0));
            layer.head = static_cast<uint32_t>((uint64_t{layer.head} + 1) % world.layer_slots);
            --layer.count;
        }
        layer_emitter(world, layer_index, layer.count) = emitter;
        ++layer.count;
    }

    /// Starts flame sprites carried from one point to another.
    ///
    /// A sprite starts every tick until `travel` ticks pass; each advances its frame every
    /// `period` ticks.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param from start point, 16.16 world coordinates
    /// @param to end point, 16.16 world coordinates
    /// @param period ticks per animation frame
    /// @param travel ticks to cover the distance, and the emitter's lifetime
    /// @param layer layer index
    static void spawn_flame(
        EffectWorld& world,
        const Game& game,
        const EffectHost&,
        const FixedVec3& from,
        const FixedVec3& to,
        int32_t period,
        int32_t travel,
        uint16_t layer
    ) {
        queue_flame(world, game, from, to, period, travel, layer);
    }

    /// Starts colour-cycling wake pixels that brighten through the ramp.
    ///
    /// The pixels drift half a unit a tick from `from` towards `to`.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param from start point, 16.16 world coordinates
    /// @param to point the pixels drift towards
    /// @param period ticks per colour step
    /// @param layer layer index
    static void spawn_wake_lit(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& from,
        const FixedVec3& to,
        int32_t period,
        uint16_t layer
    ) {
        queue_wake(world, game, host, from, to, period, layer, true);
    }

    /// Starts wake pixels that darken through the ramp (submarine bubbles).
    ///
    /// Otherwise as spawn_wake_lit.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param from start point, 16.16 world coordinates
    /// @param to point the pixels drift towards
    /// @param period ticks per colour step
    /// @param layer layer index
    static void spawn_wake_unlit(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& from,
        const FixedVec3& to,
        int32_t period,
        uint16_t layer
    ) {
        queue_wake(world, game, host, from, to, period, layer, false);
    }

    /// Starts build or repair spray from a nozzle into the middle of a target box.
    ///
    /// Pixels fly from the nozzle to random points in the middle of the box.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param nozzle spray origin, 16.16 world coordinates
    /// @param target box the spray lands in
    /// @param layer layer index
    /// @param team the sprayer's team colour, or -1
    static void spawn_nano_outward(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& nozzle,
        const Box& target,
        uint16_t layer,
        int32_t team = -1
    ) {
        queue_nano(
            world, game, host, point_box(nozzle), target, layer, Records::nano_lifetime, team
        );
    }

    /// Starts reclaim or capture spray from the middle of a target box to a nozzle.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param target box the spray starts in
    /// @param nozzle point the spray flies to, 16.16 world coordinates
    /// @param layer layer index
    /// @param team the sprayer's team colour, or -1
    static void spawn_nano_inward(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const Box& target,
        const FixedVec3& nozzle,
        uint16_t layer,
        int32_t team = -1
    ) {
        queue_nano(
            world, game, host, target, point_box(nozzle), layer, Records::nano_lifetime, team
        );
    }

    /// Starts flame sprites stepping from a teleported unit's old position to its new one.
    ///
    /// A move shorter than one step starts no trail.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param from old position, 16.16 world coordinates
    /// @param to new position, 16.16 world coordinates
    /// @param lifetime ticks the trail keeps spawning
    /// @param layer layer index
    static void spawn_teleport_trail(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& from,
        const FixedVec3& to,
        int32_t lifetime,
        uint16_t layer
    ) {
        queue_trail(world, game, host, from, to, lifetime, layer);
    }

    /// Starts a smoke column: a light puff every `interval` ticks until `duration` passes.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param position where the puffs start, 16.16 world coordinates
    /// @param interval ticks between puffs
    /// @param duration ticks the column keeps spawning
    /// @param layer layer index
    static void spawn_smoke_column(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& position,
        int32_t interval,
        int32_t duration,
        uint16_t layer
    ) {
        queue_smoke(world, game, host, position, 0, interval, 0, duration, layer, false);
    }

    /// Starts one light puff.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param position where it starts, 16.16 world coordinates
    /// @param layer layer index
    static void spawn_white_smoke(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& position,
        uint16_t layer
    ) {
        queue_smoke(world, game, host, position, 0, 1, 0, 0, layer, false);
    }

    /// Starts one dark puff.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param position where it starts, 16.16 world coordinates
    /// @param layer layer index
    static void spawn_black_smoke(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& position,
        uint16_t layer
    ) {
        queue_smoke(world, game, host, position, 0, 1, 0, 0, layer, true);
    }

    /// Starts a single light puff with a limited frame count.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param position where it starts, 16.16 world coordinates
    /// @param layer layer index
    static void spawn_start_smoke(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& position,
        uint16_t layer
    ) {
        queue_smoke(
            world,
            game,
            host,
            position,
            Records::start_smoke_frames,
            1,
            Records::start_smoke_hold,
            0,
            layer,
            false
        );
    }

    /// Starts a stationary flame with a random offset and lifetime.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param position where it starts, 16.16 world coordinates
    /// @param layer layer index
    static void spawn_spark(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& position,
        uint16_t layer
    ) {
        auto jittered = position;
        jittered.x = jitter_units(
            jittered.x,
            rand_scaled(host, Records::spark_jitter_span) - Records::spark_jitter_span / 2
        );
        jittered.y = jitter_units(
            jittered.y,
            rand_scaled(host, Records::spark_jitter_span) - Records::spark_jitter_span / 2
        );
        jittered.z = jitter_units(
            jittered.z,
            rand_scaled(host, Records::spark_jitter_span) - Records::spark_jitter_span / 2
        );
        const auto travel = rand_scaled(host, Records::spark_jitter_span) + 1;
        queue_flame(world, game, jittered, jittered, 1, travel, layer);
    }

    /// Starts continuous light smoke from a feature.
    ///
    /// @param[in,out] world layers and pools the emitter joins
    /// @param game current tick
    /// @param host random stream and terrain queries
    /// @param position where it starts, 16.16 world coordinates
    /// @param layer layer index
    static void spawn_feature_smoke(
        EffectWorld& world,
        const Game& game,
        const EffectHost& host,
        const FixedVec3& position,
        uint16_t layer
    ) {
        queue_feature_smoke(
            world,
            game,
            host,
            position,
            Records::feature_smoke_interval,
            Records::feature_smoke_duration,
            layer
        );
    }

    /// Visits one layer's particles in emitter, then particle, order.
    ///
    /// @param world layers and pools
    /// @param layer_index layer index; out of range visits nothing
    /// @param context passed through to `visit`
    /// @param visit called once per particle; null visits nothing
    static void draw_layer(
        const EffectWorld& world, uint16_t layer_index, void* context, ParticleVisitor visit
    ) {
        if (layer_index >= std::size(world.layers) || visit == nullptr)
            return;
        const auto& layer = world.layers[layer_index];
        for (uint32_t index = 0; index < layer.count; ++index)
            draw_emitter(world, layer_emitter(world, layer_index, index), context, visit);
    }
};

} // namespace oa::sim::particles_shared

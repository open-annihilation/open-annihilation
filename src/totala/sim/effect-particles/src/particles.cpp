// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/effect_particles.hpp"
#include "oa/sim/particles_shared.hpp"

#include <algorithm>
#include <new>
#include <utility>

namespace oa::sim::effect_particles {
namespace {
struct Records {
    using Game = oa::Game;
    using FixedVec3 = oa::FixedVec3;
    using Sequence = const formats::gaf::Sequence*;
    using EffectWorld = effect_particles::EffectWorld;
    using EffectHost = effect_particles::EffectHost;
    using Emitter = effect_particles::Emitter;
    using EmitterKind = effect_particles::EmitterKind;
    using TrailParticle = effect_particles::TrailParticle;
    using NanoParticle = effect_particles::NanoParticle;
    using FlameParticle = effect_particles::FlameParticle;
    using WakeParticle = effect_particles::WakeParticle;
    using SmokeParticle = effect_particles::SmokeParticle;
    using Fx = effect_particles::Fx;
    using Box = effect_particles::Box;
    using ParticleDraw = effect_particles::ParticleDraw;
    using DrawKind = effect_particles::DrawKind;

    /// Returns the number of frames of a loaded effect.
    static int32_t frame_count(Sequence sequence) noexcept {
        return static_cast<uint16_t>(sequence->frames.size());
    }

    static constexpr bool spawn_stationary_on_zero_divisor = false;
    static constexpr int32_t default_smoke_hold = 7; // both smoke emitters, when hold is 0
    static constexpr int32_t trail_respawn_ticks = 10;
    static constexpr int32_t trail_step_length = 0x50000; // five units per step
    static constexpr int32_t nano_step_length = 0x40000;  // four units per step
    static constexpr int32_t nano_stream_count = 5;
    static constexpr int32_t nano_palette_base = 0xa1;
    static constexpr int32_t nano_unread_word = 0x100; // written at spawn, never read
    static constexpr int32_t nano_team_word =
        0x101; // in its place, a particle that keeps its team's colour
    static constexpr int32_t wake_ramp_low = 0x61;
    static constexpr int32_t wake_ramp_high = 0x67;
    static constexpr int32_t wake_lifetime_periods = 6;
    static constexpr int32_t wake_jitter_span = 7;    // -3..+3 units
    static constexpr int32_t spark_jitter_span = 3;   // -1..+1 units
    static constexpr int32_t smoke_rise = 4;          // gravity multiple
    static constexpr int32_t feature_smoke_rise = 16; // gravity multiple
    static constexpr int32_t smoke_wind_drift = 8;
    static constexpr int32_t start_smoke_frames = 3;
    static constexpr int32_t start_smoke_hold = 30;
    static constexpr int32_t feature_smoke_interval = 5;
    static constexpr int32_t feature_smoke_duration = 150;
    static constexpr int32_t nano_lifetime = 1;
    static constexpr int32_t wake_lifetime = 1;

    /// Keeps the sprayer's team colour on a new nano emitter: the colour plus
    /// 1 in its variant, or 0 for no team.
    static void set_nano_team(Emitter& emitter, int32_t team) noexcept {
        emitter.variant = team + 1;
    }

    /// Returns how many colours a nano emitter's team has; 0 for 3.1c's own.
    ///
    /// @param world the team colours
    /// @param variant the emitter's variant: a team colour plus 1, or 0
    static uint32_t team_colour_count(const EffectWorld& world, int32_t variant) noexcept {
        if (variant <= 0 || variant > static_cast<int32_t>(NanoStreamColours::team_count))
            return 0;
        return world.nano_colours.counts[static_cast<std::size_t>(variant - 1)];
    }

    /// Gives a new nano particle the next of its team's colours, where the
    /// team has any.
    ///
    /// @param[in,out] world the team colours, and how many each team has drawn
    /// @param emitter the particle's emitter
    /// @param index the particle's place in its group
    /// @param[in,out] p the particle
    static void
    tint_nano(EffectWorld& world, const Emitter& emitter, int32_t index, NanoParticle& p) noexcept {
        const auto count = team_colour_count(world, emitter.variant);
        if (count == 0)
            return;
        const auto team = static_cast<std::size_t>(emitter.variant - 1);
        const auto at = (static_cast<uint32_t>(index) + world.nano_drawn[team]++) % count;
        p.color = world.nano_colours.colours[team][at];
        p.unread_word = nano_team_word;
    }

    /// Tells whether a nano particle is in its team's colour, which stays.
    static bool nano_keeps_colour(const NanoParticle& p) noexcept {
        return p.unread_word == nano_team_word;
    }
};

using Particles = particles_shared::System<Records>;
} // namespace

const char* fx_name(Fx entry) noexcept {
    static constexpr const char* names[fx_count]{
        "smoke 1",
        "smoke 2",
        "fire1",
        "alfboom1",
        "radlogo",
        "radlogohigh",
        "nuclogo",
        "h2oboom2",
        "lavasplash",
        "flamestream",
        "explosion",
        "explode2",
        "explode3",
        "explode4",
        "explode5",
        "nuke1",
        "shadow"
    };
    const auto index = static_cast<uint32_t>(entry);
    return index < fx_count ? names[index] : "";
}

EmitterBlock::EmitterBlock(std::size_t slot_count) noexcept
    : slots(slot_count != 0 ? new (std::nothrow) Emitter[slot_count] : nullptr),
      count(slots != nullptr ? slot_count : 0) {
}

EmitterBlock::EmitterBlock(const EmitterBlock& other) noexcept : EmitterBlock(other.count) {
    if (count != 0)
        std::copy(other.slots.get(), other.slots.get() + count, slots.get());
}

EmitterBlock& EmitterBlock::operator=(const EmitterBlock& other) noexcept {
    if (this != &other) {
        EmitterBlock copy(other);
        *this = std::move(copy);
    }
    return *this;
}

bool size_effect_world(EffectWorld& world, const data::limits::Effects& limits) noexcept {
    const uint32_t ring = layer_ring_slots(limits);
    for (auto& layer : world.layers)
        layer = {};
    world.evict_above = limits.queue;
    world.pool_capacity = limits.reserve;
    if (ring != world.layer_slots || world.emitter_block.count != std::size_t{layer_count} * ring)
        world.emitter_block = EmitterBlock(std::size_t{layer_count} * ring);
    world.layer_slots = world.emitter_block.count != 0 ? ring : 0;
    return world.layer_slots != 0;
}

int32_t step_trail_particle(TrailParticle& p) noexcept {
    return Particles::step_trail_particle(p);
}

int32_t step_wake_particle(WakeParticle& p) noexcept {
    return Particles::step_wake_particle(p);
}

const Emitter& layer_emitter(const EffectWorld& world, uint16_t layer, uint32_t index) noexcept {
    return Particles::layer_emitter(world, layer, index);
}

Emitter& layer_emitter(EffectWorld& world, uint16_t layer, uint32_t index) noexcept {
    return Particles::layer_emitter(world, layer, index);
}

void tick_particles(EffectWorld& world, const oa::Game& game, const EffectHost& host) {
    Particles::tick_particles(world, game, host);
}

void queue_emitter(EffectWorld& world, uint16_t layer_index, const Emitter& emitter) {
    Particles::queue_emitter(world, layer_index, emitter);
}

void spawn_flame(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& from,
    const FixedVec3& to,
    int32_t period,
    int32_t travel,
    uint16_t layer
) {
    Particles::spawn_flame(world, game, host, from, to, period, travel, layer);
}

void spawn_wake_lit(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& from,
    const FixedVec3& to,
    int32_t period,
    uint16_t layer
) {
    Particles::spawn_wake_lit(world, game, host, from, to, period, layer);
}

void spawn_wake_unlit(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& from,
    const FixedVec3& to,
    int32_t period,
    uint16_t layer
) {
    Particles::spawn_wake_unlit(world, game, host, from, to, period, layer);
}

void spawn_nano_outward(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& nozzle,
    const Box& target,
    uint16_t layer,
    int32_t team
) {
    Particles::spawn_nano_outward(world, game, host, nozzle, target, layer, team);
}

void spawn_nano_inward(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const Box& target,
    const FixedVec3& nozzle,
    uint16_t layer,
    int32_t team
) {
    Particles::spawn_nano_inward(world, game, host, target, nozzle, layer, team);
}

void spawn_teleport_trail(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& from,
    const FixedVec3& to,
    int32_t lifetime,
    uint16_t layer
) {
    Particles::spawn_teleport_trail(world, game, host, from, to, lifetime, layer);
}

void spawn_smoke_column(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& position,
    int32_t interval,
    int32_t duration,
    uint16_t layer
) {
    Particles::spawn_smoke_column(world, game, host, position, interval, duration, layer);
}

void spawn_white_smoke(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& position,
    uint16_t layer
) {
    Particles::spawn_white_smoke(world, game, host, position, layer);
}

void spawn_black_smoke(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& position,
    uint16_t layer
) {
    Particles::spawn_black_smoke(world, game, host, position, layer);
}

void spawn_start_smoke(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& position,
    uint16_t layer
) {
    Particles::spawn_start_smoke(world, game, host, position, layer);
}

void spawn_spark(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& position,
    uint16_t layer
) {
    Particles::spawn_spark(world, game, host, position, layer);
}

void spawn_feature_smoke(
    EffectWorld& world,
    const oa::Game& game,
    const EffectHost& host,
    const FixedVec3& position,
    uint16_t layer
) {
    Particles::spawn_feature_smoke(world, game, host, position, layer);
}

void draw_layer(
    const EffectWorld& world, uint16_t layer_index, void* context, ParticleVisitor visit
) {
    Particles::draw_layer(world, layer_index, context, visit);
}

} // namespace oa::sim::effect_particles

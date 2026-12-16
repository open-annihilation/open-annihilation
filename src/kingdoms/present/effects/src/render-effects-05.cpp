// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Moving flames, smoke pictures, wake colours, spray and damage flames.
#include "oa/kingdoms/present/effects.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/rand15.hpp"
#include "oa/sim/particles_shared.hpp"

#include <algorithm>

namespace oa::kingdoms::present::effects {
namespace {

namespace animation = oa::sim::sprite_animation;

constexpr int fraction_bits = 16;
constexpr uint32_t fraction_mask = 0xffff;
constexpr int32_t blue_fire = 1;
constexpr int32_t diesel_flame = 2;
constexpr int32_t damage_life = 15;
constexpr int32_t draw_range = oa::base::rand15::kRand15Max + 1;
constexpr int32_t spray_scale = 0x10000;
constexpr int32_t spray_spread = 0x4000;
constexpr int32_t speed_factor = 5;
constexpr int32_t horizontal_bias = 0x12000;
constexpr int32_t minimum_rise = 0x2000;
constexpr int32_t direction_divisor = 4;

/// Adds two fixed-point words with wraparound.
int32_t add(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// Subtracts two words with wraparound.
int32_t subtract(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Applies one tick of motion, wrapping each component independently.
template <class Particle>
void advance_particle(Particle& particle) {
    particle.position.x = add(particle.position.x, particle.velocity.x);
    particle.position.y = add(particle.position.y, particle.velocity.y);
    particle.position.z = add(particle.position.z, particle.velocity.z);
}

/// Requires a binding only on paths that reach it.
template <class Function>
Function require(Function function, const char* name) {
    if (!function)
        not_implemented(name);
    return function;
}

/// Limits an incoming batch to the remaining room in a live list.
uint32_t accepted(const ParticleChain& list, uint32_t count) {
    return list.cap < list.count + count ? list.cap - list.count : count;
}

/// Resolves a link in the emitter's bounded store.
template <class Particle, class Node>
Node& node(ParticleStore<Particle, Node>& store, oa_ref32 slot) {
    if (!slot || slot > store.nodes.size())
        not_implemented("particle list");
    return store.nodes[slot - 1];
}

/// Splices a new or recycled node before the sentinel.
template <class Particle, class Node>
void append(ParticleChain& list, ParticleStore<Particle, Node>& store, const Particle& particle) {
    const auto sentinel = list.sentinel;
    auto& head = node(store, sentinel);
    if (store.used && !store.free_head && !store.refill())
        not_implemented("particle list");
    const auto slot = store.free_head ? store.free_head : sentinel + list.count + 1;
    auto& item = node(store, slot);
    if (store.free_head)
        store.free_head = item.next;
    item.next = sentinel;
    if constexpr (requires { item.drop; }) {
        item.prev = head.prev;
        head.prev = slot;
        node(store, item.prev).next = slot;
        item.drop = particle;
    } else {
        item.previous = head.previous;
        head.previous = slot;
        node(store, item.previous).next = slot;
        item.particle = particle;
    }
    ++list.count;
}

/// Unlinks the oldest particle and returns its slot to the front of the free chain.
template <class Particle>
void remove_first(ParticleChain& list, ParticleStore<Particle>& store) {
    const auto slot = node(store, list.sentinel).next;
    auto& item = node(store, slot);
    node(store, item.previous).next = item.next;
    node(store, item.next).previous = item.previous;
    item.next = store.free_head;
    store.free_head = slot;
    --list.count;
}

/// Scales a single draw, truncating the signed product toward zero.
int32_t choose(uint32_t& seed, int32_t range) {
    const int64_t sample = oa::base::rand15::rand15_step(&seed);
    return static_cast<int32_t>(sample * range / draw_range);
}

/// Picks a colour before drawing any motion components.
uint32_t pick_colour(const SprayEmitter& emitter, const SprayStore& store, uint32_t& seed) {
    if (!emitter.colour_count || emitter.colour_count > store.colours.size())
        not_implemented("spray colours");
    const auto index = choose(seed, static_cast<int32_t>(emitter.colour_count));
    return store.colours[static_cast<uint32_t>(index)];
}

/// Applies a signed quarter of the scaled direction after dropping its fractional bits.
int32_t scatter(uint32_t& seed, int32_t direction, int32_t scale) {
    const auto jitter = oa::base::rand15::rand15_step(&seed) - spray_spread;
    const auto scaled =
        static_cast<int32_t>((static_cast<int64_t>(direction) * scale) >> fraction_bits);
    return jitter + scaled / direction_divisor;
}

/// Steam takes precedence over the smoke colour at spawn and draw time.
oa_ref32 smoke_picture(const KingdomsGame& game, uint8_t kind, uint8_t steam) {
    return steam ? game.fx_steam : kind ? game.fx_smoke : game.fx_bigsmoke;
}

/// Resolves a one-based particle sequence.
const oa::formats::gaf::Sequence*
picture(ParticleSequences sequences, oa_ref32 slot, const char* name = "damage flame sequence") {
    if (sequences.cache) {
        const auto* frame = sequences.cache->sequence(slot);
        if (!frame)
            not_implemented(name);
        return frame;
    }
    if (!slot || slot > sequences.frames.size())
        not_implemented(name);
    return &sequences.frames[slot - 1];
}

} // namespace

bool render_step_particle_life(FlameParticle& particle) {
    particle.life = subtract(particle.life, 1);
    if (particle.life <= 0)
        return false;
    advance_particle(particle);
    return true;
}

void render_draw_flame_sprite(
    const KingdomsGame& game,
    Rect32 clip,
    const FlameParticle& particle,
    const view::SpriteHooks& hooks
) {
    const auto sequence = particle.kind == diesel_flame ? game.fx_diesel_flame
                          : particle.kind == blue_fire  ? game.fx_blue_fire
                                                        : game.fx_flame;
    const view::TimedSprite sprite{
        particle.position, {}, sequence, particle.life, particle.initial_life
    };
    view::render_blit_timed_sprite(game, clip, sprite, hooks);
}

FlameParticle& render_fill_particle_record(
    FlameParticle& particle, CellPoint position, CellPoint velocity, int32_t life, int32_t kind
) {
    particle.position = position;
    particle.velocity = velocity;
    particle.initial_life = life;
    particle.life = life;
    particle.kind = kind;
    return particle;
}

void render_splice_particle_records(
    FlameEmitter& emitter,
    ParticleStore<FlameParticle>& store,
    uint32_t count,
    CellPoint position,
    CellPoint velocity,
    int32_t life
) {
    for (auto left = accepted(emitter.list, count); left; --left) {
        FlameParticle particle{};
        render_fill_particle_record(particle, position, velocity, life, emitter.kind);
        append(emitter.list, store, particle);
    }
}

sim::map::WaterDroplet& render_init_effect_node(
    sim::map::WaterDroplet& pixel,
    CellPoint position,
    CellPoint velocity,
    int32_t stage,
    int32_t period
) {
    pixel.x = position.x;
    pixel.y = position.y;
    pixel.z = position.z;
    pixel.dx = velocity.x;
    pixel.dy = velocity.y;
    pixel.dz = velocity.z;
    pixel.phase = stage;
    pixel.phase_delay = period;
    pixel.countdown = period;
    pixel.depth = 0;
    pixel.phase_value = sim::map::spray_phase_value[stage];
    return pixel;
}

void render_spawn_nodes_along_segment(
    ParticleChain& list,
    WakeStore& store,
    uint32_t& seed,
    uint32_t count,
    CellPoint from,
    CellPoint to,
    int32_t period
) {
    constexpr int32_t wake_spread = 7;
    namespace particles = oa::sim::particles_shared;
    const auto room = accepted(list, count);
    if (!room)
        return;
    const CellPoint displacement{
        subtract(to.x, from.x), subtract(to.y, from.y), subtract(to.z, from.z)
    };
    CellPoint velocity{};
    (void)particles::wake_velocity(velocity, displacement, true);
    for (uint32_t i = 0; i < room; ++i) {
        const auto position = particles::jitter_position(from, wake_spread, [&](int32_t range) {
            return choose(seed, range);
        });
        sim::map::WaterDroplet pixel{};
        render_init_effect_node(pixel, position, velocity, 0, period);
        append(list, store, pixel);
    }
}

void render_spawn_smoke(
    ParticleChain& emitter,
    ParticleStore<SmokePuff>& store,
    const KingdomsGame& game,
    ParticleSequences sequences,
    uint32_t& seed,
    uint32_t count,
    CellPoint position,
    int32_t period,
    uint8_t kind,
    uint8_t steam
) {
    count = accepted(emitter, count);
    if (!count)
        return;
    const auto* animation = picture(sequences, smoke_picture(game, kind, steam), "smoke sequence");
    const auto cap = static_cast<int32_t>(animation->frames.size()) - 1;
    const auto scale = [&](int32_t range) { return choose(seed, range); };
    for (uint32_t i = 0; i < count; ++i) {
        SmokePuff puff{};
        oa::sim::particles_shared::start_puff(
            puff, position, period ? period : 8, cap, scale, kind, steam
        );
        append(emitter, store, puff);
    }
}

void render_draw_smoke_sprite(
    const KingdomsGame& game, Rect32 clip, const SmokePuff& particle, const view::SpriteHooks& hooks
) {
    view::ParticlePoint point{};
    point.position = particle.position;
    if (!view::render_point_batch_visible(game, clip, point))
        return;
    const auto sequence = smoke_picture(game, particle.kind, particle.steam);
    const auto& frames = require(hooks.sequence, "sequence")(hooks.context, sequence);
    const auto* frame =
        require(oa::formats::gaf::frame_at(&frames, particle.frame), "particle frame");
    const auto submit = require(hooks.draw, "draw_scene_node");
    submit(hooks.context, frame, point.screen.x, point.screen.y, 1, 0, 0);
}

bool render_step_falling_particle(
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> plots,
    SprayParticle& particle,
    ParticleChain& splashes,
    ParticleStore<SplashParticle>& store
) {
    advance_particle(particle);
    particle.velocity.y = subtract(particle.velocity.y, game.gravity);
    const auto height = particle.position.y >> fraction_bits;
    if (sim::map::map_ground_height(game, plots, particle.position) < height)
        return true;
    if (game.sea_level < height) {
        const auto ground = sim::map::map_ground_height(game, plots, particle.position);
        const auto fraction = static_cast<uint32_t>(particle.position.y) & fraction_mask;
        particle.position.y =
            static_cast<int32_t>((static_cast<uint32_t>(ground) << fraction_bits) | fraction);
        render_drop_oldest_particles(splashes, store, 1, particle.position, particle.colour);
    }
    return false;
}

SprayParticle& render_store_two_vectors(
    SprayParticle& particle, CellPoint position, CellPoint velocity, uint32_t colour
) {
    particle.position = position;
    particle.velocity = velocity;
    particle.depth = 0;
    particle.colour = colour;
    return particle;
}

SprayEmitter&
SprayEmitter::construct(SprayStore& store, uint32_t cap, std::span<const uint32_t> colours) {
    if (cap >= store.drops.nodes.size() || cap > store.vertices.size() ||
        colours.size() > store.colours.size())
        not_implemented("spray emitter store");
    store.drops.free_head = 0;
    list.sentinel = 1;
    auto& head = node(store.drops, list.sentinel);
    head.next = list.sentinel;
    head.previous = list.sentinel;
    list.count = 0;
    list.cap = cap;
    cap_high = static_cast<uint8_t>(cap >> 24);
    vertex_begin = cap ? 1U : 0U;
    vertex_end = vertex_begin;
    vertex_limit = vertex_begin + cap * static_cast<uint32_t>(sizeof(ParticleVertex));
    colour_count = static_cast<uint32_t>(colours.size());
    palette = 1;
    std::copy(colours.begin(), colours.end(), store.colours.begin());
    return *this;
}

void SprayEmitter::destroy(SprayStore& store) {
    store.colours = {};
    store.vertices = {};
    vertex_begin = 0;
    vertex_end = 0;
    vertex_limit = 0;
    while (node(store.drops, list.sentinel).next != list.sentinel)
        remove_first(list, store.drops);
    node(store.drops, list.sentinel).next = store.drops.free_head;
    store.drops.free_head = list.sentinel;
    list.sentinel = 0;
    list.count = 0;
}

void render_emit_on_random_heading(
    SprayEmitter& emitter, SprayStore& store, uint32_t& seed, uint32_t count, CellPoint position
) {
    for (auto left = accepted(emitter.list, count); left; --left) {
        const auto colour = pick_colour(emitter, store, seed);
        const auto heading = static_cast<uint16_t>(choose(seed, spray_scale));
        const auto speed = oa::base::rand15::rand15_step(&seed) * speed_factor - horizontal_bias;
        const auto x = oa::base::game_math::cosine_scaled(heading, speed);
        const auto y = choose(seed, spray_spread) * speed_factor + minimum_rise;
        const auto z = oa::base::game_math::sine_scaled(heading, speed);
        SprayParticle particle{};
        render_store_two_vectors(particle, position, {x, y, z}, colour);
        append(emitter.list, store.drops, particle);
    }
}

void render_emit_scaled_heading(
    SprayEmitter& emitter,
    SprayStore& store,
    uint32_t& seed,
    uint32_t count,
    CellPoint position,
    CellPoint direction
) {
    for (auto left = accepted(emitter.list, count); left; --left) {
        const auto colour = pick_colour(emitter, store, seed);
        const auto scale = choose(seed, spray_scale);
        const CellPoint velocity{
            scatter(seed, direction.x, scale),
            scatter(seed, direction.y, scale),
            scatter(seed, direction.z, scale)
        };
        SprayParticle particle{};
        render_store_two_vectors(particle, position, velocity, colour);
        append(emitter.list, store.drops, particle);
    }
}

SplashParticle&
render_init_splash_particle(SplashParticle& particle, CellPoint position, uint32_t colour) {
    particle.position = position;
    particle.colour = colour;
    return particle;
}

void render_drop_oldest_particles(
    ParticleChain& list,
    ParticleStore<SplashParticle>& store,
    uint32_t count,
    CellPoint position,
    uint32_t colour
) {
    if (count > list.cap)
        not_implemented("splash particle list");
    while (list.cap < list.count + count)
        remove_first(list, store);
    for (; count; --count) {
        SplashParticle particle{};
        render_init_splash_particle(particle, position, colour);
        append(list, store, particle);
    }
}

bool render_step_particle_transform(DamageFlame& particle, ParticleSequences sequences) {
    particle.life = subtract(particle.life, 1);
    if (particle.life <= 0)
        return false;
    auto& clock = particle.cursor;
    animation::Cursor cursor{
        clock.frame,
        clock.remaining,
        clock.repeat,
        clock.sequence ? picture(sequences, clock.sequence) : nullptr
    };
    (void)animation::tick(cursor);
    clock.frame = cursor.frame_index;
    clock.remaining = cursor.remaining_ticks;
    if (!cursor.active())
        clock.sequence = 0;
    return clock.sequence != 0;
}

DamageFlame& render_init_spray_particle(
    DamageFlame& particle, CellPoint position, oa_ref32 sequence, ParticleSequences sequences
) {
    particle.life = damage_life;
    particle.position = position;
    animation::Cursor cursor{};
    animation::initialize(cursor, picture(sequences, sequence), 0);
    particle.cursor.frame = cursor.frame_index;
    particle.cursor.remaining = cursor.remaining_ticks;
    particle.cursor.repeat = cursor.repeat_flag;
    particle.cursor.sequence = sequence;
    return particle;
}

void render_spawn_spray_variants(
    ParticleChain& list,
    ParticleStore<DamageFlame>& store,
    uint32_t& seed,
    uint32_t count,
    CellPoint position,
    uint32_t variant,
    const DamageFlamePools& choices
) {
    for (auto left = accepted(list, count); left; --left) {
        const auto pool = choices.pools[variant];
        const auto index = choose(seed, pool.count);
        const auto sequence =
            choices.entries[pool.entries - 1 + static_cast<uint32_t>(index)].sequence;
        DamageFlame particle{};
        render_init_spray_particle(particle, position, sequence, choices.sequences);
        append(list, store, particle);
    }
}

CircleParticle& render_start_circle(
    CircleParticle& particle,
    CellPoint position,
    CellPoint velocity,
    int32_t life,
    oa_ref32 sequence
) {
    particle = {position, velocity, sequence, life, life};
    return particle;
}

void render_emit_circle(
    ParticleChain& list,
    ParticleStore<CircleParticle>& store,
    uint32_t& seed,
    uint32_t count,
    CellPoint position,
    int32_t life,
    int32_t speed,
    std::span<const oa_ref32> pictures
) {
    constexpr uint32_t full_turn = 65536;
    const auto amount = accepted(list, count);
    if (!amount)
        return;
    if (pictures.empty())
        not_implemented("circle pictures");
    const auto spacing = full_turn / amount;
    uint32_t heading = 0;
    for (auto left = amount; left; --left) {
        const auto angle = static_cast<uint16_t>(heading);
        const CellPoint velocity{
            subtract(0, oa::base::game_math::sine_scaled(angle, speed)),
            0,
            subtract(0, oa::base::game_math::cosine_scaled(angle, speed))
        };
        const auto index = choose(seed, static_cast<int32_t>(pictures.size()));
        CircleParticle particle{};
        render_start_circle(
            particle, position, velocity, life, pictures[static_cast<uint32_t>(index)]
        );
        append(list, store, particle);
        heading += spacing;
    }
}

std::span<const std::string_view> not_implemented_render_effects_05() noexcept {
    return {};
}

} // namespace oa::kingdoms::present::effects

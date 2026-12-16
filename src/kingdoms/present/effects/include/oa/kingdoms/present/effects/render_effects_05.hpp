// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Wake pixels, flame and smoke puffs, falling spray and damage flames.
#pragma once

#include "oa/kingdoms/present/effects/match_emitters.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/sim/sprite_animation.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::effects {

using sim::map::CellPoint;

#pragma pack(push, 1)

/// A moving flame. Both lifetimes are in ticks.
struct FlameParticle {
    CellPoint position{};
    CellPoint velocity{};
    int32_t life{};
    int32_t initial_life{};
    int32_t kind{};
};

/// A falling drop in one of the unit's blood colours.
struct SprayParticle {
    int32_t screen_x{};
    int32_t screen_y{};
    int32_t depth{};
    uint32_t colour{};
    CellPoint position{};
    CellPoint velocity{};
};

/// A stationary fire on a damaged unit.
struct DamageFlame {
    CellPoint position{};
    KingdomsFeatureCursor cursor{};
    int32_t life{};
};

struct FlameEmitter {
    ParticleChain list{};
    int32_t kind{};
};

/// A projected point in the spray draw buffer.
struct ParticleVertex {
    float x{};
    float y{};
    float depth{};
    float reciprocal_w{};
    uint32_t colour{};
    uint32_t specular{};
    float u{};
    float v{};
};

#pragma pack(pop)

/// Storage owned by the battle. One vertex per possible drop and one colour
/// per entry in the unit's palette.
struct SprayStore {
    ParticleStore<SprayParticle> drops{};
    std::span<ParticleVertex> vertices{};
    std::span<uint32_t> colours{};
};

#pragma pack(push, 1)

/// A capped spray emitter. Buffer references are one-based byte positions
/// in their respective stores. The end positions are exclusive.
struct SprayEmitter {
    ParticleChain list{};
    uint8_t cap_high{};
    uint8_t reserved[3]{};
    oa_ref32 vertex_begin{};
    oa_ref32 vertex_end{};
    oa_ref32 vertex_limit{};
    oa_ref32 palette{};
    uint32_t colour_count{};

    /// Starts an empty spray ring and copies the unit's blood colours.
    ///
    /// @param[out] store slots for the ring, projected vertices and colours
    /// @param cap maximum number of live drops
    /// @param colours unit colours, in selection order
    /// @return the initialized emitter
    SprayEmitter& construct(SprayStore& store, uint32_t cap, std::span<const uint32_t> colours);

    /// Releases the draw buffer and returns every drop and the sentinel to the free chain.
    ///
    /// @param[in,out] store storage supplied at construction
    void destroy(SprayStore& store);
};

#pragma pack(pop)

OA_ASSERT_SIZE(FlameParticle, 36);
OA_ASSERT_OFFSET(FlameParticle, position, 0);
OA_ASSERT_OFFSET(FlameParticle, velocity, 12);
OA_ASSERT_OFFSET(FlameParticle, life, 24);
OA_ASSERT_OFFSET(FlameParticle, initial_life, 28);
OA_ASSERT_OFFSET(FlameParticle, kind, 32);

OA_ASSERT_SIZE(SprayParticle, 40);
OA_ASSERT_OFFSET(SprayParticle, screen_x, 0);
OA_ASSERT_OFFSET(SprayParticle, screen_y, 4);
OA_ASSERT_OFFSET(SprayParticle, depth, 8);
OA_ASSERT_OFFSET(SprayParticle, colour, 12);
OA_ASSERT_OFFSET(SprayParticle, position, 16);
OA_ASSERT_OFFSET(SprayParticle, velocity, 28);

OA_ASSERT_SIZE(DamageFlame, 28);
OA_ASSERT_OFFSET(DamageFlame, position, 0);
OA_ASSERT_OFFSET(DamageFlame, cursor, 12);
OA_ASSERT_OFFSET(DamageFlame, life, 24);

OA_ASSERT_SIZE(FlameEmitter, 24);
OA_ASSERT_OFFSET(FlameEmitter, list, 0);
OA_ASSERT_OFFSET(FlameEmitter, kind, 20);

OA_ASSERT_SIZE(ParticleVertex, 32);
OA_ASSERT_OFFSET(ParticleVertex, x, 0);
OA_ASSERT_OFFSET(ParticleVertex, y, 4);
OA_ASSERT_OFFSET(ParticleVertex, depth, 8);
OA_ASSERT_OFFSET(ParticleVertex, reciprocal_w, 12);
OA_ASSERT_OFFSET(ParticleVertex, colour, 16);
OA_ASSERT_OFFSET(ParticleVertex, specular, 20);
OA_ASSERT_OFFSET(ParticleVertex, u, 24);
OA_ASSERT_OFFSET(ParticleVertex, v, 28);

OA_ASSERT_SIZE(SprayEmitter, 44);
OA_ASSERT_OFFSET(SprayEmitter, list, 0);
OA_ASSERT_OFFSET(SprayEmitter, cap_high, 20);
OA_ASSERT_OFFSET(SprayEmitter, reserved, 21);
OA_ASSERT_OFFSET(SprayEmitter, vertex_begin, 24);
OA_ASSERT_OFFSET(SprayEmitter, vertex_end, 28);
OA_ASSERT_OFFSET(SprayEmitter, vertex_limit, 32);
OA_ASSERT_OFFSET(SprayEmitter, palette, 36);
OA_ASSERT_OFFSET(SprayEmitter, colour_count, 40);

OA_ASSERT_SIZE(ParticleNode<FlameParticle>, 44);
OA_ASSERT_OFFSET(ParticleNode<FlameParticle>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<FlameParticle>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<FlameParticle>, particle, 8);

OA_ASSERT_SIZE(ParticleNode<SprayParticle>, 48);
OA_ASSERT_OFFSET(ParticleNode<SprayParticle>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<SprayParticle>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<SprayParticle>, particle, 8);

OA_ASSERT_SIZE(ParticleNode<DamageFlame>, 36);
OA_ASSERT_OFFSET(ParticleNode<DamageFlame>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<DamageFlame>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<DamageFlame>, particle, 8);

/// Decrements the remaining life and moves the flame if it survives.
///
/// @param[in,out] particle flame to advance by one tick
/// @return whether the flame remains alive
bool render_step_particle_life(FlameParticle& particle);

/// Draws a visible flame at the frame selected by its elapsed lifetime.
///
/// @param game view origin and flame pictures
/// @param clip inclusive playfield rectangle in pixels
/// @param particle moving flame
/// @param hooks view sequence lookup and scene draw, both required for a visible particle
void render_draw_flame_sprite(
    const KingdomsGame& game,
    Rect32 clip,
    const FlameParticle& particle,
    const view::SpriteHooks& hooks
);

/// Starts a moving flame with a full lifetime.
///
/// @param[out] particle flame to initialize
/// @param position world position in 16.16 units
/// @param velocity displacement per tick in 16.16 units
/// @param life lifetime in ticks
/// @param kind flame picture selector
/// @return the initialized flame
FlameParticle& render_fill_particle_record(
    FlameParticle& particle, CellPoint position, CellPoint velocity, int32_t life, int32_t kind
);

/// Appends identical flames up to the emitter cap.
///
/// @param[in,out] emitter flame kind and live list
/// @param[in,out] store ring and free slots
/// @param count number requested
/// @param position starting position in 16.16 units
/// @param velocity displacement per tick in 16.16 units
/// @param life lifetime in ticks
void render_splice_particle_records(
    FlameEmitter& emitter,
    ParticleStore<FlameParticle>& store,
    uint32_t count,
    CellPoint position,
    CellPoint velocity,
    int32_t life
);

/// Sets the motion, fade colour and countdown of a wake pixel.
///
/// @param[in,out] pixel wake pixel, retaining its screen coordinates
/// @param position starting position in 16.16 units
/// @param velocity displacement per tick in 16.16 units
/// @param stage initial colour index, zero through five
/// @param period ticks per fade stage
/// @return the initialized wake pixel
sim::map::WaterDroplet& render_init_effect_node(
    sim::map::WaterDroplet& pixel,
    CellPoint position,
    CellPoint velocity,
    int32_t stage,
    int32_t period
);

/// The same ring is advanced by the map and submitted to the view.
using WakeStore = ParticleStore<sim::map::WaterDroplet, sim::map::SprayNode>;

/// Appends a batch of wake pixels up to the emitter's capacity.
/// @param[in,out] list live wake and its sentinel
/// @param[in,out] store bounded pixel nodes
/// @param[in,out] seed random stream used for the three offsets of each pixel
/// @param count requested number of pixels
/// @param from origin in 16.16 units
/// @param to end of the segment in 16.16 units
/// @param period ticks per fade stage
void render_spawn_nodes_along_segment(
    ParticleChain& list,
    WakeStore& store,
    uint32_t& seed,
    uint32_t count,
    CellPoint from,
    CellPoint to,
    int32_t period
);

/// Draws a visible puff with steam taking priority over either smoke kind.
///
/// @param game view origin and smoke pictures
/// @param clip inclusive playfield rectangle in pixels
/// @param particle puff and its current frame
/// @param hooks view sequence lookup and scene draw, both required for a visible particle
void render_draw_smoke_sprite(
    const KingdomsGame& game, Rect32 clip, const SmokePuff& particle, const view::SpriteHooks& hooks
);

/// Advances a drop, applies gravity and leaves a spot when it lands above sea level.
///
/// @param game gravity, sea level and plot dimensions
/// @param plots terrain in row order
/// @param[in,out] particle falling drop
/// @param[in,out] splashes ground spot list
/// @param[in,out] store slots for the ground spots
/// @return whether the drop is still airborne
bool render_step_falling_particle(
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> plots,
    SprayParticle& particle,
    ParticleChain& splashes,
    ParticleStore<SplashParticle>& store
);

/// Sets a drop's motion and colour before projection.
///
/// @param[in,out] particle drop, retaining its screen coordinates
/// @param position starting position in 16.16 units
/// @param velocity displacement per tick in 16.16 units
/// @param colour packed vertex colour
/// @return the initialized drop
SprayParticle& render_store_two_vectors(
    SprayParticle& particle, CellPoint position, CellPoint velocity, uint32_t colour
);

/// Scatters drops using four draws per drop in colour, heading, speed and rise order.
///
/// @param[in,out] emitter live drops and colour list
/// @param[in,out] store drop slots and palette
/// @param[in,out] seed random stream state
/// @param count number requested
/// @param position starting position in 16.16 units
void render_emit_on_random_heading(
    SprayEmitter& emitter, SprayStore& store, uint32_t& seed, uint32_t count, CellPoint position
);

/// Scatters drops along one direction with a separate random offset on each axis.
///
/// @param[in,out] emitter live drops and colour list
/// @param[in,out] store drop slots and palette
/// @param[in,out] seed random stream state
/// @param count number requested
/// @param position starting position in 16.16 units
/// @param direction base velocity in 16.16 units per tick
void render_emit_scaled_heading(
    SprayEmitter& emitter,
    SprayStore& store,
    uint32_t& seed,
    uint32_t count,
    CellPoint position,
    CellPoint direction
);

/// Places a spot at the point of impact.
///
/// @param[in,out] particle spot, retaining its projection
/// @param position impact point in 16.16 units
/// @param colour packed vertex colour
/// @return the initialized spot
SplashParticle&
render_init_splash_particle(SplashParticle& particle, CellPoint position, uint32_t colour);

/// Removes oldest spots until the entire new batch fits, then appends it.
///
/// @param[in,out] list capped spot list
/// @param[in,out] store spot slots
/// @param count number of new spots, at most the cap
/// @param position impact point in 16.16 units
/// @param colour packed vertex colour
void render_drop_oldest_particles(
    ParticleChain& list,
    ParticleStore<SplashParticle>& store,
    uint32_t count,
    CellPoint position,
    uint32_t colour
);

/// One-based sequences in a single archive or across the match cache.
struct ParticleSequences {
    std::span<const oa::formats::gaf::Sequence> frames{};
    data::defs_effects::AnimationCache* cache{};

    ParticleSequences() = default;

    /// Use decoded sequences in slot order.
    /// @param source contiguous sequence storage
    template <size_t N>
    ParticleSequences(const std::array<oa::formats::gaf::Sequence, N>& source) : frames(source) {}

    /// Use the live archive slots without copying their textures.
    /// @param source match animation cache
    explicit ParticleSequences(data::defs_effects::AnimationCache& source) : cache(&source) {}
};

/// Append smoke puffs up to the emitter cap. Each accepted puff draws once.
/// @param[in,out] emitter live ring
/// @param[in,out] store nodes and free list
/// @param game smoke and steam sequence slots
/// @param sequences parsed sequences in slot order
/// @param[in,out] seed runtime random stream
/// @param count requested puffs
/// @param position world position in 16.16 units
/// @param period initial frame delay, zero selects eight ticks
/// @param kind nonzero for dark smoke
/// @param steam nonzero for steam, overriding the smoke kind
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
);

/// Ticks a damage flame unless its life expires first.
///
/// @param[in,out] particle flame and its animation cursor
/// @param sequences parsed sequences in one-based slot order
/// @return whether both the flame and the animation remain active
bool render_step_particle_transform(DamageFlame& particle, ParticleSequences sequences);

/// Starts a damage flame at the first frame.
///
/// @param[in,out] particle flame and its animation cursor
/// @param position world position in 16.16 units
/// @param sequence one-based sequence slot
/// @param sequences parsed animations
/// @return the initialized flame
DamageFlame& render_init_spray_particle(
    DamageFlame& particle, CellPoint position, oa_ref32 sequence, ParticleSequences sequences
);

/// Supplies the small, medium and large flame pools. Each pool's entries slot
/// starts a run of one-based sequence references in the shared entry list.
struct DamageFlamePools {
    KingdomsDamageFlamePool pools[3]{};
    std::span<const KingdomsDamageFlame> entries{};
    ParticleSequences sequences{};
};

/// Appends damage flames with one random sequence choice per flame.
///
/// @param[in,out] list capped flame list
/// @param[in,out] store flame slots
/// @param[in,out] seed random stream state
/// @param count number requested
/// @param position world point in 16.16 units
/// @param variant small, medium or large pool index
/// @param choices variant pools and their animations
void render_spawn_spray_variants(
    ParticleChain& list,
    ParticleStore<DamageFlame>& store,
    uint32_t& seed,
    uint32_t count,
    CellPoint position,
    uint32_t variant,
    const DamageFlamePools& choices
);

struct CircleParticle;

/// Starts one moving picture of a spell ring.
///
/// @param[out] particle picture and motion state
/// @param position initial world point in 16.16 units
/// @param velocity change in world position per tick in 16.16 units
/// @param life initial and remaining lifetime in ticks
/// @param sequence animation to draw
/// @return the initialized particle
CircleParticle& render_start_circle(
    CircleParticle& particle,
    CellPoint position,
    CellPoint velocity,
    int32_t life,
    oa_ref32 sequence
);

/// Spreads a spell ring evenly over the slots left in its emitter.
///
/// @param[in,out] list live particles and their limit
/// @param[in,out] store nodes for all rings of this spell and their sentinel
/// @param[in,out] seed random state advanced once per new picture
/// @param count particles requested for this ring
/// @param position centre of the ring in 16.16 world units
/// @param life lifetime of each picture in ticks
/// @param speed radial speed per tick in 16.16 world units
/// @param pictures animation choices for each particle
void render_emit_circle(
    ParticleChain& list,
    ParticleStore<CircleParticle>& store,
    uint32_t& seed,
    uint32_t count,
    CellPoint position,
    int32_t life,
    int32_t speed,
    std::span<const oa_ref32> pictures
);

/// Names this unit's routines that have no body yet.
///
/// @return those names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_render_effects_05() noexcept;

} // namespace oa::kingdoms::present::effects

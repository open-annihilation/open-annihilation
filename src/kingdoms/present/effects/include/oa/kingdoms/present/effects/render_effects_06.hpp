// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Airborne particles, point draws and animated effect textures.
#pragma once

#include "oa/kingdoms/present/core/render_core_03.hpp"
#include "oa/kingdoms/present/effects/render_effects_03.hpp"
#include "oa/kingdoms/present/effects/render_effects_04.hpp"
#include "oa/kingdoms/present/effects/render_effects_05.hpp"
#include "oa/sim/sprite_animation.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/base/geometry.hpp"

#include <array>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::present::effects {

/// Names this unit's routines that have no body yet.
///
/// @return those names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_render_effects_06() noexcept;

using sim::map::CellPoint;
using sim::map::TerrainVertex;

#pragma pack(push, 1)

struct HailParticle {
    CellPoint position{};
    CellPoint velocity{};
    KingdomsFeatureCursor animation{};
    int32_t landing{};
    uint32_t next_smoke{};
    int32_t interval{};
};

struct CircleParticle {
    CellPoint position{};
    CellPoint velocity{};
    oa_ref32 sequence{};
    int32_t life{};
    int32_t total{};
};

struct ListParticle {
    uint8_t before_position[20]{};
    CellPoint position{};
    KingdomsFeatureCursor animation{};
};

/// Position, intensity and their per-tick changes in 24.8 units.
struct GridParticle {
    int32_t x{};
    int32_t y{};
    int32_t intensity{};
    int32_t dx{};
    int32_t dy{};
    int32_t fade{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(HailParticle, 48);
OA_ASSERT_OFFSET(HailParticle, position, 0);
OA_ASSERT_OFFSET(HailParticle, velocity, 12);
OA_ASSERT_OFFSET(HailParticle, animation, 24);
OA_ASSERT_OFFSET(HailParticle, landing, 36);
OA_ASSERT_OFFSET(HailParticle, next_smoke, 40);
OA_ASSERT_OFFSET(HailParticle, interval, 44);
OA_ASSERT_SIZE(CircleParticle, 36);
OA_ASSERT_OFFSET(CircleParticle, position, 0);
OA_ASSERT_OFFSET(CircleParticle, velocity, 12);
OA_ASSERT_OFFSET(CircleParticle, sequence, 24);
OA_ASSERT_OFFSET(CircleParticle, life, 28);
OA_ASSERT_OFFSET(CircleParticle, total, 32);
OA_ASSERT_SIZE(ListParticle, 44);
OA_ASSERT_OFFSET(ListParticle, before_position, 0);
OA_ASSERT_OFFSET(ListParticle, position, 20);
OA_ASSERT_OFFSET(ListParticle, animation, 32);
OA_ASSERT_SIZE(GridParticle, 24);
OA_ASSERT_OFFSET(GridParticle, x, 0);
OA_ASSERT_OFFSET(GridParticle, y, 4);
OA_ASSERT_OFFSET(GridParticle, intensity, 8);
OA_ASSERT_OFFSET(GridParticle, dx, 12);
OA_ASSERT_OFFSET(GridParticle, dy, 16);
OA_ASSERT_OFFSET(GridParticle, fade, 20);
OA_ASSERT_SIZE(ParticleNode<HailParticle>, 56);
OA_ASSERT_OFFSET(ParticleNode<HailParticle>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<HailParticle>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<HailParticle>, particle, 8);
OA_ASSERT_SIZE(ParticleNode<ListParticle>, 52);
OA_ASSERT_OFFSET(ParticleNode<ListParticle>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<ListParticle>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<ListParticle>, particle, 8);
OA_ASSERT_SIZE(ParticleNode<GridParticle>, 32);
OA_ASSERT_OFFSET(ParticleNode<GridParticle>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<GridParticle>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<GridParticle>, particle, 8);
OA_ASSERT_SIZE(ParticleNode<SprayParticle>, 48);
OA_ASSERT_OFFSET(ParticleNode<SprayParticle>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<SprayParticle>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<SprayParticle>, particle, 8);
OA_ASSERT_SIZE(ParticleNode<SplashParticle>, 36);
OA_ASSERT_OFFSET(ParticleNode<SplashParticle>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<SplashParticle>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<SplashParticle>, particle, 8);

/// The emitter supplies one sentinel and up to cap particles in a contiguous range.
/// Reclaimed slots are held separately so removing a node preserves its payload.
template <class T>
struct ParticleRange {
    oa_ref32 base{};
    std::span<ParticleNode<T>> nodes{};
    uint32_t used{};
    std::span<oa_ref32> recycled{};
    uint32_t available{};
};

/// A sequence and its reference in the owner's picture table.
struct ParticleSequence {
    oa_ref32 ref{};
    const formats::gaf::Sequence* frames{};
};

/// Space for one packed emitter of any of the three types.
struct TextureEmitterSlot {
    std::array<std::byte, sizeof(KingdomsEmitterSpray)> storage{};
};

static_assert(sizeof(KingdomsEmitterLightning) <= sizeof(TextureEmitterSlot));
static_assert(sizeof(KingdomsEmitterBurst) <= sizeof(TextureEmitterSlot));

/// Native resources for a single effect. The owner assigns the reference ranges
/// before construction. Each copy owns as many emitter slots as its source uses.
struct EffectStore {
    oa_ref32 self{};
    oa_ref32 name_ref{};
    oa_ref32 emitters_ref{};
    /// References identify slots in the owner's table, one reference word apart.
    oa_ref32 first_emitter{};
    std::span<TextureEmitterSlot> records{};
    oa_ref32 grid_ref{};
    oa_ref32 pixels_ref{};
    ParticleRange<GridParticle> particles{};
    std::string name{};
    std::unique_ptr<oa_ref32[]> emitters{};
    std::unique_ptr<uint8_t[]> grid{};
    std::unique_ptr<uint16_t[]> pixels{};
};

/// Operations on other emitters and the view. A missing operation is fatal when used.
struct ParticleHooks {
    /// Owner of the world emitters.
    void* context{};
    /// Adds puffs to the named emitter at a world point with period, kind and steam.
    void (*smoke)(void*, oa_ref32, uint32_t, const CellPoint&, int32_t, uint8_t, uint8_t){};
    /// Destroys the named emitter and releases it when the low bit is set.
    void (*destroy)(void*, oa_ref32, uint32_t){};
    /// Advances the smoke list and returns its live flag in the low byte.
    uint8_t (*step)(void*, oa_ref32){};
    /// Steps the named emitter's countdown, reloading its rate when due.
    /// Returns the due flag in the low byte.
    uint8_t (*due)(void*, oa_ref32, int32_t rate, int32_t& countdown){};
    /// Sets a burst particle's position and velocity, leaving intensity and fade alone.
    void (*emit_burst)(void*, const KingdomsEmitterBurst&, GridParticle&){};
    core::PictureHooks picture{};
};

/// Releases all three damage-flame picture lists and clears their counts.
/// @param[in,out] state global spray resources
void render_free_spray_variant_tables(SprayState& state);

/// Destroys the splash emitter, the smoke emitter and then the damage-flame pictures.
/// @param[in,out] state global spray resources
/// @param hooks emitter operations
void render_destroy_smoke_and_spray_emitters(SprayState& state, const ParticleHooks& hooks);

/// Steps the current smoke list.
/// @param state global smoke emitter
/// @param hooks emitter operations
/// @return whether any smoke remains
[[nodiscard]] bool render_step_smoke_emitter(const SprayState& state, const ParticleHooks& hooks);

/// Advances a circle point and consumes one tick of life.
/// @param[in,out] particle moving point
/// @return whether the point still has positive life
[[nodiscard]] bool render_add_particle_velocity(CircleParticle& particle);

/// Starts a hail animation on frame zero.
/// @param[in,out] particle destination retaining its smoke deadline for negative intervals
/// @param position world point in 16.16 units
/// @param velocity displacement per tick in 16.16 units
/// @param sequence picture sequence
/// @param landing impact class
/// @param interval ticks between puffs
/// @param game current simulation clock
/// @return the initialised particle
HailParticle& render_init_particle_animation(
    HailParticle& particle,
    CellPoint position,
    CellPoint velocity,
    ParticleSequence sequence,
    int32_t landing,
    int32_t interval,
    const KingdomsGame& game
);

/// Advances hail, striking the ground or advancing the picture and releasing smoke.
/// @param[in,out] particle moving point
/// @param[in,out] world match clock, terrain, gravity and impact manager
/// @param plots terrain cells
/// @param frames resolved animation sequence
/// @param state global smoke emitter
/// @param hooks world effect operations
/// @return whether the point is airborne
/// @quirk Ground contact keeps the fractional part of the height.
[[nodiscard]] bool render_step_particle_gravity(
    HailParticle& particle,
    WorldEffects& world,
    std::span<const sim::map::MapPlot> plots,
    const formats::gaf::Sequence& frames,
    const SprayState& state,
    const ParticleHooks& hooks
);

/// Appends hail with fixed position and velocity offsets until the emitter fills.
/// @param[in,out] emitter capped hail list
/// @param[in,out] store hail nodes
/// @param count requested particles
/// @param point origin in 16.16 units
/// @param sequence picture sequence
/// @param landing impact class
/// @param interval ticks between puffs
/// @param game current simulation clock
void render_spawn_velocity_burst(
    ParticleEmitter& emitter,
    ParticleRange<HailParticle>& store,
    uint32_t count,
    const CellPoint& point,
    ParticleSequence sequence,
    int32_t landing,
    int32_t interval,
    const KingdomsGame& game
);

/// Binds a stationary particle to frame zero at a world position.
/// @param[in,out] particle destination retaining its leading fields
/// @param point world position in 16.16 units
/// @param sequence picture sequence
/// @return the initialised particle
ListParticle&
render_init_list_particle(ListParticle& particle, CellPoint point, ParticleSequence sequence);

/// Advances a stationary particle's animation.
/// @param[in,out] particle animated point
/// @param frames resolved picture sequence
/// @return whether the sequence is still playing
[[nodiscard]] bool
render_xform_and_flag(ListParticle& particle, const formats::gaf::Sequence& frames);

/// Appends stationary particles until the emitter fills.
/// @param[in,out] emitter capped list
/// @param[in,out] store particle nodes
/// @param count requested particles
/// @param point world position in 16.16 units
/// @param sequence picture sequence
void render_fill_emitter_to_cap(
    ParticleEmitter& emitter,
    ParticleRange<ListParticle>& store,
    uint32_t count,
    const CellPoint& point,
    ParticleSequence sequence
);

/// Advances every drop of a spray in list order and returns each landed drop
/// to the front of the free chain.
/// @param[in,out] emitter live drops and their count
/// @param[in,out] store drop slots and their free chain
/// @param game gravity, sea level and plot dimensions
/// @param plots terrain in row order
/// @param[in,out] splashes ground spot list receiving drops that land above the sea
/// @param[in,out] spots slots for the ground spots
/// @return whether any drop is still falling
[[nodiscard]] bool render_step_spray_freelist(
    SprayEmitter& emitter,
    SprayStore& store,
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> plots,
    ParticleChain& splashes,
    ParticleStore<SplashParticle>& spots
);

/// Who is told where the points of a batch are in the world. A frame that is
/// recorded keeps a drawn point's place beside its pixel.
struct PointPlaces {
    void* context{};
    /// Receives the place of each point that is in view, in the order of the
    /// batch's vertices and before the batch is drawn. Optional.
    void (*add)(void* context, const CellPoint& position){};
};

/// Draws falling spray as points in list order.
/// @param emitter capped list
/// @param[in,out] store particles receiving screen coordinates
/// @param[out] vertices scratch space for all live points
/// @param game camera origin in pixels
/// @param clip inclusive playfield rectangle
/// @param picture renderer operations
/// @param places told where each drawn point is in the world
void render_draw_spray_particles(
    const ParticleChain& emitter,
    ParticleStore<SprayParticle>& store,
    std::span<TerrainVertex> vertices,
    const KingdomsGame& game,
    Rect32 clip,
    const core::PictureHooks& picture,
    const PointPlaces& places = {}
);

/// Draws visible splashes as points in list order.
/// @param emitter capped list
/// @param[in,out] store particles receiving screen coordinates
/// @param[out] vertices scratch space for all live points
/// @param game camera origin in pixels
/// @param clip inclusive playfield rectangle
/// @param picture renderer operations
/// @param places told where each drawn point is in the world
void render_draw_visible_particles(
    const ParticleChain& emitter,
    ParticleStore<SplashParticle>& store,
    std::span<TerrainVertex> vertices,
    const KingdomsGame& game,
    Rect32 clip,
    const core::PictureHooks& picture,
    const PointPlaces& places = {}
);

/// Samples the horizontal then vertical velocity of a spray particle.
/// @param emitter position and velocity ranges in 24.8 units
/// @param[in,out] particle destination retaining its intensity and fade speed
void render_sample_two_ranges(const KingdomsEmitterSpray& emitter, GridParticle& particle);

/// Subdivides a lightning segment, writing displaced midpoints left half first.
/// @param effect dimensions of the owning texture
/// @param[in,out] grid intensity bytes in row order
/// @param x first column
/// @param y first row
/// @param value first intensity
/// @param end_x last column
/// @param end_y last row
/// @param end_value last intensity
/// @param depth displacement radius in cells
void render_displace_midpoint_grid(
    const KingdomsEffect& effect,
    std::span<uint8_t> grid,
    int32_t x,
    int32_t y,
    int32_t value,
    int32_t end_x,
    int32_t end_y,
    int32_t end_value,
    int32_t depth
);

/// Stamps lightning and places a stationary particle at its origin.
/// @param emitter line endpoints and fade flag
/// @param effect owning texture with start intensity
/// @param[in,out] grid intensity bytes in row order
/// @param[in,out] particle destination retaining its intensity and fade speed
/// @quirk The end with greater X fades even when it is the origin.
void render_stamp_effect_line(
    const KingdomsEmitterLightning& emitter,
    const KingdomsEffect& effect,
    std::span<uint8_t> grid,
    GridParticle& particle
);

/// Releases a live palette texture under the renderer lock.
/// @param[in,out] effect owner of the texture handle
/// @param picture renderer operations
void render_release_effect_texture(KingdomsEffect& effect, const core::PictureHooks& picture);

/// Applies colour keys in order and replaces the texture only on success.
/// @param[in,out] effect owner of the palette
/// @param block palette section or null
/// @param picture renderer operations
/// @return whether every key was accepted and the texture rebuilt
/// @quirk An invalid key leaves earlier palette writes in place.
[[nodiscard]] bool render_read_effect_color_keys(
    KingdomsEffect& effect, const formats::tdf::Block* block, const core::PictureHooks& picture
);

/// Creates an empty effect with a clear palette and a circular particle list.
/// @param[out] effect destination effect
/// @param[in,out] store owner of the particle nodes
/// @param picture renderer operations
/// @return the initialised effect
KingdomsEffect& render_construct_capped_effect(
    KingdomsEffect& effect, EffectStore& store, const core::PictureHooks& picture
);

/// Copies an effect definition into a fresh texture with no live particles.
/// @param[out] effect destination effect
/// @param[in,out] store destination resources with one unused slot per source emitter
/// @param source original effect
/// @param original original resources with resolved emitter records
/// @param hooks emitter and renderer operations
/// @return the new effect
KingdomsEffect& render_copy_effect(
    KingdomsEffect& effect,
    EffectStore& store,
    const KingdomsEffect& source,
    const EffectStore& original,
    const ParticleHooks& hooks
);

/// Destroys emitters, surfaces, particles and the palette, leaving the effect record.
/// @param[in,out] effect effect being retired
/// @param[in,out] store resources owned by the effect
/// @param hooks emitter and renderer operations
void render_destroy_effect(KingdomsEffect& effect, EffectStore& store, const ParticleHooks& hooks);

/// Steps particles, diffuses the grid in place, stamps live points and refreshes the surface.
/// @param[in,out] effect texture and particle list
/// @param[in,out] store resources owned by the effect
/// @param refill whether to visit due emitters up to the cap
/// @param hooks emitter and renderer operations
/// @return whether any particles remain at refresh time
[[nodiscard]] bool render_diffuse_particle_grid(
    KingdomsEffect& effect, EffectStore& store, uint8_t refill, const ParticleHooks& hooks
);

} // namespace oa::kingdoms::present::effects

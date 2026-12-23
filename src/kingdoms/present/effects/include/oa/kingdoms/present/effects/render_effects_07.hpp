// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Model emitters, particle drawing and lightning.
#pragma once

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/kingdoms/present/core/render_core_05.hpp"
#include "oa/kingdoms/present/effects/render_effects_06.hpp"
#include "oa/kingdoms/present/view/projection.hpp"

#include <array>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::effects {

#pragma pack(push, 1)

/// Circular links, including the sentinel.
struct ParticleLinks {
    oa_ref32 next{};
    oa_ref32 previous{};
};

OA_ASSERT_SIZE(ParticleLinks, 0x8);
OA_ASSERT_OFFSET(ParticleLinks, next, 0x0);
OA_ASSERT_OFFSET(ParticleLinks, previous, 0x4);

/// An emitter with a reserved point buffer. Drawing leaves the logical end unchanged.
struct WakeEmitter {
    ParticleChain list{};
    uint8_t owner_tag{};
    uint8_t padding[3]{};
    oa_ref32 begin{};
    oa_ref32 end{};
    oa_ref32 capacity_end{};
};

OA_ASSERT_SIZE(WakeEmitter, 0x24);
OA_ASSERT_OFFSET(WakeEmitter, list, 0x0);
OA_ASSERT_OFFSET(WakeEmitter, owner_tag, 0x14);
OA_ASSERT_OFFSET(WakeEmitter, padding, 0x15);
OA_ASSERT_OFFSET(WakeEmitter, begin, 0x18);
OA_ASSERT_OFFSET(WakeEmitter, end, 0x1c);
OA_ASSERT_OFFSET(WakeEmitter, capacity_end, 0x20);

/// A drifting puff with its frame and delay in ticks.
struct SteamPuff {
    oa_ref32 sequence{};
    KingdomsPoint position{};
    int32_t last_frame{};
    int32_t frame{};
    int32_t hold{};
    int32_t remaining{};
};

OA_ASSERT_SIZE(SteamPuff, 0x20);
OA_ASSERT_OFFSET(SteamPuff, sequence, 0x0);
OA_ASSERT_OFFSET(SteamPuff, position, 0x4);
OA_ASSERT_OFFSET(SteamPuff, last_frame, 0x10);
OA_ASSERT_OFFSET(SteamPuff, frame, 0x14);
OA_ASSERT_OFFSET(SteamPuff, hold, 0x18);
OA_ASSERT_OFFSET(SteamPuff, remaining, 0x1c);

#pragma pack(pop)

OA_ASSERT_SIZE(ParticleNode<CircleParticle>, 0x2c);
OA_ASSERT_OFFSET(ParticleNode<CircleParticle>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<CircleParticle>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<CircleParticle>, particle, 8);

/// The model owner supplies one slot and sentinel per emitter kind.
/// A zero slot means that no emitter could be allocated.
template <class Emitter>
struct EmitterSlot {
    oa_ref32 reference{};
    oa_ref32 operations{};
    oa_ref32 head{};
    Emitter emitter{};
    ParticleLinks sentinel{};
};

/// The model's wake holds at most 100 particles, with one vertex per live particle.
struct WakeStorage {
    EmitterSlot<WakeEmitter> slot{};
    oa_ref32 owner{};
    oa_ref32 buffer{};
    std::array<ParticleVertex, 100> vertices{};
};

/// The shared emitter serves positions without an owning model.
struct SmokeStorage {
    EmitterSlot<ParticleChain> slot{};
    oa_ref32 shared{};
};

/// The model's transformer and the destinations of its script effects.
struct PieceEffectHooks {
    void* context{};
    int32_t (*visible)(void*, const KingdomsPlayer&, const KingdomsUnit&){};
    /// Refreshes the whole model before returning the requested live piece.
    const KingdomsModelPiece& (*transform)(void*, const KingdomsUnit&, uint32_t){};
    /// Resolves the first two transformed points of the selected piece.
    const KingdomsPoint* (*vertices)(void*, oa_ref32){};
    void (*flame)(void*, const KingdomsPoint&, const KingdomsPoint&, int32_t, int32_t, int32_t){};
    void (*wake)(
        void*, const KingdomsPoint&, const KingdomsPoint&, int32_t, KingdomsModelObject&
    ){};
    void (*smoke)(void*, const KingdomsPoint&, KingdomsModelObject&){};
    void (*dark)(void*, const KingdomsPoint&, KingdomsModelObject&){};
    void (*steam)(void*, const KingdomsPoint&, KingdomsModelObject&){};
    void (*bubbles)(void*, const KingdomsPoint&, const KingdomsPoint&, int32_t, int32_t){};
    void (*damage)(void*, const KingdomsPoint&, int32_t, KingdomsModelObject&){};
    void (*picture)(void*, const KingdomsPoint&, oa_ref32){};
};

/// Sends a visible script piece's effect to its model emitter or the world.
/// @param game viewing seat, sea level and picture references
/// @param unit live owner of the script
/// @param[in,out] model the unit's current model
/// @param piece index in script order
/// @param code effect requested by the script
/// @param hooks model access and effect submission
void render_emit_piece_fx(
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    KingdomsModelObject& model,
    uint32_t piece,
    int32_t code,
    const PieceEffectHooks& hooks
);

/// Particle insertion. A missing operation ends the program on use.
struct ParticleSpawnHooks {
    void* context{};
    /// Adds up to count nodes to the referenced wake, with life in ticks. No result.
    void (*wake)(void*, oa_ref32, uint32_t, const KingdomsPoint&, const KingdomsPoint&, int32_t){};
    /// Adds puffs to the referenced emitter with hold in ticks and the smoke and steam selectors.
    void (*smoke)(void*, oa_ref32, uint32_t, const KingdomsPoint&, int32_t, bool, bool){};
    /// Adds damage flames to the model's own list using the selected size.
    void (*damage)(void*, oa_ref32, uint32_t, const KingdomsPoint&, int32_t){};
};

/// Attach the model's first damage emitter on demand and request one flame.
/// @param point world position from the model piece
/// @param variant small, medium or large
/// @param[in,out] owner model that retains the emitter
/// @param[in,out] slot reserved list and head for this model
/// @param hooks particle insertion service
void render_emit_damage_flame(
    const KingdomsPoint& point,
    int32_t variant,
    KingdomsModelObject& owner,
    EmitterSlot<ParticleChain>& slot,
    const ParticleSpawnHooks& hooks
);

/// Attach a moving flame after the timed launch has established the start tick.
/// @param[in,out] shot receives the deadline and the emitter reference
/// @param behavior duration and picture variant
/// @param[in,out] slot reserved emitter and list head, or a zero reference on allocation failure
void render_attach_flame(
    KingdomsShot& shot, const KingdomsFlameWeapon& behavior, EmitterSlot<FlameEmitter>& slot
);

/// Advance all the moving flames and recycle those whose lifetime ends.
/// @param[in,out] list active particle chain
/// @param[in,out] store particle storage shared by all moving flames
/// @return whether any particles remain
bool render_reap_life_particles(ParticleChain& list, ParticleStore<FlameParticle>& store);

/// Return every moving flame and the sentinel to the pool.
/// @param[in,out] list attached emitter
/// @param[in,out] store one-based node storage
/// @param flags bit zero requests storage release
/// @param base_methods inactive emitter operations
/// @return whether to release the emitter storage
bool render_release_flames(
    ParticleChain& list, ParticleStore<FlameParticle>& store, uint8_t flags, oa_ref32 base_methods
);

/// Advance this model's fires and recycle spent particles.
/// @param[in,out] list attached emitter
/// @param[in,out] store one-based node storage
/// @param sequences flame pictures
/// @return whether any particles remain
bool render_step_damage_flames(
    ParticleChain& list, ParticleStore<DamageFlame>& store, ParticleSequences sequences
);

/// Return the model's flames and their list head to the free list.
/// @param[in,out] list attached emitter
/// @param[in,out] store one-based node storage
/// @param flags bit zero requests storage release
/// @param base_methods inactive emitter operations
/// @return whether to release the emitter storage
bool render_release_damage_flames(
    ParticleChain& list, ParticleStore<DamageFlame>& store, uint8_t flags, oa_ref32 base_methods
);

/// Draw lock and device operations. Each missing operation ends the program on use.
struct ParticleDrawHooks {
    void* context{};
    /// Returns the current lock holder.
    oa_ref32 (*holder)(void*){};
    /// Enters the holder, increasing its nesting count, and returns its device.
    oa_ref32 (*enter)(void*, oa_ref32){};
    /// Decreases the holder's nesting count and leaves the lock.
    void (*leave)(void*, oa_ref32){};
    /// Selects the device state and value for drawing points.
    void (*mode)(void*, oa_ref32, uint32_t, uint32_t){};
    /// Draws the given primitive on the device, reading vertices in order.
    void (*submit)(void*, oa_ref32, uint32_t, std::span<const ParticleVertex>){};
    /// Told where each point of a batch is in the world, before `submit`.
    PointPlaces places{};
};

/// Camera and frame access for projected particles.
struct ParticleView {
    const KingdomsGame& game;
    Rect32 clip{};
    view::SpriteHooks sprites{};
};

struct SteamHooks {
    void* context{};
    /// Finds the sequence's indexed picture, null outside its range. Missing lookup is fatal.
    const core::Picture* (*frame)(void*, oa_ref32, int32_t){};
};

/// Starts the model's wake if needed and adds one particle along the segment.
///
/// @param from starting point in 16.16 units
/// @param to end point in 16.16 units
/// @param life particle life in ticks
/// @param[in,out] owner model carrying the wake reference
/// @param[in,out] storage backing for this model's wake
/// @param hooks particle insertion
/// @quirk Even a failed allocation forwards the request with a null emitter.
void render_make_fx_list(
    const KingdomsPoint& from,
    const KingdomsPoint& to,
    int32_t life,
    KingdomsModelObject& owner,
    WakeStorage& storage,
    const ParticleSpawnHooks& hooks
);

/// Accepts the underwater bubble request without drawing bubbles.
///
/// @quirk The two points, lifetime and layer have no effect.
void render_submerged_bubbles(const KingdomsPoint&, const KingdomsPoint&, int32_t, int32_t);

/// Emits one large smoke puff, starting the model's emitter if needed.
///
/// @param point position in 16.16 units
/// @param[in,out] owner model carrying the emitter reference, null for shared smoke
/// @param[in,out] storage backing for this model and the shared emitter reference
/// @param hooks particle insertion
void render_construct_particle_emitter(
    const KingdomsPoint& point,
    KingdomsModelObject* owner,
    SmokeStorage& storage,
    const ParticleSpawnHooks& hooks
);

/// Emits one dark smoke puff, starting the model's emitter if needed.
///
/// @param point position in 16.16 units
/// @param[in,out] owner model carrying the emitter reference, null for shared smoke
/// @param[in,out] storage backing for this model and the shared emitter reference
/// @param hooks particle insertion
void render_emit_dark_smoke(
    const KingdomsPoint& point,
    KingdomsModelObject* owner,
    SmokeStorage& storage,
    const ParticleSpawnHooks& hooks
);

/// Emits one steam puff, starting the model's emitter if needed.
///
/// @param point position in 16.16 units
/// @param[in,out] owner model carrying the emitter reference, null for shared smoke
/// @param[in,out] storage backing for this model and the shared emitter reference
/// @param hooks particle insertion
void render_emit_steam(
    const KingdomsPoint& point,
    KingdomsModelObject* owner,
    SmokeStorage& storage,
    const ParticleSpawnHooks& hooks
);

/// Projects the wake and submits a compact list of visible points under the draw lock.
///
/// @param[in,out] storage emitter and the buffer to receive visible vertices
/// @param[in,out] nodes spray pool indexed from zero, with the sentinel links in storage
/// @param camera view origin and inclusive clip
/// @param hooks locking and device operations
void render_submit_point_batch(
    WakeStorage& storage,
    std::span<sim::map::SprayNode> nodes,
    const ParticleView& camera,
    const ParticleDrawHooks& hooks
);

/// Draws damage flames in list order under the draw lock.
///
/// @param emitter list with a sentinel
/// @param nodes particle pool with one-based circular links, including the sentinel
/// @param camera view origin, clip and sprite operations
/// @param hooks draw locking
void render_draw_sprite_list(
    const ParticleChain& emitter,
    std::span<const ParticleNode<DamageFlame>> nodes,
    const ParticleView& camera,
    const ParticleDrawHooks& hooks
);

/// Draws flames in list order under the draw lock.
///
/// @param emitter list with a sentinel
/// @param nodes particle pool with one-based circular links, including the sentinel
/// @param camera view origin, clip and sprite operations
/// @param hooks draw locking
void render_draw_flame_frames(
    const ParticleChain& emitter,
    std::span<const ParticleNode<FlameParticle>> nodes,
    const ParticleView& camera,
    const ParticleDrawHooks& hooks
);

/// Draws hail in list order under the draw lock.
///
/// @param emitter list with a sentinel
/// @param store hail pool with byte references relative to its base
/// @param camera view origin, clip and sprite operations
/// @param hooks draw locking
void render_draw_list_frames(
    const ParticleChain& emitter,
    const ParticleRange<HailParticle>& store,
    const ParticleView& camera,
    const ParticleDrawHooks& hooks
);

/// Draws circles in list order under the draw lock.
///
/// @param emitter list with a sentinel
/// @param nodes particle pool with one-based circular links, including the sentinel
/// @param camera view origin, clip and sprite operations
/// @param hooks draw locking
void render_draw_sequence_frames(
    const ParticleChain& emitter,
    std::span<const ParticleNode<CircleParticle>> nodes,
    const ParticleView& camera,
    const ParticleDrawHooks& hooks
);

/// Blends a steam frame at its projected position.
///
/// @param puff position and current frame
/// @param[in,out] target indexed surface
/// @param view_x left edge in pixels
/// @param view_y top edge in pixels
/// @param access picture and surface references
/// @param display active blending tables
/// @param hooks sequence lookup
/// @quirk Half the height rounds down. Both screen coordinates wrap as signed words.
void render_blit_particle_frame(
    const SteamPuff& puff,
    core::PictureSurface& target,
    int16_t view_x,
    int16_t view_y,
    const core::PictureAccess& access,
    const core::CursorDisplay& display,
    const SteamHooks& hooks
);

/// Fills lightning midpoints, finishing the left half before the right.
///
/// @param[in,out] points screen positions with both endpoints already set
/// @param low first endpoint index
/// @param high last endpoint index
/// @param amplitude initial displacement in pixels
/// @param[in,out] seed random stream advanced once per midpoint
/// @quirk The horizontal span stays signed when compared with the absolute vertical span.
void render_subdivide_lightning(
    std::span<core::PicturePoint> points,
    int32_t low,
    int32_t high,
    int32_t amplitude,
    uint32_t& seed
);

/// Names this unit's routines that have no body yet.
///
/// @return those names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_render_effects_07() noexcept;

} // namespace oa::kingdoms::present::effects

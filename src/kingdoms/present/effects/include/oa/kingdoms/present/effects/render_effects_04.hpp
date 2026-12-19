// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// World effects, order pictures and build energy.
#pragma once

#include "oa/kingdoms/core/combat/energy.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/sim/core/cache.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/sim/sprite_animation.hpp"

#include <array>
#include <map>
#include <memory>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::effects {

using sim::map::CellPoint;
using sim::orders::KingdomsOrder;
using view::OrderFrame;

/// Names the smoke and range operations awaiting shared drawing support.
/// @return pending names
[[nodiscard]] std::span<const std::string_view> not_implemented_render_effects_04() noexcept;

#pragma pack(push, 1)

/// A transient sprite on the circular world list.
struct SpriteNode {
    oa_ref32 next{};
    oa_ref32 previous{};
    view::WorldSprite sprite{};
};

using WorldEffect = sim::script::calls::WorldEffect;
using EffectPool = sim::script::calls::FlyingPool;

/// A named choice of explosion pictures.
using ExplosionClass = KingdomsExplosionClass;

using EnergyParticle = KingdomsEnergyParticle;
using EnergyNode = KingdomsEnergyNode;
using EnergyEmitter = KingdomsEnergyEmitter;

/// A puff drawn from the smoke or steam picture set.
struct SmokeSprite {
    uint8_t small{};
    CellPoint position{};
    int32_t delay{};
    int32_t limit{};
    int32_t hold{};
    int32_t frame{};
    uint8_t steam{};
};

/// A smoke list link and its picture.
struct SmokeNode {
    oa_ref32 next{};
    oa_ref32 previous{};
    SmokeSprite sprite{};
};

/// The smoke emitter's list header.
struct SmokeList {
    oa_ref32 methods{};
    oa_ref32 allocator{};
    oa_ref32 head{};
    uint32_t count{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(SpriteNode, 32);
OA_ASSERT_OFFSET(SpriteNode, next, 0);
OA_ASSERT_OFFSET(SpriteNode, previous, 4);
OA_ASSERT_OFFSET(SpriteNode, sprite, 8);

OA_ASSERT_SIZE(ExplosionClass, 12);
OA_ASSERT_OFFSET(ExplosionClass, name, 0);
OA_ASSERT_OFFSET(ExplosionClass, child_count, 4);
OA_ASSERT_OFFSET(ExplosionClass, sequences, 8);

OA_ASSERT_SIZE(SmokeSprite, 30);
OA_ASSERT_OFFSET(SmokeSprite, small, 0);
OA_ASSERT_OFFSET(SmokeSprite, position, 1);
OA_ASSERT_OFFSET(SmokeSprite, delay, 13);
OA_ASSERT_OFFSET(SmokeSprite, limit, 17);
OA_ASSERT_OFFSET(SmokeSprite, hold, 21);
OA_ASSERT_OFFSET(SmokeSprite, frame, 25);
OA_ASSERT_OFFSET(SmokeSprite, steam, 29);

OA_ASSERT_SIZE(SmokeNode, 38);
OA_ASSERT_OFFSET(SmokeNode, next, 0);
OA_ASSERT_OFFSET(SmokeNode, previous, 4);
OA_ASSERT_OFFSET(SmokeNode, sprite, 8);

OA_ASSERT_SIZE(SmokeList, 16);
OA_ASSERT_OFFSET(SmokeList, methods, 0);
OA_ASSERT_OFFSET(SmokeList, allocator, 4);
OA_ASSERT_OFFSET(SmokeList, head, 8);
OA_ASSERT_OFFSET(SmokeList, count, 12);

/// The owner maps a run of records to consecutive 32-bit slots.
template <class Record>
struct EffectRecords {
    oa_ref32 base{};
    std::span<Record> records{};
    void* context{};
    /// Optional lookup for records embedded in separate model blocks.
    Record& (*resolve)(void*, oa_ref32){};

    /// Resolves a nonzero slot in this run.
    /// @param slot reference to a record
    /// @return the record in the owner's store
    Record& at(oa_ref32 slot) const {
        return resolve ? resolve(context, slot) : records[(slot - base) / sizeof(Record)];
    }
};

/// Pictures from the match's loaded archives.
using PictureHooks = view::SpriteHooks;

/// Returned slots form a stack with room for every non-sentinel node.
struct WorldSprites {
    EffectRecords<SpriteNode> nodes{};
    oa_ref32 head{};
    uint32_t count{};
    std::span<oa_ref32> available{};
    size_t returned{};
};

/// Start a world picture at frame zero and append it before the list head.
/// @param[in,out] list live pictures and a spare node for a nonzero sequence
/// @param position picture centre in world coordinates
/// @param sequence loaded animation slot, zero leaves the list untouched
/// @param pictures animation lookup
void render_append_world_sprite(
    WorldSprites& list, const CellPoint& position, oa_ref32 sequence, const PictureHooks& pictures
);

/// Releases world sprites at the loading checkpoints.
/// @param[in,out] list live sprites and spare slots
void render_clear_effects_while_loading(WorldSprites& list);
/// Releases the remaining sprites on leaving a match.
/// @param[in,out] list live sprites and spare slots
void render_clear_effects_on_leave(WorldSprites& list);
/// Draws world sprites in list order through the viewing seat's sight map.
/// @param list current sprites and circular head
/// @param game viewport and periodic player
/// @param settings selects individual coverage or the shared sight grid
/// @param sight live grids for the players
/// @param pictures sequence lookup and frame submission
void gui_draw_visible_effect_nodes(
    const WorldSprites& list,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const sim::visibility::SightBuffers& sight,
    const PictureHooks& pictures
);

/// Steps each sprite once and recycles completed entries.
/// @param[in,out] list live sprites and spare slots
/// @param pictures archive lookup
void render_advance_effect_nodes(WorldSprites& list, const PictureHooks& pictures);
/// Advances animation plays from the last entry to the first.
/// @param game match and playback list
/// @param slots playback references
/// @param[in,out] cursors animation state
/// @param pictures archive lookup
void render_tick_anim_plays(
    const KingdomsGame& game,
    EffectRecords<const oa_ref32> slots,
    EffectRecords<KingdomsFeatureCursor> cursors,
    const PictureHooks& pictures
);

/// Owns the class table and its allocations, keyed by their first byte slots.
/// A selection may begin inside an array. The loader gives each owned name
/// and array a distinct base slot to release when unloading the table.
using ExplosionClasses = data::defs_effects::ExplosionClasses;

/// Releases every class name and sequence array, then the table.
/// @param[in,out] classes loaded explosion choices
void render_free_explosion_classes(ExplosionClasses& classes);
/// Draws one picture choice from a class.
/// @param classes loaded explosion choices
/// @param index class number
/// @param[in,out] random match random state
/// @return chosen sequence token
oa_ref32
render_random_explosion_sequence(const ExplosionClasses& classes, int32_t index, uint32_t& random);

/// Match storage for one manager. The cache begins with an empty block.
inline constexpr uint32_t effect_cache_bytes = sim::script::calls::flying_cache_bytes;

/// The first carve starts with one block occupying the entire buffer.
#pragma pack(push, 1)

struct EffectCacheBuffer {
    sim::core::cache::CacheBlock first{};
    std::array<uint8_t, effect_cache_bytes - sizeof(sim::core::cache::CacheBlock)> remaining{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(EffectCacheBuffer, 100000);
OA_ASSERT_OFFSET(EffectCacheBuffer, first, 0);
OA_ASSERT_OFFSET(EffectCacheBuffer, remaining, 8);

struct EffectStorage {
    EffectPool pool{};
    EffectCacheBuffer cache{};
    oa_ref32 pool_base{};
    oa_ref32 cache_base{};

    /// Resolve a preview unit's model link back to its cached tree.
    /// @param machine model reference in the same space as cache_base
    /// @return the block containing this model and the script request
    [[nodiscard]] sim::script::calls::FlyingBlock& flying_block(oa_ref32 machine);

    /// Resolve a link in the effect manager's array.
    /// @param slot nonzero reference from the active or free list
    /// @return the node shared by simulation and drawing
    [[nodiscard]] WorldEffect& effect(oa_ref32 slot);
};

/// The model renderer receives the live preview and the block it names.
struct FlyingDraw {
    void* context{};
    void (*paint)(void*, const KingdomsUnit&, sim::script::calls::FlyingBlock&){};
};

/// Prepares and draws the visible flying pieces in slot order.
/// @param[in,out] storage manager with the preview unit and its model cache
/// @param game viewport and viewing seat
/// @param settings selects the sight map
/// @param sight player coverage and shared sight grid
/// @param draw submits the preview to the unit renderer
void render_draw_flying_pieces(
    EffectStorage& storage,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const sim::visibility::SightBuffers& sight,
    const FlyingDraw& draw
);

/// Match operations required when the corresponding effect is reached.
struct WorldEffectHooks {
    void* context{};
    /// Advances the manager's flying pieces before testing the lights.
    void (*settle)(void*, EffectPool&){};
    /// Releases the manager's occupied piece slots before dropping its storage.
    void (*flush)(void*, EffectPool&){};
    /// Handles a column above water, with its size, duration and layer.
    void (*column)(void*, const CellPoint&, int32_t, int32_t, int32_t){};
};

/// Match state shared by spawning and ticking.
struct WorldEffects {
    const KingdomsGame& game;
    const ExplosionClasses& classes;
    uint32_t& random;
    PictureHooks pictures{};
    WorldEffectHooks hooks{};
    std::unique_ptr<EffectStorage> manager{};
};

/// Chains the pool in ascending order and opens the cache.
/// @param[in,out] storage owner's block with both base tokens assigned
/// @return the initialised pool
EffectPool& render_init_effect_pool(EffectStorage& storage);
/// Moves the first free entry to the front of the active chain.
/// @param[in,out] storage manager and its slots
/// @return the new head or zero if full
oa_ref32 render_pop_effect_freelist(EffectStorage& storage);
/// Places an explosion, a light or both at a world point.
/// @param[in,out] storage manager receiving the effect
/// @param[in,out] world match pictures, tick and random stream
/// @param position centre in 16.16 units
/// @param kind explosion class or -1
/// @param light timed light index or -1
void render_spawn_world_effect(
    EffectStorage& storage,
    WorldEffects& world,
    const CellPoint& position,
    int32_t kind,
    int32_t light
);
/// Advances pieces and sprites and recycles effects with neither sprite nor light.
/// @param[in,out] storage active and free chains
/// @param[in,out] world match clock and piece operations
void render_expire_effect_nodes(EffectStorage& storage, WorldEffects& world);
/// Opens a match's effect manager in the supplied storage.
/// @param[in,out] world match receiving the new manager
/// @param storage allocated block or null on allocation failure
void render_create_effect_manager(WorldEffects& world, std::unique_ptr<EffectStorage> storage);
/// Releases the flying pieces and the match's effect storage.
/// @param[in,out] world match leaving play
void render_destroy_effect_manager(WorldEffects& world);
/// Sends an effect to the current match manager.
/// @param[in,out] world match with a live manager
/// @param position centre in 16.16 units
/// @param kind explosion class or -1
/// @param light timed light index or -1
void render_forward_spawn_effect(
    WorldEffects& world, const CellPoint& position, int32_t kind, int32_t light
);

/// Storage sized by the match for all emitters' capacities plus their sentinels.
struct EnergyStore {
    EffectRecords<EnergyNode> nodes{};
    oa_ref32 free_head{};
    EffectRecords<const KingdomsUnit> units{};
    uint32_t& random;
    PictureHooks pictures{};
};

/// Advances an emitter and returns spent sparkles to the shared free list.
/// @param[in,out] emitter owner of the circular list
/// @param[in,out] store live and free nodes and animation lookup
/// @return whether any live particle remains
[[nodiscard]] bool render_step_build_energy_freelist(EnergyEmitter& emitter, EnergyStore& store);

/// Release the particles in list order and return the head to the free list last.
/// @param[in,out] emitter construction list whose owner is going away
/// @param[in,out] store shared pool of energy nodes
/// @param flags bit zero requests release of the emitter slot
/// @param base_methods method token for the inactive emitter
/// @return whether the owner should free the emitter slot
[[nodiscard]] bool render_release_build_energy(
    EnergyEmitter& emitter, EnergyStore& store, uint8_t flags, oa_ref32 base_methods
);

/// Paints particles with a negative depth offset before the unit body.
/// @param emitter unit's circular build energy list
/// @param store live nodes, owners and frames
/// @param game current view
/// @param draw match rendering device
void render_draw_energy_behind(
    const EnergyEmitter& emitter,
    const EnergyStore& store,
    const KingdomsGame& game,
    const core::HandlerDrawHooks& draw
);

/// Paints the remaining particles after the unit body.
/// @param emitter unit's circular build energy list
/// @param store live nodes, owners and frames
/// @param game current view
/// @param draw match rendering device
void render_draw_energy_in_front(
    const EnergyEmitter& emitter,
    const EnergyStore& store,
    const KingdomsGame& game,
    const core::HandlerDrawHooks& draw
);

/// Moves one sparkle and advances its picture if it starts inside the span.
/// @param[in,out] particle sparkle being stepped
/// @param pictures archive lookup
/// @return whether the sparkle moved
bool render_step_build_energy_frame(EnergyParticle& particle, const PictureHooks& pictures);
/// Starts a rising or falling sparkle.
/// @param[out] particle new sparkle
/// @param store match units and pictures
/// @param owner source unit token
/// @param position heading displacement in 16.16 units
/// @param speed vertical step in 16.16 units per tick
/// @param span column height in 16.16 units
/// @param sequence picture token
/// @param direction zero to fall, nonzero to rise
/// @return the initialised particle
EnergyParticle& render_init_particle_velocity(
    EnergyParticle& particle,
    const EnergyStore& store,
    oa_ref32 owner,
    const CellPoint& position,
    int32_t speed,
    int32_t span,
    oa_ref32 sequence,
    uint8_t direction
);
/// Appends sparkles at random angles up to the emitter's capacity.
/// @param[in,out] emitter active particle list
/// @param[in,out] store node pool and match random stream
/// @param amount number requested
/// @param sequence picture token
/// @param direction zero to fall, nonzero to rise
void render_spawn_particles_on_headings(
    EnergyEmitter& emitter,
    EnergyStore& store,
    uint32_t amount,
    oa_ref32 sequence,
    uint8_t direction
);
/// Emits a sparkle using the side's picture when no override was supplied.
/// @param model unit model with its optional emitter
/// @param[in,out] emitters live emitters
/// @param[in,out] store particles and owner units
/// @param definitions unit types
/// @param sides side pictures
/// @param direction zero to fall, nonzero to rise
/// @param sequence override token or zero
void render_emit_side_particle_burst(
    const KingdomsModelObject& model,
    EffectRecords<EnergyEmitter> emitters,
    EnergyStore& store,
    EffectRecords<const KingdomsUnitDef> definitions,
    EffectRecords<const KingdomsSide> sides,
    uint8_t direction,
    oa_ref32 sequence
);

/// Required drawing operations. A missing operation stops play when reached.
struct EffectDrawHooks {
    void* context{};
    /// Projects and paints the smoke record.
    void (*smoke)(void*, const SmokeSprite&){};
    /// Selects the first blend factor on the locked backend.
    void (*source)(void*, oa_ref32, int32_t){};
    /// Selects the second blend factor on the locked backend.
    void (*destination)(void*, oa_ref32, int32_t){};
    core::HandlerDrawHooks device{};
};

/// Paints the smoke list in insertion order under one drawing lock.
/// @param list circular list header
/// @param nodes smoke storage
/// @param hooks drawing operations
void render_draw_effect_list(
    const SmokeList& list, EffectRecords<const SmokeNode> nodes, const EffectDrawHooks& hooks
);

/// Storage for counted model names, with a spare byte before each string.
struct ModelNames {
    oa_ref32 base{};
    std::span<char> bytes{};
    size_t used{};
};

/// Required order drawing calls. Missing operations stop play when reached.
struct PieceHooks {
    void* context{};
    /// Clears temporary definition storage before loading a model.
    void (*prepare)(void*){};
    /// The definition's object name, empty for none. When set, a match that
    /// keeps its object names with its unit types gives them here and the
    /// scene's name store is not read.
    const char* (*object_name)(void*, const KingdomsUnitDef&){};
    /// Loads the named model and returns its token.
    oa_ref32 (*load)(void*, const char*){};
    /// Returns the largest piece extent of the loaded model.
    int32_t (*extent)(void*, oa_ref32){};
    /// Creates a model instance with the side's palette and returns its token.
    oa_ref32 (*allocate)(void*, oa_ref32, oa_ref32){};
    /// Draws the temporary unit.
    void (*paint)(void*, KingdomsUnit&){};
    /// Returns the current drawing flags of this order kind.
    uint32_t (*flags)(void*, uint8_t){};
    /// Draws an order path and updates the working point.
    void (*path)(void*, const OrderFrame&, KingdomsOrder&, CellPoint&, uint32_t){};
    /// Draws the target ring and updates the working point.
    void (*target)(void*, const OrderFrame&, KingdomsOrder&, CellPoint&, uint32_t){};
    /// Draws the order target and updates the working point.
    void (*weapon)(void*, const OrderFrame&, KingdomsOrder&, CellPoint&, uint32_t){};
    /// Draws the bound unit's unlabelled ranges.
    void (*circles)(void*, const OrderFrame&, const KingdomsOrder&){};
    /// Draws the unit's labelled ranges.
    void (*labels)(void*, const OrderFrame&, const KingdomsUnit&){};
};

/// The order view and its match-owned records. The preview stays live between draws.
struct PieceScene {
    const KingdomsGame& game;
    EffectRecords<KingdomsUnitDef> definitions{};
    EffectRecords<KingdomsModelObject> models{};
    EffectRecords<KingdomsOrder> orders{};
    EffectRecords<const KingdomsAdjust> other_ranges{};
    Rect32 clip{};
    std::span<const sim::map::MapPlot> plots{};
    ModelNames names{};
    KingdomsUnit preview{};
    oa_ref32 preview_ref{};
    int32_t width{};
    int32_t height{};
    uint32_t show_ranges{};
    uint8_t display_ranges{};
    uint8_t display_details{};
    PictureHooks pictures{};
    EffectDrawHooks draw{};
    PieceHooks hooks{};
    view::OutlineHooks outline{};
};

/// Draws a unit preview at a visible order location.
/// @param[in,out] scene models and preview unit
/// @param[in,out] order order whose model may be created
/// @param[in,out] point last visible location in 16.16 units
void render_spawn_unit_effect(PieceScene& scene, KingdomsOrder& order, CellPoint& point);
/// Projects a ring of frames around the unit at terrain height or higher.
/// @param[in,out] scene terrain, pictures and draw operations
/// @param unit owner of the adjustment
/// @param frame pixel origin
/// @param centre ring centre in 16.16 units
void render_draw_sprite_ring(
    PieceScene& scene, const KingdomsUnit& unit, const OrderFrame& frame, const CellPoint& centre
);
/// Draws each enabled part of the unit's orders and optional ranges.
/// @param[in,out] scene order list, models and draw services
/// @param unit owner of the orders
/// @param mask enabled drawing bits
/// @param frame pixel origin
/// @param style path drawing options
/// @param extra nonzero to draw the unit's range overlays
void render_draw_effect_pieces(
    PieceScene& scene,
    const KingdomsUnit& unit,
    uint32_t mask,
    const OrderFrame& frame,
    uint32_t style,
    int32_t extra
);

} // namespace oa::kingdoms::present::effects

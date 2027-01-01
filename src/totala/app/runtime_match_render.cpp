// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Composition of the match battlefield frame, and the groups of text it
// lays over the backings painted with them (BackedText).
#include "oa/base/card_copies.hpp"
#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab_desk.hpp"
#include "oa/present/scene/model_values.hpp"
#include "pack_unit_state.hpp"
#include "build_preview_bands.hpp"
#include "runtime_classic_overlay_check.hpp"
#include "bench_timers.hpp"
#include "plan_work_counts.hpp"
#include "gui_actions.hpp"
#include "oa/app/far_view.hpp"
#include "oa/ui/hud/command_buttons.hpp"
#include "director_state.hpp"
#include "oa/app/shell/live_picture_replacements.hpp"
#include "match_models.hpp"
#include "photo_state.hpp"
#include "oa/app/hook_call.hpp"
#include "oa/app/match_model_draws.hpp"
#include "presentation_interpolation.hpp"
#include "render_run.hpp"
#include "oa/present/renderer/render_state.hpp"
#include "world_bands.hpp"
#include "world_draws.hpp"
#include "model_shadow_metadata.hpp"
#include "renderer_live_sight.hpp"
#include "renderer_live_frame.hpp"
#include "renderer_live_scene.hpp"
#include "root_prefix_model_plan.hpp"
#include "ta_render_profile.hpp"
#include "oa/app/shell/xrgb_conversion.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/effects_shared/effects.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/model/model_draw.hpp"
#include "oa/present/model/rgb_bridge.hpp"
#include "oa/present/blit.hpp"
#include "oa/present/display.hpp"
#include "oa/present/game_text.hpp"
#include "oa/present/palette_tables.hpp"
#include "oa/present/raster.hpp"
#include "oa/present/renderer.hpp"
#include "oa/app/shell/renderer_picture.hpp"
#include "oa/present/scene_grid.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/hud/backed_text.hpp"
#include "oa/ui/hud/health_bar.hpp"
#include "oa/ui/hud/shape_cues.hpp"
#include "oa/ui/hud/shared_views.hpp"
#include "oa/present/model/sprite_placement.hpp"
#include "oa/present/world_renderer/scene_filter.hpp"
#include "oa/present/world_renderer/world_camera.hpp"
#include "oa/present/world_renderer/world_draw_order.hpp"
#include "oa/present/world_renderer/world_overlays.hpp"
#include "oa/ui/decoded.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace oa::app {

static_assert(
    kMinFullBattlefieldZoom == oa::ui::hud::kHealthBarFurthestZoom,
    "the health bars reach their smallest at the furthest zoom out"
);

namespace {

/// Explicitly enabled render-tier check state, never a gameplay setting.
thread_local classic_overlay_check::State classic_overlay_observations{};

namespace model_render = oa::present::model;
namespace unit_playout = oa::present::unit_playout;

// Margin around the estimated screen extent of a model draw.
constexpr int32_t kModelRegionMargin = 16;
// Reach of a projectile model around its screen point.
constexpr int32_t kProjectileReach = 64;
// Weapon render types drawn as 3DO models, and the half turn added to the
// missile's heading and pitch words.
constexpr uint8_t kRenderMissile = 1;
constexpr uint8_t kRenderBomb = 3;
constexpr uint8_t kRenderModel = 6;
constexpr uint16_t kHalfTurn = 0x8000;
// Texture animation steps replayed at most per frame.
constexpr uint32_t kMaxAnimationSteps = 30;

using oa::base::game_math::signed_high_word;

int32_t camera_fixed(int32_t pixels) {
    return static_cast<int32_t>(static_cast<uint32_t>(pixels) << 16);
}

using oa::base::game_math::wrap_sub;

int32_t terrain_height(void* user, const oa::FixedVec3& position) {
    auto* models = static_cast<MatchModels*>(user);
    return models->offline->map_height(
        static_cast<uint32_t>(position.x), static_cast<uint32_t>(position.z)
    );
}

/// Returns the model a unit is drawn from in place of its shipped one: what
/// the match's replacements find for the unit's model, `objects3d/NAME.3do`
/// (oa::present::model_binding::Replacements::find).
///
/// @param[in,out] models the match's renderer state, which keeps the models made
/// @param shipped the unit's shipped model
/// @param def the unit's type; null draws the shipped model
/// @return the drawn model, or null to draw the shipped one
std::shared_ptr<const oa::formats::objects3d::Model> unit_replacement(
    MatchModels& models, const oa::formats::objects3d::Model& shipped, const oa::UnitDef* def
) {
    const auto* lookup = oa::present::gpu_world::bound_model_replacements();
    if (lookup == nullptr || lookup->model_count() == 0 || def == nullptr ||
        models.profile == nullptr)
        return nullptr;
    constexpr std::string_view folder = "objects3d/";
    constexpr std::string_view ending = ".3do";
    std::array<char, folder.size() + sizeof(def->object_name) + ending.size()> written{};
    const char* const object_name = def->object_name;
    char* end = std::copy(folder.begin(), folder.end(), written.data());
    end = std::copy(
        object_name, std::find(object_name, object_name + sizeof(def->object_name), '\0'), end
    );
    end = std::copy(ending.begin(), ending.end(), end);
    return models.replacements.find(
        lookup,
        std::string_view(written.data(), static_cast<std::size_t>(end - written.data())),
        shipped,
        *models.profile
    );
}

/// Returns a unit slot's instance drawn from a replacement model, posed as
/// the unit's own instance (MatchModels::replaced_units).
///
/// @param[in,out] models the match's renderer state
/// @param slot the unit slot
/// @param instance the unit's own instance, whose pose is taken
/// @param drawn the model to draw it from
/// @param[in,out] state the slot's draw state; its pictures are made again
///     when the instance is first drawn from this model
/// @param[out] first_drawn true when the instance is first drawn from this
///     model, and its points have never been placed
/// @return the posed instance
oa::sim::model_runtime::Instance& drawn_unit_instance(
    MatchModels& models,
    uint16_t slot,
    const oa::sim::model_runtime::Instance& instance,
    const std::shared_ptr<const oa::formats::objects3d::Model>& drawn,
    model_render::ModelState& state,
    bool& first_drawn
) {
    static std::mutex guard;
    oa::sim::model_runtime::Instance* copy = nullptr;
    {
        const std::lock_guard lock(guard);
        auto& units = models.replaced_units;
        if (units.size() <= slot)
            units.resize(static_cast<std::size_t>(slot) + 1);
        if (!units[slot])
            units[slot] = std::make_unique<oa::sim::model_runtime::Instance>();
        copy = units[slot].get();
    }
    first_drawn = copy->model_handle() != drawn;
    if (first_drawn)
        invalidate_model_images(state);
    copy->take_drawn_pose(instance, drawn);
    // The pieces were set without the setters, which would mark the
    // transforms for rebuilding.
    state.transforms_dirty = true;
    return *copy;
}

/// Returns what drawing needs of a unit's model: its instance, prepared model, draw state and records.
///
/// The draw state is the slot's for its current instance generation, so a
/// unit made where another died draws from fresh state.
///
/// @param[in,out] models the match's renderer state; its slot's draw state
///     begins afresh for a new instance
/// @param slot unit slot
/// @return the model, or a null instance for slot 0, a slot outside the pool
///     or one without an instance
model_render::ModelRef unit_model(MatchModels& models, uint16_t slot) {
    auto& world = models.offline->world();
    if (slot == 0 || slot >= world.record.unit_slot_count)
        return {};
    auto& runtime = models.offline->runtime_state(slot);
    if (!runtime.instance)
        return {};
    auto& instance = runtime.instance->model();
    auto& state = unit_draw_state(models.units, slot, runtime.instance_generation);
    const oa::Unit& record = world.record.units[slot];
    const oa::UnitDef* def = oa::world_unit_def_of(&world.record, &record);
    // A unit an installed pack gives a model of its own is drawn from an
    // instance of that model, posed as its own: the match keeps its own.
    const auto drawn = unit_replacement(models, instance.model(), def);
    // A pack turned off or on during the match changes the model between
    // two frames, and the pictures kept are the other model's.
    if (auto& kept = models.units[slot]; kept.of_pack_model != (drawn != nullptr)) {
        invalidate_model_images(state);
        kept.of_pack_model = drawn != nullptr;
    }
    if (drawn != nullptr) {
        bool first_drawn = false;
        auto& copy = drawn_unit_instance(models, slot, instance, drawn, state, first_drawn);
        const model_render::ModelRef shown{
            &copy,
            &model_render::prepare_model(models.library, copy.model_handle()),
            &state,
            &record,
            def
        };
        // Its points are placed at once: the frame's plan measures a unit by
        // where its points last lay, and these have lain nowhere yet, so the
        // processor would cut the first picture of the pack's model short.
        if (first_drawn)
            model_render::update_model_transforms(shown);
        return shown;
    }
    return {
        &instance,
        &model_render::prepare_model(models.library, instance.model_handle()),
        &state,
        &record,
        oa::world_unit_def_of(&world.record, &record)
    };
}

/// Grows the unit slots' draw states (MatchModels::units) to hold every slot
/// with a model instance, as unit_model would grow them slot by slot.
///
/// @param[in,out] models the match's renderer state
/// @param deferred_geometry this frame keeps deferred body storage
void hold_unit_draw_states(MatchModels& models, bool deferred_geometry) {
    const uint32_t slots = models.offline->world().record.unit_slot_count;
    uint32_t highest = 0;
    for (uint32_t slot = 1; slot < slots; ++slot)
        if (models.offline->runtime_state(static_cast<uint16_t>(slot)).instance)
            highest = slot;
    if (models.units.size() <= highest)
        models.units.resize(static_cast<std::size_t>(highest) + 1);
    auto& deferred = models.deferred_geometry;
    if (deferred_geometry && deferred.units.size() <= highest)
        try {
            deferred.units.resize(static_cast<size_t>(highest) + 1);
        } catch (const std::bad_alloc&) {
            // Slots without admitted storage keep ordinary planning.
        }
    size_t snapshot_warm_room = DeferredModelGeometries::snapshot_warm_frame_limit;
    for (size_t slot = 1; slot < deferred.units.size(); ++slot) {
        auto& kept = deferred.units[slot];
        if (slot >= slots) {
            kept.pending = false;
            kept.fresh_geometry = kept.fresh_source_images = kept.fresh_copy_images = false;
            continue;
        }
        auto& runtime = models.offline->runtime_state(static_cast<uint16_t>(slot));
        if (!runtime.instance) {
            kept.pending = false;
            kept.fresh_geometry = kept.fresh_source_images = kept.fresh_copy_images = false;
            continue;
        }
        auto& instance = runtime.instance->model();
        deferred.prepare(slot, runtime.instance_generation, instance, false);
        if (deferred_geometry) {
            auto& draw_state = unit_draw_state(
                models.units, static_cast<uint16_t>(slot), runtime.instance_generation
            );
            std::ignore = deferred.prewarm_snapshots(
                draw_state, instance.pieces().size(), snapshot_warm_room
            );
        }
        const auto& unit = models.offline->world().record.units[slot];
        // A carrier can reach children before their own plan is visited.
        if (unit.attach_parent != 0 || unit.attach_first_child != 0) {
            const auto model = unit_model(models, static_cast<uint16_t>(slot));
            if (kept.fresh_source_images) {
                invalidate_model_images(*model.state);
                kept.fresh_source_images = false;
            }
            if (kept.fresh_geometry)
                model.state->transforms_dirty = true;
            model_render::update_model_transforms(model);
            kept.fresh_geometry = false;
            kept.revision = instance.materialization_revision();
        }
    }
}

/// Returns the prepared model of a unit type's model known only by address.
///
/// Debris, shatter fragments and the shatter loader carry a unit's model by
/// address; the loaded unit type the unit was made from owns it. An entry the
/// library holds for the live model is returned; otherwise the model is
/// prepared through that type's handle.
///
/// @param[in,out] library the match's model library
/// @param types the match's loaded unit types
/// @param model a live model
/// @return the prepared model, or null when no loaded type owns the model
const model_render::PreparedModel* prepared_type_model(
    model_render::ModelLibrary& library,
    std::span<const oa::sim::unit_spawn::LoadedType> types,
    const oa::formats::objects3d::Model& model
) {
    if (const auto* prepared = model_render::find_prepared_model(library, model))
        return prepared;
    for (const auto& type : types)
        if (type.model.get() == &model)
            return &model_render::prepare_model(library, type.model);
    return nullptr;
}

/// Tells whether a draw between ticks shows a unit slot otherwise than its
/// tick does: the unit moved, turned or moved a piece since the tick before.
///
/// @param models the match's renderer state, its tick noted
/// @param slot unit slot
/// @return true when the slot's unit moved
bool unit_moved(const MatchModels& models, uint32_t slot) {
    const auto& units = models.presentation.units;
    return slot < units.size() && units[slot].seen && units[slot].moved;
}

/// Tells whether a unit or a unit it carries moved since the tick before.
///
/// @param models the match's renderer state, its tick noted
/// @param world the match's World
/// @param slot the unit's slot
/// @return true when the unit or one it carries moved
bool unit_or_cargo_moved(const MatchModels& models, const oa::World& world, uint16_t slot) {
    if (unit_moved(models, slot))
        return true;
    const oa::Unit* unit = oa::world_unit_at(&world, slot);
    if (unit == nullptr)
        return false;
    for (const oa::Unit* child = oa::world_unit(&world, unit->attach_first_child); child != nullptr;
         child = oa::world_unit(&world, child->attach_next))
        if (unit_moved(models, oa::world_unit_slot(&world, child)))
            return true;
    return false;
}

/// Tells whether a model or any attached descendant needs its current-rig copy.
/// The walk stays within the validated unit pool and allocates no traversal list.
/// @param models the match's renderer state
/// @param world the match's World
/// @param slot the drawn unit's slot
/// @return true when a current-only rig occurs in the attachment tree
bool unit_or_cargo_primed(const MatchModels& models, const oa::World& world, uint16_t slot) {
    const auto* root = oa::world_unit_at(&world, slot);
    const auto* at = root;
    const auto& histories = models.presentation.units;
    const uint64_t limit = uint64_t{world.unit_slot_count} * 2;
    for (uint64_t visited = 0; at != nullptr && visited < limit; ++visited) {
        const auto index = oa::world_unit_slot(&world, at);
        if (index < histories.size() && histories[index].rig_primed)
            return true;
        if (const auto* child = oa::world_unit(&world, at->attach_first_child)) {
            at = child;
            continue;
        }
        while (at != root && at != nullptr && at->attach_next == 0) {
            if (++visited >= limit)
                return false;
            at = oa::world_unit(&world, at->attach_parent);
        }
        if (at == root || at == nullptr)
            break;
        at = oa::world_unit(&world, at->attach_next);
    }
    return false;
}

/// Places the copies a unit draws from for the draw being drawn: its record
/// and model instance, placed between its two poses when it moved, and on
/// its playout where it has a pose there (presented_unit).
///
/// @param[in,out] presentation the presentation, its tick noted
/// @param[in,out] motion the unit slot's motion, whose copies are placed
/// @param record the unit's record
/// @param instance its model instance
/// @param pose where its owner's playout has it at the draw's moment
///     (mirrored_pose); nothing for a unit drawn where its ticks place it
/// @param drawn the model an installed pack draws the unit from
///     (unit_replacement); null draws the instance's own model
void place_unit_copies(
    MatchPresentation& presentation,
    UnitMotion& motion,
    const oa::Unit& record,
    const oa::sim::model_runtime::Instance& instance,
    const std::optional<unit_playout::UnitPose>& pose,
    const std::shared_ptr<const oa::formats::objects3d::Model>& drawn = nullptr
) {
    motion.record = record;
    // The copies keep their transforms from their last draw, which the
    // rebuild before this draw works out again only where the pose differs.
    if (drawn != nullptr && drawn != instance.model_handle())
        motion.instance.take_drawn_pose(instance, drawn);
    else
        motion.instance.take_pose(instance);
    if (motion.rig_primed) {
        // A Dots-to-model transition has no earlier piece endpoint. Keep
        // root interpolation, but display the captured current rig without
        // inferring a previous rotation or spinning around a fabricated one.
        if (motion.moved)
            blend_unit_root_pose(
                motion.previous, motion.current, presentation.fraction, motion.record
            );
        place_current_unit_pieces(motion.current, motion.instance);
    } else if (motion.moved)
        blend_unit_pose(
            motion.previous,
            motion.current,
            presentation.fraction,
            motion.record,
            motion.instance,
            presentation.batch
        );
    else if (pose && motion.pieces_moved)
        // Placed on its playout, its pieces move between their ticks
        // however far its records moved it.
        blend_unit_pieces(
            motion.previous,
            motion.current,
            presentation.fraction,
            motion.instance,
            presentation.batch
        );
    if (pose) {
        motion.record.position = pose->position;
        motion.record.heading = pose->heading;
        motion.record.pitch = pose->pitch;
        motion.record.bank = pose->bank;
    }
    // The pieces were set without the setters, which would mark the
    // transforms for rebuilding.
    motion.state.transforms_dirty = true;
    motion.blended_draw = presentation.draw;
}

/// Returns the copies a unit draws from part of the way through the current
/// tick: its record and model instance, placed between its two poses when it
/// moved, with a draw state of their own. A unit of another machine's player
/// is placed, turned and tilted on its playout (mirrored_pose), whole ticks
/// included, and its pieces are placed between their two poses even when its
/// records moved it by a jump. The match's record, instance and draw state
/// are only read.
///
/// The copies are placed once a draw; a later call of the same draw returns
/// them as they are.
///
/// @param[in,out] models the match's renderer state, its tick noted
/// @param slot unit slot of a live unit with a model instance
/// @return the copies' model
model_render::ModelRef presented_unit(MatchModels& models, uint16_t slot) {
    auto& world = models.offline->world();
    auto& presentation = models.presentation;
    auto& runtime = models.offline->runtime_state(slot);
    if (presentation.units.size() <= slot || !runtime.instance)
        return unit_model(models, slot);
    auto& motion = presentation.units[slot];
    const oa::Unit& record = world.record.units[slot];
    if (motion.blended_draw != presentation.draw) {
        const auto& instance = runtime.instance->model();
        const auto drawn = unit_replacement(
            models, instance.model(), oa::world_unit_def_of(&world.record, &record)
        );
        // A pack turned off gives the unit its own model back, whose pictures
        // are made again as a pack's are.
        if (const auto& last = motion.instance.model_handle();
            drawn != nullptr ? last != drawn : last != nullptr && last != instance.model_handle())
            invalidate_model_images(motion.state);
        place_unit_copies(
            presentation,
            motion,
            record,
            instance,
            mirrored_pose(
                models, world.record, slot, playout_moment(presentation, presentation.fraction)
            ),
            drawn
        );
    }
    if (slot < models.deferred_geometry.units.size() &&
        models.deferred_geometry.units[slot].fresh_copy_images) {
        invalidate_model_images(motion.state);
        models.deferred_geometry.units[slot].fresh_copy_images = false;
    }
    return {
        &motion.instance,
        &model_render::prepare_model(models.library, motion.instance.model_handle()),
        &motion.state,
        &motion.record,
        oa::world_unit_def_of(&world.record, &record)
    };
}

/// Returns the copies a unit draws from, as presented_unit returns them,
/// from its model and its pose on the playout found before: the match's
/// unit slots, the model library and the playout are not read.
///
/// @param[in,out] models the match's renderer state, its tick noted
/// @param slot unit slot of a live unit with a model instance
/// @param model its model (unit_model)
/// @param pose where its owner's playout has it at the draw's moment
///     (mirrored_pose)
/// @return the copies' model
model_render::ModelRef unit_copies(
    MatchModels& models,
    uint16_t slot,
    const model_render::ModelRef& model,
    const std::optional<unit_playout::UnitPose>& pose
) {
    auto& presentation = models.presentation;
    if (presentation.units.size() <= slot)
        return model;
    auto& motion = presentation.units[slot];
    if (motion.blended_draw != presentation.draw)
        place_unit_copies(presentation, motion, *model.unit, *model.instance, pose);
    // The copies share the unit's model, and so its prepared model.
    return {&motion.instance, model.prepared, &motion.state, &motion.record, model.def};
}

model_render::ModelRef carried_model(void* user, const oa::Unit& unit) {
    auto* models = static_cast<MatchModels*>(user);
    const auto& world = models->offline->world().record;
    const auto slot = static_cast<uint16_t>(oa::world_unit_slot(&world, &unit));
    // A carrier drawn from its copies carries its units' copies.
    if (models->presentation.blending)
        return presented_unit(*models, slot);
    return unit_model(*models, slot);
}

void include(oa::Rect32& region, int32_t x, int32_t y, int32_t width, int32_t height) {
    const int32_t left = region.x1;
    const int32_t top = region.y1;
    const int32_t right = region.x2;
    const int32_t bottom = region.y2;
    region.x1 = std::min(left, x);
    region.y1 = std::min(top, y);
    region.x2 = std::max(right, x + width);
    region.y2 = std::max(bottom, y + height);
}

// Bridge region a unit draw can touch: its model, cached image and ground
// shadow, from the last transforms plus a margin.
oa::Rect32 unit_region(
    const model_render::ModelRenderer& renderer, const model_render::ModelRef& model, int32_t ground
) {
    const oa::Unit& unit = *model.unit;
    const int32_t x = signed_high_word(wrap_sub(unit.position.x, camera_fixed(renderer.camera_x))) +
                      renderer.origin_x;
    const int32_t z = signed_high_word(wrap_sub(unit.position.z, camera_fixed(renderer.camera_y))) +
                      renderer.origin_y;
    const int32_t unit_y = z - (signed_high_word(unit.position.y) >> 1);
    const int32_t shadow_x = x + oa::present::scene::shadow_offset_x;
    const int32_t shadow_y = z - (ground >> 1);
    oa::Rect32 region{x, unit_y, x, unit_y};
    const auto frame = model_render::measure_model_bounds(*model.instance, nullptr);
    include(region, x - frame.origin_x, unit_y - frame.origin_y, frame.width, frame.height);
    include(
        region, shadow_x - frame.origin_x, shadow_y - frame.origin_y, frame.width, frame.height
    );
    const auto shear = model_render::measure_shadow_bounds(*model.instance);
    include(
        region, shadow_x - shear.origin_x, shadow_y - shear.origin_y, shear.width, shear.height
    );
    for (const oa::Sprite* sprite : {&model.state->image.sprite, &model.state->shadow.sprite}) {
        if (sprite->data == nullptr)
            continue;
        include(
            region, x - sprite->origin_x, unit_y - sprite->origin_y, sprite->width, sprite->height
        );
        include(
            region,
            shadow_x - sprite->origin_x,
            shadow_y - sprite->origin_y,
            sprite->width,
            sprite->height
        );
    }
    return {
        region.x1 - kModelRegionMargin,
        region.y1 - kModelRegionMargin,
        region.x2 + kModelRegionMargin,
        region.y2 + kModelRegionMargin
    };
}

/// Returns the part of a bridge region over the map the view shows.
///
/// The bridge's pixels are the map pixels from the renderer's camera on,
/// one for one, so nothing drawn within the part lies past the map's edges.
///
/// @param region the region, inclusive bridge pixels
/// @param renderer the renderer, whose camera and origin place the map
/// @param map_width map pixels across the map the view shows
/// @param map_height map pixels down
/// @return the part over the map; a region off the map is left with its
///         right edge before its left, which captures nothing
oa::Rect32 region_on_map(
    const oa::Rect32& region,
    const model_render::ModelRenderer& renderer,
    int32_t map_width,
    int32_t map_height
) {
    const int32_t left = region.x1;
    const int32_t top = region.y1;
    const int32_t right = region.x2;
    const int32_t bottom = region.y2;
    const int32_t map_left = renderer.origin_x - renderer.camera_x;
    const int32_t map_top = renderer.origin_y - renderer.camera_y;
    return {
        std::max(left, map_left),
        std::max(top, map_top),
        std::min(right, map_left + map_width - 1),
        std::min(bottom, map_top + map_height - 1)
    };
}

/// Tells whether a unit's owner is another machine's player: in use with
/// OA_PLAYER_STATUS_MIRRORED. Only such a player's records move its units;
/// the units of a player in use but free or closed stay where the
/// simulation has them.
///
/// @param world the match's World
/// @param unit the unit
/// @return true for a unit of a mirrored player
bool mirrored_owner(const oa::World& world, const oa::Unit& unit) noexcept {
    if (unit.owner_index >= OA_PLAYER_COUNT)
        return false;
    const oa::Player& owner = world.game.players[unit.owner_index];
    return owner.in_use != 0 && owner.status == OA_PLAYER_STATUS_MIRRORED;
}

/// The classic picture's frame for Software and Hardware 2D: the drawer, the
/// draw every band takes, and the pool. The registered context is the drawer.
struct BandFrame {
    MatchModels* models{};
    const BandInputs* draw{};
    oa::platform::job_pool::Pool* pool{};
};

void draw_world_bands(
    MatchModels& models, const BandInputs& frame, oa::platform::job_pool::Pool* pool
);

/// The band picture's draw. `context` is the MatchModels the bands run on.
void draw_registered_bands(void* context, const oa::present::renderer::Scene& scene) {
    auto* models = static_cast<MatchModels*>(context);
    const auto* prepared = static_cast<const BandFrame*>(scene.prepared);
    if (models == nullptr || prepared == nullptr || prepared->draw == nullptr)
        return;
    draw_world_bands(*models, *prepared->draw, prepared->pool);
}

/// Draws the frame's battlefield draws (MatchModels::draws) band by band.
///
/// The bridge is split into one band for each thread the pool runs a job
/// on (bridge_split), and the bands draw at once on the pool, or the one
/// band covering the frame draws on the calling thread alone, as it does
/// whenever the frame holds a projectile's lens, which reads the rows of
/// other bands (draw_world_lens). The first band
/// draws with the models' renderer and buffers; each other band with its
/// own (MatchModels::band_scratch), the frame's renderer settings copied in,
/// and its own memory of colours outside the palette. A band that fails
/// lets the others finish; the failure of the first band in band order that
/// failed is then thrown on the calling thread.
///
/// @param[in,out] models the match's renderer state, its draws worked out
/// @param frame what every band draws with
/// @param pool the drawing threads; null draws on the calling thread alone
void draw_world_bands(
    MatchModels& models, const BandInputs& frame, oa::platform::job_pool::Pool* pool
) {
    const auto threads =
        pool != nullptr && models.draws.lenses.empty()
            ? static_cast<int32_t>(std::min(pool->threads(), oa::platform::job_pool::max_threads))
            : 1;
    const int32_t made = model_render::bridge_split(models.bridge, threads, models.bands);
    models.most_bands = std::max(models.most_bands, made);
    if (models.band_scratch.size() + 1 < static_cast<std::size_t>(made))
        models.band_scratch.resize(static_cast<std::size_t>(made) - 1);
    for (int32_t band = 1; band < made; ++band) {
        auto& scratch = models.band_scratch[static_cast<std::size_t>(band) - 1];
        model_render::copy_renderer_settings(models.renderer, scratch.renderer);
        model_render::bridge_band_colours(
            models.bridge, models.bands[static_cast<std::size_t>(band)]
        );
    }
    // Each band notes its own failure; the first band's that failed is
    // thrown, whichever thread failed first.
    std::array<std::string, oa::platform::job_pool::max_threads> failures{};
    oa::platform::job_pool::run_bands(
        made > 1 ? pool : nullptr, static_cast<uint32_t>(made), [&](uint32_t band) noexcept {
            std::string& failure = failures[band];
            try {
                if (band == 0) {
                    draw_world_band(
                        models.draws,
                        frame,
                        models.bands.front(),
                        models.renderer,
                        models.supersample,
                        models.debris_points
                    );
                    return;
                }
                auto& scratch = models.band_scratch[band - 1];
                draw_world_band(
                    models.draws,
                    frame,
                    models.bands[band],
                    scratch.renderer,
                    scratch.supersample,
                    scratch.debris_points
                );
            } catch (const std::exception& error) {
                failure = error.what()[0] != '\0' ? error.what() : "a band failed";
            } catch (...) {
                failure = "a band failed";
            }
        }
    );
    for (auto& band : models.bands)
        model_render::bridge_join_band(models.bridge, band);
    for (int32_t band = 0; band < made; ++band)
        if (!failures[static_cast<std::size_t>(band)].empty())
            throw std::runtime_error(
                "cannot draw the battlefield: " + failures[static_cast<std::size_t>(band)]
            );
}

/// Sets the presentation's blending flag while a unit draws from its
/// copies: a carried unit then draws from its own copies too
/// (carried_model).
struct Blending {
    MatchPresentation& presentation;

    explicit Blending(MatchPresentation& shown) : presentation(shown) {
        presentation.blending = true;
    }

    Blending(const Blending&) = delete;
    Blending& operator=(const Blending&) = delete;

    ~Blending() { presentation.blending = false; }
};

/// What every unit plan of a frame reads (plan_unit_model).
struct UnitPlanFrame {
    /// How finely units are drawn (enhanced anti-aliasing).
    model_render::UnitSupersampling level{model_render::UnitSupersampling::off};
    /// The live renderer draws the frame's list: a model drawn at the game's
    /// pixels takes no part of the bridge, and each unit a model carries
    /// gets a record of its own.
    bool live_world{};
    /// The live renderer is active: each model drawn keeps its place and
    /// any transforms a shared instance could lose during later planning.
    bool live_renderer{};
    /// Captures exclusive unit instances for a reference drawing too.
    bool snapshot_unlinked_vertices{};
    /// A native world frame with every model shadow disabled needs image metadata only.
    model_render::ModelImagePlan image_plan{model_render::ModelImagePlan::pixels};
    /// The immutable retained GPU type registry; null disables shadow metadata.
    void* shadow_type_context{};
    /// Checks the retained type without changing the registry; null keeps pixels.
    bool (*shadow_type_supported)(void* context, const model_render::ModelRef& model) noexcept {};
    /// Sea level in world pixels, bounding ordinary ground shadows.
    int32_t sea_level{};
    const PreplanningVisibility* preplanning{};
    const full::SightView* preplanning_sight{};
    uint16_t probe_unit{};
    /// Enhanced Mode permits proved integer estimates during model rebuilds.
    bool checked_integer_rotation{};
    /// The version-10 local GPU frame permits explicit unconsumed geometry obligations.
    bool defer_geometry{};
    /// The graphics card draws the frame's list and its shadows from the
    /// models' faces, so a unit on the ground needs no picture of itself.
    bool card_draws_faces{};
    /// An explicit Enhanced Full prototype may draw owned Q30 root-prefix recipes.
    bool root_prefix_enabled{};
};

/// Checks a completed copy's ownership and storage before replacing its raw pose.
/// @param models the match's presentation histories
/// @param plan the current original and its unit slot
/// @return its built revision when the slot owns a warm copy not yet placed this draw
std::optional<uint64_t>
warm_owned_model_copy(const MatchModels& models, const UnitPlan& plan) noexcept {
    if (plan.unit_index >= models.presentation.units.size())
        return std::nullopt;
    const auto& motion = models.presentation.units[plan.unit_index];
    const auto& state = motion.state;
    const auto& source_model = plan.model.instance->model_handle();
    const auto& copy_model = motion.instance.model_handle();
    const auto revision = motion.instance.materialization_revision();
    if (!motion.seen || !motion.rig_valid || motion.rig_primed || motion.blended_draw == 0 ||
        motion.blended_draw == models.presentation.draw || revision == 0 ||
        motion.tick != models.presentation.tick ||
        motion.instance_generation != plan.preplanning_generation ||
        state.pieces.size() != motion.instance.pieces().size() || state.image_builds == 0 ||
        (state.image.sprite.data == nullptr && !state.deferred_image) || state.finer ||
        state.build_bands || state.image_unfinished || plan.preplanning_owner == 0 ||
        plan.model.instance->owner_token() != plan.preplanning_owner ||
        motion.instance.owner_token() != plan.preplanning_owner || !source_model || !copy_model ||
        source_model.get() != copy_model.get() || source_model.owner_before(copy_model) ||
        copy_model.owner_before(source_model) ||
        plan.model.instance->root_piece() != motion.instance.root_piece())
        return std::nullopt;
    return revision;
}

/// Checks that the current owned copy alone can satisfy this GPU metadata draw.
/// @param models the match's current presentation histories
/// @param frame the versioned metadata policy and immutable supported-type registry
/// @param plan the freshly placed visible copy and its canonical original
/// @param geometry_needed whether the original's current vectors need an update
/// @return true when original-only debt leaves all current draw and effect consumers safe
bool copy_supplies_model_draw(
    const MatchModels& models,
    const UnitPlanFrame& frame,
    const UnitPlan& plan,
    bool geometry_needed
) noexcept {
    if (!frame.defer_geometry || !frame.shadow_type_supported ||
        plan.unit_index == frame.probe_unit || plan.unit_index >= models.presentation.units.size())
        return false;
    const auto& model = plan.model;
    const auto& shown = plan.shown;
    const auto& motion = models.presentation.units[plan.unit_index];
    // Effects can use Instance dirtiness without consulting renderer obligations.
    // A root-only renderer invalidation therefore keeps the eager original path.
    if ((geometry_needed && !model.instance->transforms_dirty()) ||
        shown.instance != &motion.instance || shown.state != &motion.state ||
        shown.unit != &motion.record || motion.blended_draw != models.presentation.draw ||
        (model.unit->flags & OA_UNIT_FLAG_SELECTED) != 0 ||
        (shown.unit->flags & OA_UNIT_FLAG_SELECTED) != 0 ||
        (model.unit->state_flags & model_render::unit_state_cloaked) != 0 ||
        (shown.unit->state_flags & model_render::unit_state_cloaked) != 0 ||
        oa::app::drawn_by_pack_shader(*shown.unit))
        return false;
    ModelDraw original, copy;
    original.model = model;
    copy.model = shown;
    return geometry_shadow_metadata_candidate(original, frame.sea_level) &&
           geometry_shadow_metadata_candidate(copy, frame.sea_level) &&
           frame.shadow_type_supported(frame.shadow_type_context, shown);
}

/// Prepares immutable object boxes once on the caller thread, before workers.
const preplanning_visibility::Geometry*
preplanning_geometry(MatchModels& models, const model_render::ModelRef& model) {
    auto& state = models.preplanning_visibility;
    if (!state.view || state.geometry_unavailable || !model.instance)
        return nullptr;
    const auto& handle = model.instance->model_handle();
    if (!handle)
        return nullptr;
    try {
        auto [entry, inserted] = state.geometry.try_emplace(handle.get());
        if (inserted)
            entry->second = preplanning_visibility::prepare_geometry(handle);
        return entry->second.model ? &entry->second : nullptr;
    } catch (const std::bad_alloc&) {
        state.geometry_unavailable = true;
        return nullptr;
    }
}

/// Omits an invisible presentation copy; the caller resolves its original when required.
bool omit_presented_model(
    MatchModels& models,
    model_render::ModelRenderer& renderer,
    const UnitPlanFrame& frame,
    UnitPlan& plan,
    PreplanningVisibility::Worker* worker
) {
    const plan_work::Span work_span(plan_work::Phase::omission_proof);
    if (!worker || !frame.preplanning || !frame.preplanning->view ||
        !frame.preplanning->budget_safe || !frame.preplanning_sight || !plan.from_copies ||
        plan.linked || !plan.preplanning_geometry || frame.snapshot_unlinked_vertices ||
        !frame.shadow_type_supported || plan.unit_index == frame.probe_unit ||
        plan.unit_index >= models.presentation.units.size())
        return false;
    const auto& shown = plan.shown;
    const auto& motion = models.presentation.units[plan.unit_index];
    if (!shown.instance || !shown.state || !shown.unit || shown.instance != &motion.instance ||
        !motion.seen || !motion.rig_valid || motion.blended_draw != models.presentation.draw ||
        motion.instance_generation != plan.preplanning_generation ||
        !frame.shadow_type_supported(frame.shadow_type_context, shown) ||
        renderer.ground_height == nullptr)
        return false;
    // Keep the copy's threshold/cache invalidation where its update would
    // put them. Its vertex and image planning stay lazy after a proof;
    // ingress or a classic retry runs that ordinary planning in full.
    model_render::set_model_shift(
        shown, {shown.unit->bank, static_cast<int16_t>(shown.unit->heading), shown.unit->pitch}
    );
    constexpr float fixed_scale = 65536;
    const auto& position = shown.unit->position;
    const auto fog = renderer_live_sight::fog_at(
        *frame.preplanning_sight,
        static_cast<int32_t>(position.x / fixed_scale),
        static_cast<int32_t>(position.z / fixed_scale - position.y / fixed_scale * 0.5F)
    );
    preplanning_visibility::Eligibility gate;
    gate.enhanced = gate.local = gate.rig_resolved = gate.ground_resolved =
        gate.gpu_type_supported = gate.budget_safe = gate.native_geometry_resolved =
            gate.ordinary_model_path = true;
    gate.fog_seen = fog == renderer_live_sight::Fog::seen;
    gate.frame = models.presentation.draw;
    gate.owner_token = plan.preplanning_owner;
    gate.generation = plan.preplanning_generation;
    gate.rig_generation = motion.instance_generation;
    gate.sea_level = frame.sea_level;
    gate.ground_height = renderer.ground_height(renderer.user, position);
    if (!preplanning_visibility::raw_rejection_proof(
            *plan.preplanning_geometry,
            shown,
            shown.state->shift,
            *frame.preplanning->view,
            gate,
            worker->scratch,
            frame.defer_geometry
        ))
        return false;
    plan.draw = {};
    plan.draw.model = shown;
    plan.draw.shown_position = position;
    plan.draw.preplan_omitted = true;
    plan.carried.clear();
    plan.adds_draw = true;
    ++worker->omitted_count;
    return true;
}

/// Omits completed whole-tick geometry only after ordinary planning's side effects.
bool omit_completed_model(
    MatchModels& models,
    const UnitPlanFrame& frame,
    UnitPlan& plan,
    PreplanningVisibility::Worker* worker
) {
    const plan_work::Span work_span(plan_work::Phase::omission_proof);
    if (!worker || !frame.preplanning || !frame.preplanning->view ||
        !frame.preplanning->budget_safe || !frame.preplanning_sight || plan.from_copies ||
        models.presentation.fraction != whole_tick || plan.linked || !plan.carried.empty() ||
        frame.snapshot_unlinked_vertices || !frame.shadow_type_supported ||
        plan.unit_index == frame.probe_unit || plan.unit_index >= models.presentation.units.size())
        return false;
    const auto& shown = plan.draw.model;
    const auto& motion = models.presentation.units[plan.unit_index];
    if (!shown.instance || !shown.state || !shown.unit || shown.instance != plan.model.instance ||
        shown.state != plan.model.state || shown.unit != plan.model.unit || !motion.seen ||
        !motion.rig_valid || motion.tick != models.presentation.tick ||
        motion.instance_generation != plan.preplanning_generation ||
        !frame.shadow_type_supported(frame.shadow_type_context, shown))
        return false;
    constexpr float fixed_scale = 65536;
    const auto& position = shown.unit->position;
    const auto fog = renderer_live_sight::fog_at(
        *frame.preplanning_sight,
        static_cast<int32_t>(position.x / fixed_scale),
        static_cast<int32_t>(position.z / fixed_scale - position.y / fixed_scale * 0.5F)
    );
    preplanning_visibility::Eligibility gate;
    gate.enhanced = gate.local = gate.rig_resolved = gate.ground_resolved =
        gate.gpu_type_supported = gate.budget_safe = gate.native_geometry_resolved =
            gate.ordinary_model_path = true;
    gate.fog_seen = fog == renderer_live_sight::Fog::seen;
    gate.frame = models.presentation.draw;
    gate.owner_token = plan.preplanning_owner;
    gate.generation = plan.preplanning_generation;
    gate.rig_generation = motion.instance_generation;
    gate.sea_level = frame.sea_level;
    gate.ground_height = plan.draw.plan.model.ground;
    if (!preplanning_visibility::completed_rejection_proof(
            plan.draw, *frame.preplanning->view, gate, worker->scratch
        ))
        return false;
    // Keep the original's transforms, image/cache state and completed plan.
    // Only Scene emission changes; a failed consumer repeats ordinary planning.
    plan.draw.plan.linked.drawn = false;
    plan.draw.preplan_omitted = true;
    ++worker->whole_tick_postplan_omitted_count;
    return true;
}

/// Freezes an invisible original's presentation until a real consumer needs it.
/// Cached animation does not build images or vectors while every contribution is outside.
bool defer_invisible_model(
    MatchModels& models,
    model_render::ModelRenderer& renderer,
    const UnitPlanFrame& frame,
    UnitPlan& plan,
    PreplanningVisibility::Worker* worker,
    DeferredModelGeometry* deferred
) {
    const plan_work::Span work_span(plan_work::Phase::omission_proof);
    if (!deferred || !worker || !frame.defer_geometry || !frame.checked_integer_rotation ||
        !frame.preplanning || !frame.preplanning->view || !frame.preplanning->budget_safe ||
        !frame.preplanning_sight || plan.from_copies || plan.linked || !plan.preplanning_geometry ||
        frame.snapshot_unlinked_vertices || frame.level != model_render::UnitSupersampling::off ||
        !frame.live_world || !frame.shadow_type_supported || !renderer.ground_height ||
        plan.unit_index == frame.probe_unit || plan.unit_index >= models.presentation.units.size())
        return false;
    const auto& model = plan.model;
    const auto& motion = models.presentation.units[plan.unit_index];
    if (!motion.seen || !motion.rig_valid || motion.tick != models.presentation.tick ||
        motion.instance_generation != plan.preplanning_generation ||
        deferred->generation != plan.preplanning_generation ||
        model.instance->pieces().size() > DeferredModelGeometries::maximum_pieces ||
        model.state->finer || model.state->build_bands || model.state->image_unfinished ||
        !frame.shadow_type_supported(frame.shadow_type_context, model))
        return false;
    model_render::set_model_shift(
        model, {model.unit->bank, static_cast<int16_t>(model.unit->heading), model.unit->pitch}
    );
    constexpr float fixed_scale = 65536;
    const auto& position = model.unit->position;
    const auto fog = renderer_live_sight::fog_at(
        *frame.preplanning_sight,
        static_cast<int32_t>(position.x / fixed_scale),
        static_cast<int32_t>(position.z / fixed_scale - position.y / fixed_scale * 0.5F)
    );
    preplanning_visibility::Eligibility gate;
    gate.enhanced = gate.local = gate.rig_resolved = gate.ground_resolved =
        gate.gpu_type_supported = gate.budget_safe = gate.native_geometry_resolved =
            gate.ordinary_model_path = true;
    gate.fog_seen = fog == renderer_live_sight::Fog::seen;
    gate.frame = models.presentation.draw;
    gate.owner_token = plan.preplanning_owner;
    gate.generation = plan.preplanning_generation;
    gate.rig_generation = motion.instance_generation;
    gate.sea_level = frame.sea_level;
    gate.ground_height = renderer.ground_height(renderer.user, position);
    const bool geometry_needed = deferred->fresh_geometry || model.state->transforms_dirty ||
                                 model.instance->transforms_dirty();
    // A newer effect can leave current geometry at its exact root rotation.
    // When no update is due, prove against those actual vectors, not an older shift.
    const bool outside = geometry_needed
                             ? preplanning_visibility::raw_rejection_proof(
                                   *plan.preplanning_geometry,
                                   model,
                                   model.state->shift,
                                   *frame.preplanning->view,
                                   gate,
                                   worker->scratch
                               )
                             : preplanning_visibility::detail::rejection_proof_with_bounds(
                                   model, *frame.preplanning->view, gate, [&] {
                                       return preplanning_visibility::bound_completed_instance(
                                           *model.instance, worker->scratch
                                       );
                                   }
                               );
    if (!outside)
        return false;
    deferred->freeze_current(*model.instance, geometry_needed, false);
    model.state->transforms_dirty = false;
    plan.draw = {};
    plan.draw.model = model;
    plan.draw.shown_position = position;
    plan.draw.plan.level = model_render::UnitSupersampling::off;
    plan.draw.plan.covered = {0, 0, -1, -1};
    plan.draw.plan.model.ground = gate.ground_height;
    plan.draw.plan.linked.unlit = plan.idle;
    plan.draw.preplan_omitted = true;
    plan.carried.clear();
    plan.adds_draw = true;
    ++worker->whole_tick_preplan_omitted_count;
    if (geometry_needed)
        ++worker->deferred_geometry_count;
    return true;
}

// The units a drawing thread takes at a time to plan: few enough that the
// threads finish a frame's units together, and enough that taking them
// costs little.
constexpr uint32_t kUnitsPerPlanItem = 4;

/// Keeps the vertex buffers of the last frame's model draws for this
/// frame's (UnitPlans::spare_vertices), before the list is emptied; those
/// the last frame left over go.
///
/// @param[in,out] plans the frame's unit plans
/// @param[in,out] list the draw list, still holding the last frame's draws
void keep_spare_vertices(UnitPlans& plans, WorldDrawList& list) {
    plans.spare_vertices.clear();
    for (auto& drawn : list.models)
        if (drawn.shown_vertices.capacity() != 0)
            plans.spare_vertices.push_back(std::move(drawn.shown_vertices));
}

/// Hands a model draw one of the kept vertex buffers, when it holds none.
///
/// @param[in,out] plans the frame's unit plans
/// @param[in,out] drawn the draw
void give_spare_vertices(UnitPlans& plans, ModelDraw& drawn) {
    if (drawn.shown_vertices.capacity() != 0 || plans.spare_vertices.empty())
        return;
    drawn.shown_vertices = std::move(plans.spare_vertices.back());
    plans.spare_vertices.pop_back();
}

/// Returns the bridge region a model's draw may touch (unit_region), from
/// its last transforms.
///
/// @param[in,out] models the match's renderer state
/// @param renderer the renderer, whose camera and origin place the model
/// @param live_world the live renderer draws the frame's list
/// @param model the model
/// @param level how finely it is drawn
/// @return the region; an empty one where the live renderer draws a model
///     at the game's pixels, which takes no part of the bridge. Sampled
///     plans keep it, for the bounds their finer images are prepared in.
oa::Rect32 model_region(
    MatchModels& models,
    const model_render::ModelRenderer& renderer,
    bool live_world,
    const model_render::ModelRef& model,
    model_render::UnitSupersampling level
) {
    if (live_world && level == model_render::UnitSupersampling::off)
        return oa::Rect32{};
    return unit_region(renderer, model, terrain_height(&models, model.unit->position));
}

/// Readies a model and works out its draw for the frame's list
/// (plan_unit_supersampled), with what the live renderer draws it from.
///
/// @param[in,out] renderer the renderer of the thread that plans it
/// @param bridge the frame's model bridge
/// @param frame what every plan of the frame reads
/// @param model the model
/// @param region the bridge region its draw may touch (model_region)
/// @param idle its movement state stands still
/// @param level how finely it is drawn
/// @param stand_in the place of a 3D feature's stand-in record in the list;
///     -1 for a unit
/// @param snapshot_vertices captures transforms that later planning may change
/// @param[out] drawn its draw, made afresh; the vertex buffers it holds are
///     reused for its pieces' vertices
/// @param[out] carried a record of each unit it carries where the live
///     renderer draws the list; emptied first
void plan_model(
    model_render::ModelRenderer& renderer,
    const model_render::RgbBridge& bridge,
    const UnitPlanFrame& frame,
    const model_render::ModelRef& model,
    const oa::Rect32& region,
    bool idle,
    model_render::UnitSupersampling level,
    int32_t stand_in,
    bool snapshot_vertices,
    ModelDraw& drawn,
    std::vector<ModelDraw>& carried
) {
    auto vertices = std::move(drawn.shown_vertices);
    drawn = {};
    drawn.model = model;
    drawn.stand_in = stand_in;
    carried.clear();
    // Unfinished images can retain moving pieces from an earlier build;
    // linked models compose their cargo. Keep those cached pixels ready.
    auto image_plan = stand_in < 0 && model.unit->build_remaining == 0.0F &&
                              model.unit->attach_parent == 0 && model.unit->attach_first_child == 0
                          ? frame.image_plan
                          : model_render::ModelImagePlan::pixels;
    const bool verified_geometry_shadow =
        image_plan == model_render::ModelImagePlan::pixels &&
        (frame.card_draws_faces || frame.shadow_type_supported != nullptr) &&
        geometry_shadow_metadata_candidate(drawn, frame.sea_level) &&
        (frame.card_draws_faces || frame.shadow_type_supported(frame.shadow_type_context, model));
    if (verified_geometry_shadow)
        image_plan = model_render::ModelImagePlan::metadata;
    const auto work_phase = image_plan == model_render::ModelImagePlan::metadata
                                ? plan_work::Phase::model_plan_metadata
                                : plan_work::Phase::model_plan_pixels;
    const auto builds_before = plan_work::recording() ? model.state->image_builds : 0;
    plan_work::Span work_span(work_phase);
    model_render::plan_unit_supersampled(
        renderer,
        bridge,
        model,
        region,
        idle,
        level,
        drawn.plan,
        image_plan,
        verified_geometry_shadow ? model_render::ModelShadowSource::verified_geometry
                                 : model_render::ModelShadowSource::cached_image
    );
    work_span.stop();
    // Carried and finer images have their own states; this counts the model's state only.
    if (plan_work::recording())
        plan_work::count(
            image_plan == model_render::ModelImagePlan::metadata
                ? plan_work::Work::metadata_image_builds
                : plan_work::Work::pixel_image_builds,
            model.state->image_builds - builds_before
        );
    if (frame.live_renderer && drawn.plan.linked.drawn) {
        drawn.shown_position = model.unit->position;
        if (snapshot_vertices) {
            const auto pieces = model.instance->pieces();
            vertices.resize(pieces.size());
            for (std::size_t piece = 0; piece < pieces.size(); ++piece)
                vertices[piece].assign(
                    pieces[piece].transformed_vertices.begin(),
                    pieces[piece].transformed_vertices.end()
                );
            drawn.shown_vertices = std::move(vertices);
        }
    }
    if (stand_in >= 0)
        drawn.model.unit = nullptr;
    if (frame.live_world && drawn.plan.linked.drawn) {
        // Classic drawing composites attached units into the parent's
        // image. The live scene needs their own geometry records, using
        // the attachment transforms already prepared with the parent.
        const bool unlit = drawn.plan.linked.unlit;
        for (const auto& child : drawn.plan.model.carried) {
            if (!child.model.instance || !child.model.unit)
                continue;
            ModelDraw& attached = carried.emplace_back();
            attached.model = child.model;
            attached.plan.linked = {true, unlit};
            attached.shown_position = child.model.unit->position;
            for (const auto& piece : child.model.instance->pieces())
                attached.shown_vertices.push_back(piece.transformed_vertices);
        }
    }
}

/// Plans a unit for the frame's list: readies its model, or its copies
/// placed between the ticks or on its playout, as a draw of it readies
/// them, and works out its model draw (UnitPlan::draw).
///
/// Only the unit's own instance, draw state and copies change, and those of
/// the units it carries; besides them the plan reads the unit's record, the
/// world's records, the terrain's heights and the renderer's settings, and
/// builds in the renderer's composite. Only a unit that carries others
/// reaches another unit's model, through the renderer's model_of, which
/// reads the presentation's blending flag; only units that carry or are
/// carried (UnitPlan::linked) set it.
///
/// @param[in,out] models the match's renderer state
/// @param[in,out] renderer the renderer of the thread that plans it
/// @param frame what every plan of the frame reads
/// @param[in,out] plan the unit, as found in the draw order; takes what it
///     is drawn as and its draw
/// @param transforms this worker's exact geometry cache; null keeps native rebuilds
void plan_unit_model(
    MatchModels& models,
    model_render::ModelRenderer& renderer,
    const UnitPlanFrame& frame,
    UnitPlan& plan,
    ModelTransformCache* transforms,
    PreplanningVisibility::Worker* preplanning_worker
) {
    const plan_work::UnitSampling work_sample(plan.unit_index);
    const auto& model = plan.model;
    plan.shown = model;
    plan.adds_draw = false;
    if (model.instance == nullptr)
        return;
    plan_work::count(plan_work::Work::unit_plans);
    if (plan.from_copies)
        plan_work::count(plan_work::Work::copy_plans);
    if (plan.linked)
        plan_work::count(plan_work::Work::linked_plans);
    auto* deferred = plan.unit_index < models.deferred_geometry.units.size()
                         ? &models.deferred_geometry.units[plan.unit_index]
                         : nullptr;
    if (deferred)
        deferred->observe_fresh(*model.instance);
    const auto update = [&](const model_render::ModelRef& shown) {
        const bool original = shown.instance == model.instance;
        const plan_work::Span work_span(
            original ? plan_work::Phase::source_update : plan_work::Phase::copy_update
        );
        if (shown.state->transforms_dirty || shown.instance->transforms_dirty())
            plan_work::count(
                original ? plan_work::Work::source_updates_dirty
                         : plan_work::Work::copy_updates_dirty
            );
        if (plan.linked || transforms == nullptr) {
            model_render::update_linked_transforms(renderer, shown);
            return;
        }
        const auto& unit = *shown.unit;
        // The effective shift retains the ordinary small-angle threshold;
        // world position and owner identity never enter model-space geometry.
        model_render::set_model_shift(
            shown, {unit.bank, static_cast<int16_t>(unit.heading), unit.pitch}
        );
        if (shown.state->transforms_dirty || shown.instance->transforms_dirty()) {
            if (transforms->reuse(*shown.instance, shown.state->shift)) {
                plan_work::count(plan_work::Work::transform_cache_hits);
            } else {
                const bool prefix = frame.checked_integer_rotation &&
                                    shown.instance->root_transforms_changed(shown.state->shift);
                const bool root_reused =
                    prefix && transforms->reuse_root_prefix(*shown.instance, shown.state->shift);
                if (root_reused) {
                    plan_work::count(plan_work::Work::root_prefix_hits);
                } else {
                    plan_work::count(plan_work::Work::transform_rebuilds);
                    shown.instance->rebuild_transforms(
                        shown.state->shift, frame.checked_integer_rotation
                    );
                    if (prefix)
                        transforms->remember_root_prefix(*shown.instance, shown.state->shift);
                    else if (frame.checked_integer_rotation)
                        transforms->remember_incremental(*shown.instance, shown.state->shift);
                    else
                        transforms->remember(*shown.instance, shown.state->shift);
                }
            }
            shown.state->transforms_dirty = false;
        }
    };
    const auto note = [&](const model_render::ModelRef& shown) {
        const plan_work::Span work_span(
            shown.instance == model.instance ? plan_work::Phase::source_note
                                             : plan_work::Phase::copy_note
        );
        model_render::note_piece_changes(shown);
    };
    // Resolve only current inputs. Frozen offscreen image history is discarded
    // before a genuine image or a classic/sample region can consume the model.
    const auto consume_original = [&] {
        if (!deferred)
            return;
        const bool fresh = deferred->fresh_geometry || deferred->fresh_source_images;
        if (deferred->fresh_source_images) {
            invalidate_model_images(*model.state);
            deferred->fresh_source_images = false;
        }
        if (deferred->fresh_geometry)
            model.state->transforms_dirty = true;
        if (fresh)
            update(model);
        deferred->fresh_geometry = false;
        deferred->revision = model.instance->materialization_revision();
    };
    const auto consume_copy = [&] {
        if (deferred && deferred->fresh_copy_images) {
            invalidate_model_images(*plan.shown.state);
            deferred->fresh_copy_images = false;
        }
    };
    const auto try_root_prefix = [&](const model_render::ModelRef& shown, bool copied) {
        if (!frame.root_prefix_enabled || !transforms || !deferred ||
            deferred->instance != model.instance ||
            deferred->generation != plan.preplanning_generation || !frame.live_world ||
            !frame.live_renderer || plan.linked || frame.snapshot_unlinked_vertices ||
            frame.level != model_render::UnitSupersampling::off ||
            plan.unit_index == frame.probe_unit || !frame.preplanning ||
            !frame.preplanning->budget_safe || !frame.shadow_type_supported ||
            plan.preplanning_owner == 0 ||
            model.instance->owner_token() != plan.preplanning_owner || !shown.instance ||
            !shown.state || !shown.unit || !shown.def ||
            shown.instance->owner_token() != plan.preplanning_owner || shown.state->finer ||
            shown.state->build_bands || shown.state->image_unfinished ||
            copied != (shown.instance != model.instance) ||
            (shown.unit->state_flags & model_render::unit_state_cloaked) != 0 ||
            oa::app::drawn_by_pack_shader(*shown.unit))
            return false;
        ModelDraw candidate;
        candidate.model = shown;
        candidate.shown_position = shown.unit->position;
        if (!geometry_shadow_metadata_candidate(candidate, frame.sea_level) ||
            !frame.shadow_type_supported(frame.shadow_type_context, shown))
            return false;
        model_render::set_model_shift(
            shown, {shown.unit->bank, static_cast<int16_t>(shown.unit->heading), shown.unit->pitch}
        );
        auto recipe = transforms->find_root_prefix_recipe(*shown.instance, shown.state->shift);
        if (!recipe)
            return false;
        const int32_t ground = renderer.ground_height
                                   ? renderer.ground_height(renderer.user, shown.unit->position)
                                   : 0;
        if (!publish_root_prefix_draw(
                model, shown, *deferred, std::move(*recipe), ground, plan.idle, plan.draw
            ))
            return false;
        plan.carried.clear();
        plan.adds_draw = true;
        plan_work::count(plan_work::Work::root_prefix_hits);
        return true;
    };
    if (plan.from_copies) {
        const bool carried = model.unit->attach_parent != 0;
        const bool may_freeze =
            frame.defer_geometry && frame.level == model_render::UnitSupersampling::off &&
            frame.live_world && !plan.linked && !frame.snapshot_unlinked_vertices &&
            frame.preplanning && frame.preplanning->view && frame.preplanning->budget_safe &&
            deferred && deferred->generation == plan.preplanning_generation &&
            model.instance->pieces().size() <= DeferredModelGeometries::maximum_pieces &&
            !model.state->finer && !model.state->build_bands && !model.state->image_unfinished;
        const auto warm_copy_revision = may_freeze && deferred->instance == model.instance
                                            ? warm_owned_model_copy(models, plan)
                                            : std::nullopt;
        if (!may_freeze) {
            consume_original();
            note(model);
            if (!carried)
                update(model);
        } else {
            // Tracking the inexpensive effective root keeps the rejection proof
            // and fresh ingress on the same thresholded orientation.
            model_render::set_model_shift(
                model,
                {model.unit->bank, static_cast<int16_t>(model.unit->heading), model.unit->pitch}
            );
        }
        std::optional<Blending> blending;
        if (plan.linked)
            blending.emplace(models.presentation);
        {
            const plan_work::Span work_span(plan_work::Phase::copy_place);
            plan.shown = unit_copies(models, plan.unit_index, model, plan.pose);
        }
        if (!may_freeze) {
            consume_copy();
            note(plan.shown);
        }
        if (carried)
            return;
        const bool omitted =
            omit_presented_model(models, renderer, frame, plan, preplanning_worker);
        if (omitted && may_freeze) {
            const bool needed = deferred->fresh_geometry || model.state->transforms_dirty ||
                                model.instance->transforms_dirty();
            deferred->freeze_current(*model.instance, needed, true);
            model.state->transforms_dirty = false;
            if (needed) {
                ++preplanning_worker->deferred_geometry_count;
                ++preplanning_worker->copy_deferred_geometry_count;
            }
            return;
        }
        if (may_freeze && !omitted && try_root_prefix(plan.shown, true))
            return;
        if (may_freeze) {
            const bool needed = deferred->fresh_geometry || model.state->transforms_dirty ||
                                model.instance->transforms_dirty();
            // Compatible take_pose updates raw pose only. A changed model/root/piece
            // layout replaces geometry and advances its revision, keeping ingress eager.
            const bool compatible_copy =
                warm_copy_revision &&
                plan.shown.instance->materialization_revision() == *warm_copy_revision;
            if (compatible_copy && copy_supplies_model_draw(models, frame, plan, needed)) {
                deferred->freeze_original(*model.instance, needed);
            } else {
                consume_original();
                note(model);
                update(model);
            }
            consume_copy();
            note(plan.shown);
        }
        if (omitted)
            return;
        update(plan.shown);
        plan_model(
            renderer,
            models.bridge,
            frame,
            plan.shown,
            model_region(models, renderer, frame.live_world, plan.shown, frame.level),
            plan.idle,
            frame.level,
            -1,
            plan.linked || frame.snapshot_unlinked_vertices,
            plan.draw,
            plan.carried
        );
        plan.adds_draw = true;
        return;
    }
    if (defer_invisible_model(models, renderer, frame, plan, preplanning_worker, deferred))
        return;
    if (try_root_prefix(model, false))
        return;
    consume_original();
    note(model);
    if (!plan.linked && transforms != nullptr)
        update(model);
    plan_model(
        renderer,
        models.bridge,
        frame,
        model,
        model_region(models, renderer, frame.live_world, model, frame.level),
        plan.idle,
        frame.level,
        -1,
        plan.linked || frame.snapshot_unlinked_vertices,
        plan.draw,
        plan.carried
    );
    plan.adds_draw = true;
    std::ignore = omit_completed_model(models, frame, plan, preplanning_worker);
}

/// Plans a run of the frame's units (plan_unit_model) on the drawing
/// threads, before the draw list takes them in their order.
///
/// A unit that carries others reaches their models, so the units that
/// carry or are carried, and any unit a carrier of the run carries, are
/// planned first, one after another in the run's order, by one thread.
/// Every other unit's plan reaches its own model alone, so the others are
/// taken kUnitsPerPlanItem at a time by whichever thread is free. Each
/// thread plans with a renderer of its own: the first with the models'
/// renderer, each other with the renderer of a band after the first
/// (MatchModels::band_scratch), the frame's settings copied in. Each
/// thread binds the models' display and rounds as the ticks do, since the
/// plans rebuild piece placements the match reads. What a plan builds in
/// its renderer's composite it builds over a cleared part, so neither the
/// thread nor the order of the units changes a byte of what each plan
/// works out, and any number of threads plans the run as one does. A
/// thread that fails lets the others finish; the failure of the first item
/// in order that failed is then thrown on the calling thread.
///
/// @param[in,out] models the match's renderer state; unit_plans.run names
///     the run's places in unit_plans.plans, each found in the draw order
/// @param frame what every plan of the frame reads
/// @param pool the drawing threads; null plans on the calling thread alone
void plan_unit_draws(
    MatchModels& models, const UnitPlanFrame& frame, oa::platform::job_pool::Pool* pool
) {
    plan_work::Span prepare_span(plan_work::Phase::run_prepare, true);
    auto& unit_plans = models.unit_plans;
    const oa::World& world = models.offline->world().record;
    // The units that the run's carriers carry, which their plans reach.
    ++unit_plans.runs;
    if (unit_plans.carried_in_run.size() < world.unit_slot_count)
        unit_plans.carried_in_run.resize(world.unit_slot_count);
    for (const auto place : unit_plans.run) {
        const auto* unit = unit_plans.plans[place].model.unit;
        if (unit == nullptr)
            continue;
        for (const oa::Unit* child = oa::world_unit(&world, unit->attach_first_child);
             child != nullptr;
             child = oa::world_unit(&world, child->attach_next))
            unit_plans.carried_in_run[oa::world_unit_slot(&world, child)] = unit_plans.runs;
    }
    unit_plans.order.clear();
    for (const auto place : unit_plans.run) {
        auto& plan = unit_plans.plans[place];
        const auto* unit = plan.model.unit;
        plan.linked =
            unit != nullptr && (unit->attach_parent != 0 || unit->attach_first_child != 0 ||
                                unit_plans.carried_in_run[plan.unit_index] == unit_plans.runs);
        // Exclusive original and presentation instances stay unchanged
        // until this draw's scene consumes them. Only shared attachment
        // plans need their own vertex buffers.
        if (frame.live_renderer && (plan.linked || frame.snapshot_unlinked_vertices))
            give_spare_vertices(unit_plans, plan.draw);
        if (plan.linked)
            unit_plans.order.push_back(place);
    }
    const auto linked = static_cast<uint32_t>(unit_plans.order.size());
    for (const auto place : unit_plans.run)
        if (!unit_plans.plans[place].linked)
            unit_plans.order.push_back(place);
    const auto units = static_cast<uint32_t>(unit_plans.order.size());
    // The linked units are the first item, when there are any.
    const uint32_t first_item = linked != 0 ? 1U : 0U;
    const uint32_t items =
        first_item + oa::platform::job_pool::bands_of_rows(units - linked, kUnitsPerPlanItem);
    if (items == 0)
        return;
    const uint32_t threads =
        pool != nullptr ? std::min(pool->threads(), oa::platform::job_pool::max_threads) : 1U;
    const uint32_t bands = std::min(threads, items);
    const bool reuse_transforms = frame.live_renderer && !frame.snapshot_unlinked_vertices;
    auto& preplanning_workers = models.preplanning_visibility.workers;
    bool preplanning_ready = frame.preplanning && frame.preplanning->view.has_value();
    if (preplanning_ready)
        try {
            preplanning_workers.resize(bands);
            for (auto& worker : preplanning_workers) {
                worker.omitted_count = 0;
                worker.whole_tick_postplan_omitted_count = 0;
                worker.whole_tick_preplan_omitted_count = 0;
                worker.deferred_geometry_count = 0;
                worker.copy_deferred_geometry_count = 0;
            }
        } catch (const std::bad_alloc&) {
            preplanning_ready = false;
        }
    if (reuse_transforms && models.transform_caches.size() < bands)
        models.transform_caches.resize(bands);
    if (models.band_scratch.size() + 1 < bands)
        models.band_scratch.resize(bands - 1);
    for (uint32_t band = 1; band < bands; ++band)
        model_render::copy_renderer_settings(
            models.renderer, models.band_scratch[band - 1].renderer
        );
    const auto& program_control = oa::base::float_precision::program_float_control().saved;
    std::atomic<uint32_t> next_item{0};
    // Each thread notes the first item it failed on, and why.
    std::array<std::pair<uint32_t, std::string>, oa::platform::job_pool::max_threads> failures{};
    const bool measured = plan_work::recording();
    std::optional<std::array<plan_work::Collector, oa::platform::job_pool::max_threads>>
        work_collectors;
    if (measured) {
        work_collectors.emplace();
        for (uint32_t band = 0; band < bands; ++band) {
            (*work_collectors)[band].counts.frame_id = plan_work::source_frame();
            (*work_collectors)[band].sample = false;
        }
    }
    prepare_span.stop();
    plan_work::Span wait_span(plan_work::Phase::run_wait, true);
    oa::platform::job_pool::run_bands(
        bands > 1 ? pool : nullptr, bands, [&](uint32_t band) noexcept {
            const plan_work::Binding work_binding(measured ? &(*work_collectors)[band] : nullptr);
            const plan_work::Span worker_span(plan_work::Phase::worker_plan, true);
            auto& renderer = band == 0 ? models.renderer : models.band_scratch[band - 1].renderer;
            oa::present::DisplayContext* bound = oa::present::display_context();
            oa::present::bind_display(&models.display.context);
            oa::base::float_precision::restore_float_control(program_control);
            auto* transforms = reuse_transforms ? &models.transform_caches[band] : nullptr;
            if (transforms)
                transforms->begin_frame();
            auto& failure = failures[band];
            for (uint32_t item = next_item.fetch_add(1, std::memory_order_relaxed); item < items;
                 item = next_item.fetch_add(1, std::memory_order_relaxed)) {
                const bool linked_item = first_item != 0 && item == 0;
                const uint32_t begin =
                    linked_item ? 0U : linked + (item - first_item) * kUnitsPerPlanItem;
                const uint32_t end =
                    linked_item ? linked : std::min(units, begin + kUnitsPerPlanItem);
                try {
                    for (uint32_t at = begin; at < end; ++at) {
                        plan_unit_model(
                            models,
                            renderer,
                            frame,
                            unit_plans.plans[unit_plans.order[at]],
                            transforms,
                            preplanning_ready ? &preplanning_workers[band] : nullptr
                        );
                        const auto& completed = unit_plans.plans[unit_plans.order[at]];
                        if (completed.adds_draw && completed.draw.preplan_omitted)
                            plan_work::count(plan_work::Work::omitted_plans);
                    }
                } catch (const std::exception& error) {
                    if (failure.second.empty())
                        failure = {
                            item, error.what()[0] != '\0' ? error.what() : "a unit's plan failed"
                        };
                } catch (...) {
                    if (failure.second.empty())
                        failure = {item, "a unit's plan failed"};
                }
            }
            oa::present::bind_display(bound);
        }
    );
    wait_span.stop();
    if (measured)
        for (uint32_t band = 0; band < bands; ++band)
            plan_work::merge_active((*work_collectors)[band].counts);
    if (preplanning_ready)
        for (const auto& worker : preplanning_workers) {
            models.preplanning_visibility.copy_preplan_omitted_count += worker.omitted_count;
            models.preplanning_visibility.whole_tick_preplan_omitted_count +=
                worker.whole_tick_preplan_omitted_count;
            models.preplanning_visibility.deferred_geometry_count += worker.deferred_geometry_count;
            models.preplanning_visibility.copy_deferred_geometry_count +=
                worker.copy_deferred_geometry_count;
            models.preplanning_visibility.whole_tick_postplan_omitted_count +=
                worker.whole_tick_postplan_omitted_count;
            models.preplanning_visibility.omitted_count +=
                worker.omitted_count + worker.whole_tick_postplan_omitted_count +
                worker.whole_tick_preplan_omitted_count;
        }
    const std::pair<uint32_t, std::string>* first_failure = nullptr;
    for (uint32_t band = 0; band < bands; ++band)
        if (!failures[band].second.empty() &&
            (first_failure == nullptr || failures[band].first < first_failure->first))
            first_failure = &failures[band];
    if (first_failure != nullptr)
        throw std::runtime_error("cannot plan the battlefield's units: " + first_failure->second);
}

/// Makes the draws whose root-prefix recipe a turned view's scene refuses
/// ordinary pixel plans (resolve_root_prefix_fallbacks).
///
/// @param[in,out] models the current match renderer and its completed draw list
/// @param supported whether the scene takes a draw's recipe
template <class Supported>
void resolve_refused_root_prefixes(MatchModels& models, const Supported& supported) {
    for (auto& draw : models.draws.models) {
        if (!draw.root_prefix || supported(draw, *draw.root_prefix))
            continue;
        const auto model = draw.model;
        if (!model.instance || !model.state || !model.unit)
            throw std::runtime_error("root-prefix fallback has no ordinary model");
        DeferredModelGeometry* deferred{};
        const auto slot = model.unit->id;
        if (slot < models.deferred_geometry.units.size() &&
            slot < models.offline->world().record.unit_slot_count) {
            auto& kept = models.deferred_geometry.units[slot];
            auto& runtime = models.offline->runtime_state(slot);
            if (runtime.instance && kept.instance == &runtime.instance->model() &&
                kept.generation == runtime.instance_generation)
                deferred = &kept;
        }
        const auto builds_before = model.state->image_builds;
        const plan_work::Span work_span(plan_work::Phase::model_plan_pixels);
        if (!materialize_root_prefix_draw(models.renderer, models.bridge, draw, deferred))
            throw std::runtime_error("root-prefix fallback cannot prepare its ordinary model");
        plan_work::count(
            plan_work::Work::pixel_image_builds, model.state->image_builds - builds_before
        );
    }
}

} // namespace

void resolve_root_prefix_fallbacks(MatchModels& models, const renderer_live_scene::Inputs& inputs) {
    resolve_refused_root_prefixes(models, [&inputs](const auto& draw, const auto& recipe) {
        return renderer_live_scene::root_prefix_supported(inputs, draw, recipe);
    });
}

void classic_overlay_check::begin(bool reference) noexcept {
    classic_overlay_observations = {};
    classic_overlay_observations.watching = true;
    classic_overlay_observations.reference = reference;
}

void classic_overlay_check::end() noexcept {
    classic_overlay_observations.watching = false;
    classic_overlay_observations.reference = false;
}

classic_overlay_check::State classic_overlay_check::read() noexcept {
    return classic_overlay_observations;
}

unit_playout::FrameTime
playout_moment(const MatchPresentation& presentation, uint32_t fraction) noexcept {
    return unit_playout::frame_time_between(
        presentation.tick - presentation.batch, presentation.tick, fraction
    );
}

std::optional<unit_playout::UnitPose> mirrored_pose(
    const MatchModels& models, const oa::World& world, uint16_t slot, unit_playout::FrameTime moment
) noexcept {
    const auto* playout = models.presentation.playout;
    if (playout == nullptr || !models.presentation.seen)
        return std::nullopt;
    const oa::Unit* unit = oa::world_unit_at(&world, slot);
    if (unit == nullptr || unit->type_index == 0 || !mirrored_owner(world, *unit))
        return std::nullopt;
    const oa::Unit* carrier =
        unit->attach_parent != 0 ? oa::world_unit(&world, unit->attach_parent) : nullptr;
    if (carrier == nullptr)
        return playout->unit_pose(slot, moment);
    // A carried unit goes where its carrier is drawn.
    const auto carrier_pose =
        mirrored_owner(world, *carrier)
            ? playout->unit_pose(
                  static_cast<uint32_t>(oa::world_unit_slot(&world, carrier)), moment
              )
            : std::nullopt;
    if (!carrier_pose)
        return std::nullopt;
    // Moved by as much as its carrier is drawn away from the carrier's place.
    const auto moved_with = [](int32_t at, int32_t carrier_at, int32_t carrier_drawn) {
        return wrap_sub(at, wrap_sub(carrier_at, carrier_drawn));
    };
    unit_playout::UnitPose moved{};
    moved.position = {
        moved_with(unit->position.x, carrier->position.x, carrier_pose->position.x),
        moved_with(unit->position.y, carrier->position.y, carrier_pose->position.y),
        moved_with(unit->position.z, carrier->position.z, carrier_pose->position.z)
    };
    moved.heading = unit->heading;
    moved.pitch = unit->pitch;
    moved.bank = unit->bank;
    return moved;
}

FixedVec3 shown_unit_position(
    const MatchModels& models, const oa::World& world, uint16_t slot, uint32_t fraction
) {
    if (const auto pose =
            mirrored_pose(models, world, slot, playout_moment(models.presentation, fraction)))
        return pose->position;
    if (fraction < whole_tick && unit_moved(models, slot)) {
        const auto& motion = models.presentation.units[slot];
        return blend_point(motion.previous.position, motion.current.position, fraction);
    }
    const oa::Unit* unit = oa::world_unit_at(&world, slot);
    return unit != nullptr ? unit->position : FixedVec3{};
}

FixedVec3 shown_unit_position(const MatchModels& models, const oa::World& world, uint16_t slot) {
    return shown_unit_position(models, world, slot, models.presentation.fraction);
}

namespace {

/// Fewest unit slots for each drawing band when a tick's capture uses the pool.
constexpr uint32_t slots_per_capture_band = 512;
/// Unit slots a drawing band takes at a time in a tick's capture: the bands
/// take runs in turn until none is left, so that no band waits on another
/// whose units cost more.
constexpr uint32_t slots_per_capture_run = 128;

/// What one unit slot asks of a tick's capture.
enum class SlotCapture : uint8_t {
    none,    ///< nothing: no unit and no history, or a unit noted at this tick already
    forget,  ///< a history whose slot holds no unit (forget_unit)
    misfit,  ///< a unit whose model instance is not its own (instance_fits_unit)
    capture, ///< a unit whose pose to note
};

/// Finds what one unit slot asks of a tick's capture. Reads the match and the
/// slot's history and writes neither, so that drawing workers find the
/// slots of their bands at once.
///
/// @param match the match
/// @param presentation the presentation, with a history for the slot
/// @param slot unit slot, 1 or more and inside the pool
/// @param tick the match's tick
/// @param fields the fields the capture notes
/// @param[out] item the unit's capture inputs, when it is to be captured
/// @return what the slot asks for
SlotCapture find_slot_capture(
    oa::sim::match_runtime::Match& match,
    MatchPresentation& presentation,
    uint32_t slot,
    uint32_t tick,
    UnitPoseCapture fields,
    UnitCaptureItem& item
) {
    auto& motion = presentation.units[slot];
    const oa::Unit& record = match.world().record.units[slot];
    auto* runtime =
        record.type_index != 0 ? &match.runtime_state(static_cast<uint16_t>(slot)) : nullptr;
    if (runtime == nullptr || !runtime->instance)
        return motion.seen ? SlotCapture::forget : SlotCapture::none;
    // The redraw as the save dialog closed once crashed reading the pieces of
    // an instance (a mod's game on Linux), for a cause not found: an instance
    // that is not the unit's own is left out of the motion, and logged once.
    const auto& instance = runtime->instance->model();
    if (!instance_fits_unit(instance, match.spawn_slot(slot).unit))
        return SlotCapture::misfit;
    if (motion.seen && motion.instance_generation == runtime->instance_generation &&
        motion.tick == tick && (fields == UnitPoseCapture::root || motion.rig_valid))
        return SlotCapture::none;
    item = {&motion, &record, &instance, runtime->instance->script(), runtime->instance_generation};
    return SlotCapture::capture;
}

} // namespace

void observe_match_tick(
    MatchModels& models,
    oa::sim::match_runtime::Match& match,
    oa::platform::job_pool::Pool* pool,
    bool global_dots
) {
    const uint32_t tick = match.simulation().tick;
    auto& presentation = models.presentation;
    if (!presentation.seen || presentation.tick != tick) {
        const uint32_t ticks = presentation.seen ? batch_ticks(presentation.tick, tick) : 0;
        presentation.batch = std::max<uint32_t>(ticks, 1);
        presentation.tick = tick;
        presentation.seen = true;
    }
    auto& world = match.world();
    const auto fields = unit_pose_capture(global_dots);
    const uint32_t slots = world.record.unit_slot_count;
    if (presentation.units.size() < slots)
        presentation.units.resize(slots);
    UnitCaptureTotals work;
    const auto add_work = [&](const UnitCaptureTotals& captured) {
        work.units += captured.units;
        work.pieces += captured.pieces;
        work.triplets += captured.triplets;
    };
    // Notes a slot on the calling thread, which may allocate and log.
    const auto note_slot = [&](uint32_t slot) {
        UnitCaptureItem item;
        auto& motion = presentation.units[slot];
        switch (find_slot_capture(match, presentation, slot, tick, fields, item)) {
        case SlotCapture::none:
            break;
        case SlotCapture::forget:
            forget_unit(motion);
            break;
        case SlotCapture::misfit: {
            if (motion.seen)
                forget_unit(motion);
            if (presentation.misfit_logged)
                break;
            presentation.misfit_logged = true;
            const auto& instance =
                match.runtime_state(static_cast<uint16_t>(slot)).instance->model();
            const auto* owner = match.spawn_slot(slot).unit;
            std::cerr << "open-annihilation: tick " << tick << ": unit slot " << slot
                      << "'s model instance is not its own (owner "
                      << (instance.owner_token() == reinterpret_cast<uintptr_t>(owner) ? "its unit"
                                                                                       : "another")
                      << ", " << instance.pieces().size()
                      << " pieces); left out of the motion (logged once a match)\n";
            break;
        }
        case SlotCapture::capture:
            if (fields == UnitPoseCapture::full)
                presentation.capture_band_pieces =
                    std::max(presentation.capture_band_pieces, item.instance->pieces().size());
            add_work(capture_unit_poses(
                std::span<const UnitCaptureItem>(&item, 1),
                tick,
                presentation.capture_scratch,
                nullptr,
                fields
            ));
            break;
        }
    };
    const uint32_t bands =
        pool != nullptr ? std::min(pool->threads(), slots / slots_per_capture_band) : 1;
    auto& band_scratch = presentation.capture_bands;
    bool banded = bands >= 2;
    if (banded)
        try {
            band_scratch.resize(bands);
            for (auto& band : band_scratch) {
                band.later.clear();
                band.later.reserve(slots);
                band.turns.reserve(presentation.capture_band_pieces * 3);
            }
            presentation.capture_later.reserve(slots);
        } catch (const std::bad_alloc&) {
            banded = false;
        }
    if (!banded) {
        for (uint32_t slot = 1; slot < slots; ++slot)
            note_slot(slot);
    } else {
        // The bands take runs of slots in turn. Each forgets the histories of
        // empty slots and captures every history that needs no storage. The
        // rest wait for this thread, in slot order: units whose instance is
        // not their own, and new or growing histories, which it captures as
        // the drawing workers never allocate.
        const auto control = oa::base::float_precision::save_float_control();
        for (auto& band : band_scratch) {
            band.totals = {};
            band.failure = {};
        }
        const uint32_t runs = (slots - 1 + slots_per_capture_run - 1) / slots_per_capture_run;
        std::atomic<uint32_t> next_run{0};
        oa::platform::job_pool::run_bands(pool, bands, [&](uint32_t index) noexcept {
            const auto previous = oa::base::float_precision::save_float_control();
            oa::base::float_precision::restore_float_control(control);
            auto& band = band_scratch[index];
            for (uint32_t run = next_run.fetch_add(1, std::memory_order_relaxed);
                 run < runs && !band.failure;
                 run = next_run.fetch_add(1, std::memory_order_relaxed)) {
                const uint32_t first = 1 + run * slots_per_capture_run;
                const uint32_t end = std::min(slots, first + slots_per_capture_run);
                for (uint32_t slot = first; slot < end; ++slot) {
                    UnitCaptureItem item;
                    try {
                        switch (find_slot_capture(match, presentation, slot, tick, fields, item)) {
                        case SlotCapture::none:
                            break;
                        case SlotCapture::forget:
                            forget_unit(presentation.units[slot]);
                            break;
                        case SlotCapture::misfit:
                            band.later.push_back(slot);
                            break;
                        case SlotCapture::capture:
                            if (!capture_unit_pose_in_place(
                                    item, tick, band.turns, fields, band.totals
                                ))
                                band.later.push_back(slot);
                            break;
                        }
                    } catch (...) {
                        band.failure = std::current_exception();
                        band.failed_slot = slot;
                        break;
                    }
                }
            }
            oa::base::float_precision::restore_float_control(previous);
        });
        // A failure is rethrown here, the first slot's first, as a capture
        // on this thread would throw it.
        const SlotCaptureBand* failed = nullptr;
        for (const auto& band : band_scratch) {
            add_work(band.totals);
            if (band.failure && (failed == nullptr || band.failed_slot < failed->failed_slot))
                failed = &band;
        }
        if (failed != nullptr)
            std::rethrow_exception(failed->failure);
        auto& later = presentation.capture_later;
        later.clear();
        for (const auto& band : band_scratch)
            later.insert(later.end(), band.later.begin(), band.later.end());
        std::sort(later.begin(), later.end());
        for (const uint32_t slot : later)
            note_slot(slot);
    }
    bench_timers::count_pose_capture(work.units, work.pieces, work.triplets);
    observe_shots(presentation.shots, tick, match.projectiles());
    const auto& effects = match.effects();
    observe_debris(presentation.debris, tick, effects.debris);
}

PresentationPolicy Runtime::frame_presentation(bool global_dots, bool ignore_photo) {
    PresentationInputs inputs;
    inputs.enhanced = screen_ == Screen::match && match_ != nullptr &&
                      match_->rules().setup.enhanced_mode.enabled;
    inputs.global_dots = global_dots;
    inputs.headless = options_.headless_check;
    inputs.explicit_check = options_.check_live_renderer;
    inputs.photo = ignore_photo ? false : photo_mode();
    inputs.director = director_ != nullptr;
    inputs.debug_lines = options_.debug_order_lines;
    inputs.gpu_ready = live_markers_on_card();
    inputs.retained = turned_overlay_checked_;
    if (live_renderer_active())
        inputs.tier = PresentationTier::card;
    else if (full_presentation())
        inputs.tier = PresentationTier::full;
    inputs.prototype_root_prefix = options_.prototype_root_prefix;
    inputs.lighter_far_units = engine_settings().lighter_far_units;
    return presentation_policy(inputs);
}

void Runtime::place_tracking_camera() {
    if (screen_ != Screen::match || match_paused_ || !match_ || !match_tracking_ || director_mode())
        return;
    const auto& world = match_->world().record;
    if (oa::world_unit_at(&world, tracked_match_unit_) == nullptr)
        return;
    auto& models = match_models();
    const bool dots = live_renderer_active() ? zoomed_out_units_frame() : dots_frame();
    // Explicit debug queries keep the full snapshot at its original instant.
    const bool root_capture = frame_presentation(dots).root_pose_capture;
    observe_match_tick(
        models, *match_, draw_pool_.get(), dots && !options_.debug_order_lines && root_capture
    );
    const FixedVec3 shown = shown_unit_position(
        models, world, tracked_match_unit_, tick_fraction(presentation_alpha())
    );
    // The place the unit is drawn stands in the middle, as in 3.1c: its row
    // less half its height.
    centre_view_on(
        static_cast<int32_t>(shown.x),
        static_cast<int32_t>(shown.z) - (static_cast<int32_t>(shown.y) >> 1)
    );
}

const oa::formats::gaf::RenderedFrame*
Runtime::feature_sequence_image(oa_ref32 sequence, uint16_t frame) {
    if (sequence == 0 || sequence > feature_assets_.sequences.size())
        return nullptr;
    auto& rendered = feature_assets_.rendered[sequence - 1];
    if (rendered.empty())
        if (const auto decoded = decode_feature_sequence(sequence))
            for (const auto& source : decoded->frames) {
                auto image = oa::formats::gaf::render_normal(source);
                rendered.push_back(
                    image.ok() ? std::move(*image.frame) : oa::formats::gaf::RenderedFrame{}
                );
            }
    return frame < rendered.size() && !rendered[frame].pixels.empty() ? &rendered[frame] : nullptr;
}

MatchModels& Runtime::match_models() {
    if (match_models_ && match_models_->match == match_.get())
        return *match_models_;
    match_models_ = std::make_shared<MatchModels>();
    auto& fresh = *match_models_;
    fresh.match = match_.get();
    fresh.offline = match_.get();
    // Feature draw states belong to the renderer that began them, as the
    // unit states in `fresh` do.
    for (auto& feature : match_features_)
        feature.state = {};
    fresh.library.textures = model_render::load_texture_library(assets_);
    fresh.library.replacements = &fresh.replacements;
    // The team ramps, now that the match palette and the fresh textures are both in hand.
    apply_colour_vision();
    refresh_team_ramps();
    model_render::build_model_display(
        fresh.display, oa::present::palette_from_bytes(match_palette_)
    );
    oa::present::copy_alpha_table(fresh.display.context, display_.context.alpha_table);
    oa::present::copy_shade_table(fresh.display.context, display_.context.shade_table);
    fresh.renderer.composite_limits = limits_.model_composite;
    model_render::init_composite_buffer(fresh.renderer);
    fresh.renderer.user = &fresh;
    fresh.renderer.ground_height = terrain_height;
    fresh.renderer.model_of = carried_model;
    // The units of other machines' players are drawn on their playout.
    fresh.presentation.playout = &unit_playout_;
    fresh.feature_unit.flags = OA_UNIT_FLAG_VIEWPOINT_OWNED | OA_UNIT_FLAG_BUILDING;
    fresh.feature_unit.flags2 = OA_UNIT_FLAG2_Z_BUFFER;
    // The first record of the type table Game.unit_defs refers to. The
    // World keeps that table in unit_defs, so until the match binds
    // Game.unit_defs the table start is record 0.
    const auto& game = match_->world().record.game;
    fresh.feature_unit.def = game.unit_defs != 0 ? game.unit_defs : oa::oa_ref_from_index(0);
    fresh.renderer.policy = render_profile().model;
    if (const auto* shadow = gaf_sequence(match_fx_, "shadow");
        shadow != nullptr && !shadow->frames.empty() && shadow->frames.front().layers.empty() &&
        shadow->frames.front().pixels.size() ==
            static_cast<std::size_t>(shadow->frames.front().width) *
                shadow->frames.front().height) {
        const auto& frame = shadow->frames.front();
        auto& picture = fresh.projectile_shadow_picture;
        picture.width = frame.width;
        picture.height = frame.height;
        picture.origin_x = frame.origin_x;
        picture.origin_y = frame.origin_y;
        picture.transparency_index = frame.transparency_index;
        picture.pixels = frame.pixels;
        picture.coverage.resize(frame.pixels.size());
        for (std::size_t i = 0; i < frame.pixels.size(); ++i)
            picture.coverage[i] = frame.pixels[i] != frame.transparency_index ? 1 : 0;
        fresh.projectile_shadow.width = frame.width;
        fresh.projectile_shadow.height = frame.height;
        fresh.projectile_shadow.origin_x = frame.origin_x;
        fresh.projectile_shadow.origin_y = frame.origin_y;
        fresh.projectile_shadow.key = frame.transparency_index;
        fresh.projectile_shadow.data = picture.pixels.data();
    }
    return fresh;
}

oa::present::GameRenderProfile& Runtime::render_profile() {
    if (!ta_render_)
        ta_render_ = std::make_shared<TaRenderProfile>();
    auto& tables = ta_render_->tables;
    tables.set_palette(match_palette_);
    tables.shade = {};
    if (match_models_)
        tables.shade = match_models_->display.shade;
    tables.light = {};
    if (const uint8_t* light = display_.context.light_table; light != nullptr)
        tables.light = {light, static_cast<std::size_t>(oa::present::light_table_size)};
    bind_minimap(ta_render_->minimap_source);
    const oa::present::materials::MapLight light = oa::present::materials::draw_light();
    bind_match_terrain(
        *ta_render_, selected_tnt_ ? &*selected_tnt_ : nullptr, selected_tnt_revision_, &light
    );
    // Without the game's cursors the system's own pointer shows.
    ta_render_->profile.cursors = cursors_loaded_ ? &cursor_set_ : nullptr;
    return ta_render_->profile;
}

void Runtime::refresh_team_ramps() {
    if (!match_models_)
        return;
    oa::present::GameRenderProfile& profile = render_profile();
    ta_render_->tables.team_ramps =
        model_render::team_ramps(match_models_->library.textures, match_palette_, profile.model);
    match_models_->profile = &profile;
    match_models_->replacements.recolour(profile);
}

oa::present::ColourTables Runtime::picture_colours(oa::present::PictureUse use) {
    const auto& profile = render_profile();
    return profile.colours(profile.context, use, 0);
}

void Runtime::release_model_images() {
    if (!match_models_)
        return;
    // Images drawn finer (enhanced anti-aliasing) go with the game's.
    for (auto& tracked : match_models_->units) {
        tracked.state.image = {};
        tracked.state.deferred_image.reset();
        tracked.state.deferred_image_depth = false;
        tracked.state.shadow = {};
        tracked.state.finer.reset();
    }
    for (auto& motion : match_models_->presentation.units) {
        motion.state.image = {};
        motion.state.deferred_image.reset();
        motion.state.deferred_image_depth = false;
        motion.state.shadow = {};
        motion.state.finer.reset();
    }
    for (auto& feature : match_features_) {
        feature.state.image = {};
        feature.state.deferred_image.reset();
        feature.state.deferred_image_depth = false;
        feature.state.shadow = {};
    }
}

std::size_t Runtime::cached_model_images() const {
    if (!match_models_)
        return 0;
    std::size_t count = 0;
    for (const auto& tracked : match_models_->units)
        count += tracked.state.image.sprite.data != nullptr ? 1 : 0;
    for (const auto& motion : match_models_->presentation.units)
        count += motion.state.image.sprite.data != nullptr ? 1 : 0;
    for (const auto& feature : match_features_)
        count += feature.state.image.sprite.data != nullptr ? 1 : 0;
    return count;
}

uint8_t Runtime::match_palette_index(uint8_t r, uint8_t g, uint8_t b) {
    return model_render::bridge_index(match_models().bridge, r, g, b);
}

const oa::present::DisplayContext& Runtime::match_display_context() {
    return match_models().display.context;
}

void Runtime::set_match_model_light(int32_t x, int32_t y, int32_t z) {
    auto& renderer = match_models().renderer;
    model_render::set_model_light(renderer, x, y, z);
    render_profile().model.light = renderer.policy.light;
}

int32_t Runtime::loaded_match_primitives(
    const oa::formats::objects3d::Model& model,
    uint32_t object,
    std::vector<oa::sim::effect_particles::PiecePrimitive>& out
) {
    out.clear();
    const auto* loaded =
        prepared_type_model(match_models().library, loaded_commander_types_, model);
    if (loaded == nullptr)
        return -1;
    const auto& prepared = loaded->objects.at(object);
    for (const auto& primitive : prepared.primitives) {
        const auto& source = model.objects[object].primitives[primitive.source_index];
        out.push_back(
            {source.color_index,
             static_cast<uint32_t>(source.vertex_indices.size()),
             source.vertex_indices.data(),
             primitive.flags}
        );
    }
    return prepared.skips_first ? 0 : -1;
}

std::optional<std::size_t>
Runtime::greyed_picture_frame(const oa::ui::gui_layout::Gadget& gadget) const {
    constexpr uint32_t last_frame_attribute = 0x100U;
    constexpr uint32_t first_frame_attributes = 0x1800U;
    const auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
    if (button == nullptr || !button->grayed_out || button->stages != 0)
        return std::nullopt;
    const auto* sequence = gaf_sequence(match_hud_->sprites, gadget.common.name);
    if (sequence == nullptr)
        sequence = gaf_sequence(match_hud_->shared_sprites, gadget.common.name);
    if (sequence == nullptr || sequence->frames.empty())
        return std::nullopt;
    const std::size_t last = sequence->frames.size() - 1;
    const auto attributes = static_cast<uint32_t>(gadget.common.attributes);
    if ((attributes & last_frame_attribute) != 0)
        return last;
    if ((attributes & first_frame_attributes) != 0)
        return 0;
    return std::min(static_cast<std::size_t>(std::max<int16_t>(button->status, 0)) + 2U, last);
}

renderer::ButtonCondition Runtime::match_button_condition(std::size_t index) const {
    const auto& gadget = match_hud_->layout.gadgets[index];
    if (greyed_picture_frame(gadget))
        return renderer::ButtonCondition::disabled;
    // The order page's status buttons draw a grayed state instead of hiding.
    const bool status = match_status_frame(index).has_value();
    const auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
    // A grayed-out button, such as SAVEGAME when the game cannot save or an
    // order the selection cannot give, shows grayed rather than hidden.
    if (!status && button != nullptr && button->grayed_out)
        return renderer::ButtonCondition::disabled;
    // The pointer over a button leaves it as it is: a button shows pressed
    // while a press on it is held with the pointer still over it, or while
    // its order is lit.
    if ((match_hud_held_ == index && hovered_ == index) || match_command_lit(index))
        return renderer::ButtonCondition::pressed;
    return renderer::ButtonCondition::normal;
}

Runtime::BackedText::BackedText(Runtime& owner)
    : runtime(&owner), exceptions(std::uncaught_exceptions()) {
    owner.text_hold_.open(owner.text_backings_shown());
}

Runtime::BackedText::~BackedText() {
    // A frame an exception leaves lays nothing more.
    if (std::uncaught_exceptions() > exceptions)
        runtime->text_hold_.drop();
    else
        runtime->text_hold_.close();
}

bool Runtime::text_backings_shown() const {
    const auto settings = game_text_settings();
    // A line's box comes with the lines the modern fonts draw, whole or the
    // characters a game font lacks; the message log's backdrop with either
    // font.
    return (settings.style.background && modern_fonts_open()) || chat_backdrop_shown();
}

void Runtime::hold_painted_text(std::function<void()> paint) {
    text_hold_.hold([this,
                     target = overlay_target_,
                     source_space = hud_source_space_,
                     origin = paint_origin_,
                     painter = std::move(paint)] {
        // Painted where the line was drawn, and the frame's paint target
        // given back after it.
        struct KeptPaint {
            Runtime* runtime{};
            renderer::Surface* kept_target{};
            bool kept_source_space{};
            oa::ui::display_layout::Point kept_origin{};

            ~KeptPaint() {
                runtime->overlay_target_ = kept_target;
                runtime->hud_source_space_ = kept_source_space;
                runtime->paint_origin_ = kept_origin;
            }
        } const kept{this, overlay_target_, hud_source_space_, paint_origin_};
        overlay_target_ = target;
        hud_source_space_ = source_space;
        paint_origin_ = origin;
        painter();
    });
}

void Runtime::compose_match_hud() {
    quick_keys_applied_.clear();
    // The HUD is drawn into the memory of the layer the frame before last
    // showed, so that a frame takes none of its own.
    renderer::Surface hud = std::move(spare_match_hud_);
    if (match_interface_hidden()) {
        // No interface: the HUD layer stays empty.
        hud.width = 0;
        hud.height = 0;
        hud.rgb.clear();
    } else if (match_hud_) {
        // The bars reach the window's right edge: past 640 columns on a
        // window wider than the interface, or beside a narrowed side column.
        extend_match_bars(kBattlefieldLeft + match_layout_.bar_columns());
        // Below a dialog the panel keeps its frame where it was before the
        // press that opened the dialog.
        const auto shown_focus = oa::ui::frontend_dialogs::dialog_count() != 0
                                     ? match_hud_focus_below_.value_or(match_hud_focus_)
                                     : match_hud_focus_;
        std::vector<renderer::ButtonPresentation> buttons;
        for (std::size_t index = 0; index < match_hud_->layout.gadgets.size(); ++index) {
            if (const auto frame = greyed_picture_frame(match_hud_->layout.gadgets[index])) {
                buttons.push_back(
                    {match_hud_->layout.gadgets[index].common.name,
                     renderer::ButtonCondition::disabled,
                     frame,
                     std::nullopt,
                     std::nullopt}
                );
                continue;
            }
            // The order page's status buttons draw a grayed state instead of hiding.
            const auto status_frame = match_status_frame(index);
            const auto condition = match_button_condition(index);
            // A multi-stage button (RESTART.GUI's Difficulty) shows its stage.
            const auto& gadget = match_hud_->layout.gadgets[index];
            std::optional<std::size_t> stage;
            if (const auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
                button != nullptr && button->stages > 1) {
                if (const auto found = widget_text_stages_.find(gadget.common.name);
                    found != widget_text_stages_.end())
                    stage = found->second;
            }
            buttons.push_back(
                {gadget.common.name,
                 condition,
                 status_frame ? status_frame : stage,
                 stage,
                 std::nullopt}
            );
            // The button's quick key is underlined in its caption, and the
            // record holding the keyboard focus is ringed while the match's
            // panels take the keyboard.
            if (const auto* button =
                    std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields)) {
                buttons.back().quick_key = static_cast<char>(button->quick_key);
                // An order button's underline follows the chord that fires it.
                // A chord with a modifier, or a letter the caption does not
                // hold, underlines nothing, so a moved key leaves no stale letter.
                const std::string_view action = order_gadget_action(index);
                if (!action.empty()) {
                    if (const std::optional<char> letter =
                            order_quick_letter(action, button->text)) {
                        buttons.back().quick_key = *letter;
                        quick_keys_applied_.push_back(
                            QuickKeyApplied{gadget.common.name, std::string(action), *letter}
                        );
                    }
                }
            }
            buttons.back().focused =
                match_panels_keyboard_ && static_cast<int32_t>(index) == shown_focus;
        }
        // A team panel's logos, row icons and recipient list.
        std::vector<renderer::ListPresentation> lists;
        present_team_panel(buttons, lists);
        const auto hud_start = std::chrono::steady_clock::now();
        // A picture the page's art lacks is drawn as none, and logged once.
        std::vector<renderer::DrawFault> faults;
        renderer::render_screen_into(hud, *match_hud_, buttons, lists, &faults);
        report_match_hud_faults(faults);
        const auto& panel_palette = match_hud_->background.palette ? *match_hud_->background.palette
                                                                   : match_hud_->gui_palette;
        stamp_colour_cell_markers(hud, match_hud_->layout, panel_palette, false);
        if (auto* scrolls = hud_scrolls()) {
            renderer::refresh_layout_scrolls(*scrolls, match_hud_->layout);
            renderer::draw_layout_scrolls(
                hud,
                renderer::grayed_paint(*match_hud_, hud_gray_table_),
                &hud_own_art_,
                match_hud_->sprites,
                *scrolls,
                0,
                0
            );
        }
        draw_silent_player_talk(hud);
        // A placed dialog's panels below go under it as it is composed.
        if (match_hud_placement_ == 0)
            compose_panels_below(hud);
        place_preferences_rows(hud);
        compose_match_dialog(hud);
        phase_times_.hud += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                std::chrono::steady_clock::now() - hud_start
        )
                                .count();
    } else if (
        match_chrome_.width == static_cast<uint32_t>(kCanvasWidth) &&
        match_chrome_.height == static_cast<uint32_t>(kCanvasHeight) &&
        match_chrome_.rgb.size() == static_cast<std::size_t>(kCanvasWidth * kCanvasHeight * 3)
    ) {
        hud.width = match_chrome_.width;
        hud.height = match_chrome_.height;
        hud.rgb.assign(match_chrome_.rgb.begin(), match_chrome_.rgb.end());
    } else {
        hud.width = static_cast<uint32_t>(kCanvasWidth);
        hud.height = static_cast<uint32_t>(kCanvasHeight);
        hud.rgb.assign(static_cast<std::size_t>(kCanvasWidth * kCanvasHeight * 3), 0);
    }
    spare_match_hud_ = std::move(match_hud_cpu_);
    match_hud_cpu_ = std::move(hud);
    ++accelerated_.hud_revision;
}

void Runtime::render_match_surface() {
    // The bench's timers: the whole frame, and the parts of each draw marked
    // one after another (bench_timers::mark), the last of them ended here.
    const bench_timers::MarkedParts marked_parts;
    const bench_timers::Span timed(bench_timers::Stage::frame);
    // A match frame draws every line of text it shows, so the layers kept of
    // the lines the frame before did not draw, such as a readout's earlier
    // numbers, go.
    oa::present::forget_undrawn_text_layers();
    // A failed rotated frame puts the view back classic, so the second draw
    // draws the battlefield as the classic tiers do; one that needs more
    // room than the 3D renderer has puts it back where a frame last drew,
    // and the second draw draws from there.
    if (!draw_match_surface())
        std::ignore = draw_match_surface();
    show_held_photo_picture();
    if (photo_ != nullptr)
        photo_->drawn_since_enter = true;
}

bool Runtime::draw_match_surface() {
    if (!match_ || !selected_tnt_)
        throw std::logic_error("match renderer requires an initialized offline match");
    plan_work::Frame work_frame(plan_work::enabled);
    // Before any pixel. A turned view that just ended can leave the zoom
    // farther out than Full draws; easing would hand those frames to the
    // processor. Photo mode takes the zoom to the new end first.
    snap_photo_zoom_to_far_end();
    // The drawing rebuilds piece placements the match reads, so it rounds as
    // the ticks do.
    oa::base::float_precision::restore_program_float_control();
    using bench_timers::mark;
    using bench_timers::Stage;
    mark(Stage::match_setup);
    mark_profile(OA_PROFILE_MISC);
    sync_match_wrecks();
    follow_shared_cameras();
    keep_room_for_clock_line();
    // ui.interface-fixes cursor-reset: an armed command, build placement
    // included, is dropped once the unit the order panel shows is gone.
    if (const auto& fixes = ui_rules().interface_fixes;
        fixes.enabled &&
        fixes.fixes.contains(oa::data::mod_profile::UiInterfaceFixesFixes::cursor_reset) &&
        match_command_ != MatchCommand::none && oa::ui::hud::panel_unit_vanished(match_->state())) {
        reset_match_command();
        pending_build_type_ = 0;
    }
    // Director mode draws from the director's camera, which it keeps on the
    // map itself, and without the interface unless its presentation asks
    // for it; its draws never start debris particles.
    const bool directed = director_ != nullptr;
    const bool bare = match_interface_hidden();
    // Photo mode can draw the selection boxes over the bare battlefield.
    // Outside photo mode this is the bare flag's own opposite.
    const bool show_boxes = !bare || photo_show_selection();
    // Zoomed out past the zoom the tier draws units whole at, the frame is
    // the far view: the processor draws it at the zoom in every tier, the
    // terrain from the map's pyramid.
    const bool far = !directed && !live_renderer_active() && far_view_frame();
    // Zoomed out past After zoom with Zoomed out units at Dots, or at any
    // zoom where the models would take too much memory, each unit is a dot
    // of its owner's colour and no model is drawn at all. A director's frame
    // stays rendered until its picture cannot be allocated.
    // The live view's dots follow the explicit graphics choice; its unit
    // geometry does not need the processor's model bridge memory fallback.
    static_cast<void>(engine_settings());
    const bool live_dots = !directed && live_renderer_active() && zoomed_out_units_frame();
    bool dots = !directed && (live_dots || (!live_renderer_active() && dots_frame()));
    // The map the view shows: the fill below draws nothing beyond it. The
    // player's camera is held within the view's limits, which let it go
    // past the map's edges (view_camera), and the limits then hold the next
    // view from it; the director's is held on the map's start.
    const auto [map_width, map_height] = shown_map_size();
    const auto bf_w = match_layout_.battlefield_width();
    const auto bf_h = match_layout_.battlefield_height();
    const auto vis_w = visible_map_width();
    const auto vis_h = visible_map_height();
    // The terrain, the draws and the fog go into the scene at the draw scale;
    // unless it is drawn apart, the scene is the world layer at the zoom.
    const auto scaling = world_scaling();
    const float draw_scale = scaling.draw_scale;
    // In the Full tier the graphics card draws the whole battlefield: the
    // terrain is not filled, the bands do not draw and the fog is not
    // rasterised; the world layer is the overlay canvas, cleared to the key
    // colour, which the painters after the fog paint. The camera and the
    // zoom the frame draws at are kept for the card's frame.
    // A director's frame is the card's only on the renderer with no window
    // that draws director frames on the graphics card.
    const bool card_world = full_presentation() && (!directed || director_draws_on_card()) &&
                            !far && !live_renderer_active();
    // The live renderer consumes the draw list directly. Its GPU picture replaces
    // the whole battlefield, so a classic terrain, model and fog raster is unused.
    // A director's turned frame on the graphics card is the live renderer's.
    const bool live_world = (!directed || director_draws_on_card()) && live_renderer_active() &&
                            !live_renderer_failed();
    // How far between map pixels the frame draws the view: an accelerated
    // frame the card draws, magnifies or the area pass reduces may, and so
    // may a scene the processor draws at a zoom below 1, which lays its
    // ground from the view's phase; every other frame draws it on the
    // camera's map pixel, as the game always has. Settled before the camera
    // is held, so that a frame that changes it takes its camera by its own
    // rule.
    const bool processor_below_one = !card_world && scaling.method == SceneMethod::none &&
                                     draw_scale > 0.0F && draw_scale < 1.0F;
    const bool between_pixels =
        !directed &&
        ((accelerated_presentation() && (card_world || scaling.method == SceneMethod::magnify ||
                                         scaling.method == SceneMethod::area)) ||
         processor_below_one);
    // The card's frames below zoom 1 draw the picture on the grid and move
    // it on to the view's exact place by the rest of a screen pixel.
    std::ignore = settle_view_offset(
        between_pixels,
        card_world || processor_below_one,
        card_world && match_zoom() > 0.0F && match_zoom() < 1.0F
    );
    // A photo seek puts the framed camera back before this frame clamps it,
    // including the frame the jump lands on.
    guard_photo_replay_camera();
    const auto held = resting_camera();
    match_camera_x_ = directed ? std::max(0, match_camera_x_) : held[0];
    match_camera_z_ = directed ? std::max(0, match_camera_z_) : held[1];
    // A blast shakes the picture and never the place the view rests at.
    const auto shake = view_shake();
    const int32_t camera_x = match_camera_x_ + shake[0];
    const int32_t camera_y = match_camera_z_ + shake[1];
    if (!directed) {
        // The limits hold the next view from this one's exact place, which
        // its camera is taken from, so that its rounding never moves them.
        const auto place = match_view_place();
        remember_placed_view(place[0], place[1]);
    }
    // A renderer that leaves the battlefield to the processor reads the
    // installed packs' models here, before the units are planned from them,
    // whether the player chose it or it draws in place of a renderer the
    // machine cannot run. One that draws the battlefield on the card binds
    // its packs with its own frame. A headless check has no window to run
    // such a renderer in: where it asks for one, a frame the processor draws
    // keeps what that renderer bound.
    const auto on_card = [](oa::ui::engine_settings::Renderer renderer) {
        return oa::ui::engine_settings::renderer_info(renderer).can.draws_on_card;
    };
    if (const auto drawing = active_renderer();
        !live_renderer_active() && !on_card(drawing) &&
        !(options_.headless_check && on_card(asked_renderer())))
        bind_live_picture_replacements(
            drawing, user_folder(), played_map_name(), played_mod_graphics_packs()
        );
    // The frame's place between the ticks. Each draw notes the tick the
    // match is on first, so that the poses of the tick before are at hand.
    auto& models = match_models();
    models.preplanning_visibility.view.reset();
    models.preplanning_visibility.omitted_count = 0;
    models.preplanning_visibility.copy_preplan_omitted_count = 0;
    models.preplanning_visibility.deferred_geometry_count = 0;
    models.preplanning_visibility.copy_deferred_geometry_count = 0;
    models.preplanning_visibility.whole_tick_postplan_omitted_count = 0;
    models.preplanning_visibility.whole_tick_preplan_omitted_count = 0;
    models.preplanning_visibility.geometry_unavailable = false;
    models.preplanning_visibility.budget_safe = false;
    {
        const plan_work::Span work_span(plan_work::Phase::pose_capture, true);
        const bool root_capture = frame_presentation(dots).root_pose_capture;
        observe_match_tick(
            models, *match_, draw_pool_.get(), dots && !options_.debug_order_lines && root_capture
        );
    }
    auto& presentation = models.presentation;
    const bool primed_rigs = !dots && frame_presentation(dots).root_pose_capture &&
                             std::any_of(
                                 presentation.units.begin(),
                                 presentation.units.end(),
                                 [](const UnitMotion& unit) { return unit.rig_primed; }
                             );
    presentation.fraction = tick_fraction(presentation_alpha());
    apply_photo_fraction(presentation.fraction);
    // The moment the units of other machines' players are drawn at on their
    // playout, which the pointer then picks against.
    presentation.drawn_moment = playout_moment(presentation, presentation.fraction);
    const auto moment = presentation.drawn_moment;

    // Outside a draw, every unit shows where its tick puts it, a mirrored
    // unit where its playout has it at the tick.
    struct WholeTickAfter {
        MatchPresentation& presentation;

        explicit WholeTickAfter(MatchPresentation& shown) : presentation(shown) {}

        WholeTickAfter(const WholeTickAfter&) = delete;
        WholeTickAfter& operator=(const WholeTickAfter&) = delete;

        ~WholeTickAfter() { presentation.fraction = whole_tick; }
    } whole_tick_after{presentation};

    const bool between_ticks = presentation.fraction < whole_tick;
    // Each draw places the copies it draws from afresh: a mirrored unit draws
    // from them on whole ticks too.
    ++presentation.draw;
    work_frame.set_frame(presentation.draw);
    {
        const uint32_t tick = match_->simulation().tick;
        const auto shots = match_->projectiles();
        presentation.presented_shots.resize(shots.size());
        for (std::size_t index = 0; index < shots.size(); ++index)
            presentation.presented_shots[index] = presented_shot(
                presentation.shots, tick, index, shots[index], presentation.fraction
            );
    }
    ensure_radar_surfaces();
    if (directed)
        bind_director_view();
    else if (!photo_mode())
        // Photo mode draws from its own camera. The Game block keeps the
        // player's, so the match does not follow the photo camera.
        bind_match_view();
    // The frame's on-screen list, after the ticks and before the drawing: the
    // pointer and the under-attack notice test the list the frame drawn last
    // built. In director mode the notice tests the director's view instead,
    // so that it does not hang on which frames were drawn.
    rebuild_on_screen_units();
    if (directed)
        offline_services_.set_on_screen_test(&DirectorState::unit_in_view, &match_->state());
    else
        track_match_drag();
    auto viewport = live_viewport(camera_x, camera_y);
    match_use_layers_ =
        (sdl_.renderer != nullptr && !options_.headless_check) || director_draws_on_card();
    // The sweep that has just opened the menu shows the sound page on this
    // frame, so the HUD drawn below is that page and not the tabs alone.
    advance_options_lightbar();
    mark(Stage::match_hud);
    compose_match_hud();
    mark(Stage::match_setup);
    // What the presentation and the picture-keeping readers learn of the frame.
    accelerated_.frame = scaling;
    accelerated_.frame_alpha = presentation_alpha();
    const auto drawn_offset = view_offset();
    // The processor's scene starts that far into the camera's map pixel;
    // what it draws carries the offset, so the presentation moves it no
    // further.
    const auto phase = scene_phase(scaling);
    accelerated_.frame_offset =
        processor_below_one ? oa::present::scene::ViewOffset{} : drawn_offset;
    accelerated_.frame_shift = card_world ? view_shift() : std::array<double, 2>{};
    const int32_t scene_w = scaling.scene_width;
    const int32_t scene_h = scaling.scene_height;
    const auto terrain_pixels =
        static_cast<std::size_t>(scene_w) * static_cast<std::size_t>(scene_h) * 3U;
    if (match_terrain_cache_.width != static_cast<uint32_t>(scene_w) ||
        match_terrain_cache_.height != static_cast<uint32_t>(scene_h) ||
        match_terrain_cache_.rgb.size() != terrain_pixels) {
        match_terrain_cache_.width = static_cast<uint32_t>(scene_w);
        match_terrain_cache_.height = static_cast<uint32_t>(scene_h);
        match_terrain_cache_.rgb.resize(terrain_pixels);
        terrain_cache_cam_x_ = kUncachedTerrainCamera;
    }
    note_full_canvas(card_world, camera_x, camera_y, draw_scale);
    // A director's camera redraws the terrain at any change of zoom, however
    // small, so that what a frame shows never hangs on the frames before it.
    if (card_world || live_world) {
        // The cache is not filled for this frame: the next frame drawn
        // whole fills it.
        terrain_cache_cam_x_ = kUncachedTerrainCamera;
    } else if (
        terrain_cache_cam_x_ != camera_x || terrain_cache_cam_y_ != camera_y ||
        std::abs(terrain_cache_zoom_ - draw_scale) > 1.0e-4F ||
        (directed && terrain_cache_zoom_ != draw_scale) || terrain_cache_phase_ != phase
    ) {
        if (auto error = oa::present::world_renderer::fill_scaled_viewport(
                *selected_tnt_,
                match_palette_,
                camera_x,
                camera_y,
                static_cast<uint32_t>(map_width),
                static_cast<uint32_t>(map_height),
                static_cast<uint32_t>(scene_w),
                static_cast<uint32_t>(scene_h),
                draw_scale,
                match_terrain_cache_.rgb.data(),
                static_cast<uint32_t>(scene_w),
                draw_pool_.get(),
                phase[0],
                phase[1]
            ))
            throw std::runtime_error("cannot render match terrain: " + error->message);
        terrain_cache_cam_x_ = camera_x;
        terrain_cache_cam_y_ = camera_y;
        terrain_cache_zoom_ = draw_scale;
        terrain_cache_phase_ = phase;
    }
    // The world layer is the battlefield alone; the HUD stays in 640x480
    // source space until presentation (or compose_match_frame) scales it.
    auto& scene_layer = scaling.apart ? match_scene_cpu_ : match_world_cpu_;
    scene_layer.width = static_cast<uint32_t>(scene_w);
    scene_layer.height = static_cast<uint32_t>(scene_h);
    scene_layer.rgb.resize(terrain_pixels);
    if (card_world) {
        fill_rgb24(scene_layer.rgb.data(), terrain_pixels / 3U, full_overlay_key());
        note_full_canvas_pixels(scene_layer.rgb.data());
    } else if (!live_world) {
        std::memcpy(scene_layer.rgb.data(), match_terrain_cache_.rgb.data(), terrain_pixels);
    }
    viewport.destination_x = 0;
    viewport.destination_y = 0;
    viewport.surface_width = static_cast<uint32_t>(bf_w);
    viewport.surface_height = static_cast<uint32_t>(bf_h);
    // The scene's view: the battlefield's camera and corner at the draw
    // scale. Units and features are culled through the battlefield's view,
    // at the zoom, and drawn through the scene's.
    auto scene_view = viewport;
    scene_view.scale = draw_scale;
    scene_view.width = static_cast<uint32_t>(scene_w);
    scene_view.height = static_cast<uint32_t>(scene_h);
    scene_view.surface_width = static_cast<uint32_t>(scene_w);
    scene_view.surface_height = static_cast<uint32_t>(scene_h);
    world_pixel_clip_ = {0, 0, scene_w, scene_h};
    oa::present::world_renderer::Surface world_surface{
        scene_layer.width, scene_layer.height, std::move(scene_layer.rgb)
    };
    // Past the tier's floor a unit is a few pixels at most: the margin
    // keeps to the map pixels a large unit and its shadow reach.
    // A turned-view tile's picture is one piece. Units in the rest of the
    // photo still belong in the scene, which is packed once for the whole
    // photo (photo_tile_frame_).
    const int shown_w = photo_tile_frame_ && photo_tile_whole_width_ > 0
                            ? static_cast<int>(photo_tile_whole_width_)
                            : bf_w;
    const int shown_h = photo_tile_frame_ && photo_tile_whole_height_ > 0
                            ? static_cast<int>(photo_tile_whole_height_)
                            : bf_h;
    const auto cull_margin =
        live_renderer_active() ? 2 * std::max(shown_w, shown_h) + kLeastCullMargin
        : far ? static_cast<int>(
                    std::ceil(kFarCullMarginMapPixels * static_cast<double>(match_zoom()))
                )
              : std::max(
                    kLeastCullMargin,
                    static_cast<int>(
                        std::lround(kCullMarginMapPixels * static_cast<double>(match_zoom()))
                    )
                );
    const auto on_battlefield = [&](int x, int y) {
        return x >= viewport.destination_x - cull_margin &&
               x < viewport.destination_x + shown_w + cull_margin &&
               y >= viewport.destination_y - cull_margin &&
               y < viewport.destination_y + shown_h + cull_margin;
    };
    sync_dead_feature_draws();
    // The model of a weapon registry slot's shots, loaded on first use.
    const auto weapon_model = [&](
                                  MatchModels& models, uint16_t index
                              ) -> const std::shared_ptr<const oa::formats::objects3d::Model>& {
        if (const auto found = models.weapon_models.find(index);
            found != models.weapon_models.end())
            return found->second;
        std::shared_ptr<const oa::formats::objects3d::Model> model;
        if (const auto name = weapon_model_names_.find(index); name != weapon_model_names_.end()) {
            try {
                const auto path = "objects3d/" + name->second + ".3do";
                const auto bytes = assets_.read(path).bytes;
                model =
                    std::make_shared<const oa::formats::objects3d::Model>(oa::ui::decoded::require(
                        oa::formats::objects3d::load_3do(std::as_bytes(std::span(bytes))), path
                    ));
            } catch (const std::exception& error) {
                // The slot keeps no model, so its shots draw without one and
                // the load is not tried again.
                std::cerr << "weapon model objects3d/" << name->second << ".3do: " << error.what()
                          << '\n';
            }
        }
        return models.weapon_models.emplace(index, std::move(model)).first->second;
    };
    // The frame's battlefield draws, worked out in order before any is drawn
    // (world_draws.hpp): everything drawing builds or changes on the way,
    // the piece transforms, the units' cached images, the texture
    // animations, the decoded particle frames, is done here, once, and every
    // band then draws the list.
    auto& draw_list = models.draws;
    mark(Stage::match_plan);
    plan_work::Span list_prepare_span(plan_work::Phase::list_prepare, true);
    keep_spare_vertices(models.unit_plans, draw_list);
    clear_world_draws(draw_list);
    draw_list.spatial_particles.clear();
    // The features are cut off where the map the view shows ends.
    draw_list.shown_map_width = map_width;
    draw_list.shown_map_height = map_height;
    const auto add_draw = [&draw_list](WorldDrawKind kind, std::size_t index) {
        add_world_draw(draw_list, kind, index);
    };
    // Projectile render types 1, 3 and 6: the projectile's ground shadow,
    // then its model; a missile also draws its first child (the flame or
    // propeller) while it still has flight time.
    const auto plan_projectile_models = [&](MatchModels& models) {
        auto& renderer = models.renderer;
        const auto shots = match_->projectiles();
        const auto& shown_shots = models.presentation.presented_shots;
        for (std::size_t index = 0; index < shots.size(); ++index) {
            const auto& shot = shots[index];
            const auto* weapon = match_->projectile_weapon(shot);
            if (weapon == nullptr || shot.burst_remaining != 0)
                continue;
            const auto type = weapon->rendertype;
            if (type != kRenderMissile && type != kRenderBomb && type != kRenderModel)
                continue;
            const auto shot_position = oa::sim::match_runtime::fixed_words(shot.position);
            try {
                if (!frame_shows_point(shot_position))
                    continue;
            } catch (const std::exception&) {
                continue;
            }
            const auto& model = weapon_model(models, weapon->registry_index);
            if (model == nullptr || model->objects.empty())
                continue;
            const auto& prepared = model_render::prepare_model(models.library, model);
            // Where the shot shows in this frame (presented_shot).
            const ShotPose shown =
                shown_shots.size() == shots.size() ? shown_shots[index] : shot_pose(shot);
            const auto shown_position = oa::sim::match_runtime::fixed_words(shown.position);
            if (shows_off_map(draw_list, shown_position, live_renderer_active()))
                continue;
            ProjectileDraw drawn{};
            ProjectileRaster raster{};
            drawn.position = {
                wrap_sub(shown.position.x, camera_fixed(renderer.camera_x)),
                shown.position.y,
                wrap_sub(shown.position.z, camera_fixed(renderer.camera_y))
            };
            const int32_t x = signed_high_word(drawn.position.x) + renderer.origin_x;
            const int32_t z = signed_high_word(drawn.position.z) + renderer.origin_y;
            const int32_t y = z - (signed_high_word(drawn.position.y) >> 1);
            // As Projectile.plot_height: the terrain height under the shot.
            const int32_t shadow_y =
                z - (match_->map_height(shown_position[0], shown_position[2]) >> 1);
            raster.region = {
                x - kProjectileReach,
                y - kProjectileReach,
                x + kProjectileReach,
                y + kProjectileReach
            };
            include(
                raster.region,
                x - kProjectileReach,
                shadow_y - kProjectileReach,
                2 * kProjectileReach,
                2 * kProjectileReach
            );
            drawn.shadow = models.projectile_shadow.data != nullptr && shadows_drawn(draw_list);
            drawn.shadow_place = {x, shadow_y};
            // Type 3 draws unrotated.
            oa::sim::model_runtime::RotationWords rotation{};
            if (type == kRenderMissile)
                rotation = {
                    0,
                    static_cast<int16_t>(shown.heading + kHalfTurn),
                    static_cast<int16_t>(shown.pitch + kHalfTurn)
                };
            else if (type == kRenderModel)
                rotation = {
                    0, static_cast<int16_t>(shown.heading), static_cast<int16_t>(shown.pitch)
                };
            drawn.body = object_part(model->objects[0], prepared.objects[0], rotation);
            raster.body = &prepared.objects[0];
            const auto child = model->objects[0].first_child;
            if (type == kRenderMissile && child != oa::formats::objects3d::kNoObject &&
                child < model->objects.size() &&
                static_cast<int32_t>(shot.lifetime_tick) > static_cast<int32_t>(renderer.tick)) {
                drawn.child = object_part(model->objects[child], prepared.objects[child], rotation);
                raster.child = &prepared.objects[child];
                // This match keeps no spin angle for a propeller: it draws
                // with no roll.
                if ((weapon->flags & OA_WEAPON_FLAG_PROPELLER) != 0)
                    drawn.child.turn.xy = 0;
            }
            add_projectile(draw_list, drawn, raster);
            add_draw(WorldDrawKind::projectile, draw_list.projectiles.size() - 1);
        }
    };

    auto& world_record = match_->world().record;
    auto& renderer = models.renderer;
    renderer.world = &world_record;
    renderer.graphics_flags = world_record.game.graphics_flags;
    // Shadows lighten as the view zooms out and are not drawn from four
    // times as far out as the game's view; at zoom 1 and closer they are
    // the game's own.
    set_frame_shadows(
        draw_list,
        renderer,
        models.shadow_table,
        models.display,
        &models.projectile_shadow,
        match_zoom()
    );
    {
        const auto& fixes = ui_rules().interface_fixes;
        renderer.moving_pieces_once_built =
            fixes.enabled &&
            fixes.fixes.contains(oa::data::mod_profile::UiInterfaceFixesFixes::nanoframe_raster);
    }
    render_profile().model.zero_row =
        ui_rules().shading_floor.enabled ? ui_rules().shading_floor.level : 0;
    renderer.policy.zero_row = render_profile().model.zero_row;
    renderer.nanoframe_ramps = view_rules::nanoframe_ramps(ui_rules(), models.nanoframe_ramps)
                                   ? &models.nanoframe_ramps
                                   : nullptr;
    renderer.tick = match_->simulation().tick;
    // The nanoframes pulse by the match's ticks, at 3.1c's rate at zoom 1
    // and in, and slower zoomed out.
    renderer.build_pulse_lag =
        model_render::advance_build_pulse(models.build_pulse, renderer.tick, match_zoom());
    models.shown_builds.clear();
    if (const auto& shared = match_->multiplayer; shared.shown_build_remaining != nullptr)
        for (const auto& slot : match_->world().slots)
            if (slot.unit != nullptr && slot.record.build_remaining > 0.0F)
                if (const auto shown =
                        shared.shown_build_remaining(shared.context, slot.unit_index))
                    models.shown_builds.push_back({slot.unit_index, *shown});
    renderer.shown_builds = models.shown_builds;
    renderer.camera_x = static_cast<int32_t>(viewport.source_x);
    renderer.camera_y = static_cast<int32_t>(viewport.source_y);
    renderer.origin_x = 0;
    renderer.origin_y = 0;
    // Each player's team colour: the owner's PlayerSetupInfo.color.
    for (std::size_t player = 0; player < std::size(renderer.team_colors); ++player) {
        const auto* owner = oa::world_player(&world_record, static_cast<uint32_t>(player));
        const auto* info = owner != nullptr ? oa::world_player_info(&world_record, owner) : nullptr;
        renderer.team_colors[player] = info != nullptr ? info->color : 0;
    }
    models.team_glow.reset();
    if (renderer.nanoframe_ramps != nullptr) {
        // A step of each player's ramp in its full colour, past the pale first ones.
        constexpr std::size_t full_step = 5;
        auto& glow = models.team_glow.emplace();
        for (std::size_t slot = 0; slot < glow.size(); ++slot) {
            const std::size_t team = renderer.team_colors[slot];
            glow[slot] = glow_tint(palette_rgb(
                models.nanoframe_ramps[std::min(team, models.nanoframe_ramps.size() - 1)][full_step]
            ));
        }
    }
    if (!models.animation_started || renderer.tick < models.animation_tick) {
        models.animation_started = true;
        models.animation_tick = renderer.tick;
    }
    // Entries of models freed since the last frame go, with their texture
    // animations, before the live ones step.
    model_render::release_expired_models(models.library);
    for (uint32_t step = 0; models.animation_tick < renderer.tick; ++models.animation_tick)
        if (step++ < kMaxAnimationSteps)
            model_render::step_texture_animations(models.library);
    // A unit slot's draw state is found by its place in the slot list,
    // which must not move while the frame's draws point into it: it grows
    // now to hold every slot with a model instance, which is every slot
    // the draws can reach (unit_model).
    // Photo frames still allocate deferred storage, as they did before.
    hold_unit_draw_states(models, frame_presentation(false, true).deferred_geometry);
    // The model bridge holds the scene's map pixels and writes them back at
    // the draw scale.
    const auto scale = scene_view.scale == 0.0F ? 1.0F : scene_view.scale;
    const model_render::RgbFrame rgb_frame{
        world_surface.rgb.data(),
        static_cast<int32_t>(world_surface.width),
        static_cast<int32_t>(world_surface.height),
        static_cast<int32_t>(world_surface.width) * 3
    };
    // A frame of dots draws no model: its bridge holds one pixel, so that
    // its map pixels take no memory however far the view is zoomed out.
    const oa::Rect32 bridge_area{
        scene_view.destination_x,
        scene_view.destination_y,
        dots ? scene_view.destination_x : scene_view.destination_x + scene_w - 1,
        dots ? scene_view.destination_y : scene_view.destination_y + scene_h - 1
    };
    oa::present::DisplayContext* bound_display = oa::present::display_context();
    oa::present::bind_display(&models.display.context);
    if (!live_renderer_active())
        draw_match_debug_grid(models.bridge, models.display, rgb_frame, bridge_area, scale);
    mark_profile(OA_PROFILE_RENDER_STATIC);
    models.bridge.byte_budget = rendered_units_budget();
    if (!model_render::bridge_begin(
            models.bridge, rgb_frame, bridge_area, scale, models.display.palette, phase[0], phase[1]
        )) {
        // One line for the run: the picture could not be held, so this frame
        // draws dots. The process carries on.
        static bool reported = false;
        if (!reported) {
            reported = true;
            std::cerr << "open-annihilation: the units' picture could not be allocated ("
                      << models.bridge.refused_bytes << " bytes); units are drawn as dots\n";
        }
        dots = true;
        const oa::Rect32 one_pixel{
            scene_view.destination_x,
            scene_view.destination_y,
            scene_view.destination_x,
            scene_view.destination_y
        };
        std::ignore = model_render::bridge_begin(
            models.bridge, rgb_frame, one_pixel, scale, models.display.palette, phase[0], phase[1]
        );
    }
    // The "+stats" panel says when this frame drew the units as dots.
    frame_draws_.units_as_dots = dots;
    const auto drawing = frame_presentation(dots);
    // Models draw into the bridge and sprites straight into the RGB frame,
    // so the bridge's pixels go back to the frame before a sprite draws over
    // them (a commit), and the next model captures the frame again.
    const auto plan_commit = [&] { add_draw(WorldDrawKind::commit, 0); };
    // How finely units are drawn (enhanced anti-aliasing); director frames
    // draw them as without it, and so do frames of the Full tier, whose
    // anti-aliasing is the graphics card's world target, and the far view's,
    // where a unit is a few pixels at most.
    const auto unit_level = directed || full_presentation() || far
                                ? model_render::UnitSupersampling::off
                                : unit_supersampling_;
    const bool metadata_images = live_world && !models.unit_plans.snapshot_unlinked_vertices &&
                                 unit_level == model_render::UnitSupersampling::off &&
                                 draw_list.shadow_level == 0 &&
                                 (renderer.graphics_flags & model_render::graphics_shadows) == 0;
    const bool geometry_shadow_metadata = local_geometry_shadow_frame(
                                              world_record.game,
                                              drawing.geometry_shadow_metadata,
                                              director_ != nullptr || photo_mode()
                                          ) &&
                                          live_world && live_models_on_card() &&
                                          !models.unit_plans.snapshot_unlinked_vertices &&
                                          unit_level == model_render::UnitSupersampling::off;
    full::SightView preplanning_sight;
    if (geometry_shadow_metadata && !dots && !far && !directed && !scaling.apart &&
        std::isfinite(match_zoom()) && match_zoom() > 0.0F && !options_.debug_order_lines &&
        world_record.game.debug_overlay == 0 && !models.preplanning_visibility.force_ordinary) {
        preplanning_visibility::FrameView prepared;
        if (prepare_preplanning_visibility_frame(prepared)) {
            models.preplanning_visibility.view = prepared;
            const auto& sight = match_->sight();
            preplanning_sight.coverage = match_->player_coverage(match_view_player());
            preplanning_sight.player_bits = sight.player_bits;
            preplanning_sight.width = sight.width;
            preplanning_sight.height = sight.height;
            preplanning_sight.shared_bits = allied_mapped_bits();
            preplanning_sight.mapped_bits = static_cast<uint16_t>(
                (1U << (sight.viewpoint_player & 0x1fU)) | preplanning_sight.shared_bits
            );
            preplanning_sight.mapping = match_mapping_on();
            preplanning_sight.line_of_sight = match_line_of_sight_on();
        }
    }
    const UnitPlanFrame plan_frame{
        unit_level,
        live_world,
        live_renderer_active(),
        models.unit_plans.snapshot_unlinked_vertices,
        metadata_images ? model_render::ModelImagePlan::metadata
                        : model_render::ModelImagePlan::pixels,
        this,
        geometry_shadow_metadata
            ? +[](void* context, const model_render::ModelRef& model) noexcept {
                  return static_cast<const Runtime*>(context)->live_geometry_shadow_type(model);
              }
            : nullptr,
        world_record.game.sea_level,
        &models.preplanning_visibility,
        &preplanning_sight,
        frame_draws_.probe_unit,
        drawing.checked_integer_rotation,
        drawing.deferred_geometry,
        card_world && !dots && !megamap_shown() && engine_settings().new_unit_shadows &&
            unit_level == model_render::UnitSupersampling::off &&
            !models.unit_plans.snapshot_unlinked_vertices,
        drawing.root_prefix && full_presentation() && geometry_shadow_metadata &&
            !options_.debug_order_lines && world_record.game.debug_overlay == 0 &&
            !models.preplanning_visibility.force_ordinary
    };
    if (live_world && dots)
        for (auto& cache : models.transform_caches)
            cache.begin_frame();
    // A model's draw adds the units it carries after it (plan_model).
    std::vector<ModelDraw> carried_draws;
    // A model readied and planned for the frame's draws on this thread.
    const auto add_model = [&](const model_render::ModelRef& model,
                               const oa::Rect32& region,
                               bool idle,
                               model_render::UnitSupersampling level,
                               int32_t stand_in) {
        ModelDraw& drawn = draw_list.models.emplace_back();
        give_spare_vertices(models.unit_plans, drawn);
        plan_model(
            renderer,
            models.bridge,
            plan_frame,
            model,
            region,
            idle,
            level,
            stand_in,
            true,
            drawn,
            carried_draws
        );
        add_draw(WorldDrawKind::model, draw_list.models.size() - 1);
        for (auto& carried : carried_draws)
            draw_list.models.push_back(std::move(carried));
    };
    const auto plan_object_feature = [&](MatchFeatureDraw& feature) {
        // A frame of dots draws no feature's model: a wreck or a rock of its
        // own model is a pixel or two there.
        if (dots)
            return;
        // The placed record's object, rotation words and position
        // go to the stand-in unit, which then draws like any unit; the
        // frame's draws keep a copy of it as it draws this feature.
        models.feature_unit.bank = feature.rotation.xy;
        models.feature_unit.heading = static_cast<uint16_t>(feature.rotation.xz);
        models.feature_unit.pitch = feature.rotation.yz;
        models.feature_unit.position = {feature.position.x, feature.position.y, feature.position.z};
        const model_render::ModelRef model{
            &feature.instance,
            &model_render::prepare_model(models.library, feature.instance.model_handle()),
            &feature.state,
            &models.feature_unit,
            oa::world_unit_def(&world_record, models.feature_unit.def)
        };
        model_render::note_piece_changes(model);
        draw_list.stand_ins.push_back(models.feature_unit);
        // Drawn only over the map the view shows.
        add_model(
            model,
            region_on_map(
                model_region(
                    models, renderer, live_world, model, model_render::UnitSupersampling::off
                ),
                renderer,
                map_width,
                map_height
            ),
            false,
            model_render::UnitSupersampling::off,
            static_cast<int32_t>(draw_list.stand_ins.size() - 1)
        );
        draw_list.models.back().on_map = true;
    };
    advance_gaf_feature_anims(match_->simulation().tick);
    // plan_feature_draw picks each sprite feature's frames, its
    // shadow first while FeatureShadows is on, and which blend through the
    // alpha table; a record playing a burn, die or reclamate sequence shows
    // the frames it has reached.
    const auto anim_frame = [&](std::size_t index,
                                bool first) -> const oa::formats::gaf::RenderedFrame* {
        if (index >= match_gaf_anims_.size() || match_gaf_anims_[index].frames.empty())
            return nullptr;
        const auto& anim = match_gaf_anims_[index];
        return first ? &anim.frames.front()
                     : &anim.frames[std::min(
                           static_cast<std::size_t>(anim.frame), anim.frames.size() - 1
                       )];
    };
    const auto plan_sprite_feature = [&](const MatchGafFeatureDraw& feature,
                                         const oa::present::model::FeatureDraw& plan,
                                         const std::array<uint32_t, 3>& stands,
                                         const oa::present::world_renderer::ScreenPoint& place) {
        plan_commit();
        const auto* plot = oa::world_plot(&world_record, feature.cell_x, feature.cell_z);
        const auto* record =
            plot != nullptr && (plot->flags & OA_PLOT_FLAG_ANIMATING_FEATURE) != 0
                ? oa::sim::feature_runtime::feature_record(world_record, plot->feature_record)
                : nullptr;
        for (int32_t index = 0; index < plan.sprite_count; ++index) {
            const auto& sprite = plan.sprites[index];
            if (sprite.shadow && !shadows_drawn(draw_list))
                continue;
            const oa::formats::gaf::RenderedFrame* image = nullptr;
            if (sprite.frame == oa::present::model::FeatureFrame::placed) {
                if (record != nullptr) {
                    const auto& cursor =
                        sprite.shadow ? record->sprite.shadow : record->sprite.animation;
                    image = feature_sequence_image(cursor.sequence, cursor.frame);
                }
                // A record whose sequence is not loaded keeps the definition's body.
                if (image == nullptr && !sprite.shadow)
                    image = anim_frame(feature.anim, false);
            } else {
                image = anim_frame(
                    sprite.shadow ? feature.shadow_anim : feature.anim,
                    sprite.frame == oa::present::model::FeatureFrame::first
                );
            }
            if (image == nullptr)
                continue;
            const int8_t height = feature.feature_index < world_record.feature_def_count
                                      ? world_record.feature_defs[feature.feature_index].height
                                      : int8_t{0};
            // A feature that is destroyed goes up in a ball of fire, as tall as
            // it is painted from every side. One that burns or is reclaimed
            // still stands as it stood.
            const bool bursting =
                !sprite.shadow && record != nullptr && oa::sim::feature_runtime::is_dying(*record);
            const bool upright = bursting || oa::present::world_renderer::feature_stands(height);
            const bool lies_on_terrain = sprite.shadow || !upright;
            draw_list.sprites.push_back({image, place, sprite.shadow, true, lies_on_terrain});
            draw_list.sprites.back().one_card = bursting;
            draw_list.sprites.back().key = sprite_key(*image);
            draw_list.sprites.back().world_position = oa::present::scene::FixedPoint{
                static_cast<int32_t>(stands[0]),
                static_cast<int32_t>(stands[1]),
                static_cast<int32_t>(stands[2])
            };
            draw_list.sprites.back().grounded = upright;
            add_draw(
                sprite.translucent ? WorldDrawKind::blended_sprite : WorldDrawKind::sprite,
                draw_list.sprites.size() - 1
            );
        }
    };
    // Selection boxes go to the bridge: the overlay projects about the
    // game's battlefield corner, the bridge's 8-bit view starts at it, and
    // each line captures the tiles it crosses before drawing.
    const auto band_colours = picture_colours(oa::present::PictureUse::effect);
    const oa::PaletteBytes band_palette = palette_bytes(band_colours);

    struct SelectionLines {
        WorldDrawList* list;
        const oa::PaletteBytes* palette;
    } selection_lines{&draw_list, &band_palette};

    oa::present::world_renderer::OverlayRaster selection_raster{};
    selection_raster.user = &selection_lines;
    selection_raster.line =
        [](
            void* user, oa::Surface*, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color
        ) {
            const auto& into = *static_cast<SelectionLines*>(user);
            constexpr int32_t left = oa::present::world_renderer::battlefield_origin_x;
            constexpr int32_t top = oa::present::world_renderer::battlefield_origin_y;
            const std::size_t entry = std::size_t{color} * 4U;
            add_selection_line(
                *into.list,
                {x0 - left,
                 y0 - top,
                 x1 - left,
                 y1 - top,
                 {(*into.palette)[entry], (*into.palette)[entry + 1], (*into.palette)[entry + 2]}},
                color
            );
        };

    // What the frame drew of the units, for "+stats" and a --frame-rate
    // run's frame log: each unit drawn, those drawn from copies placed
    // between two ticks, and where the unit the log follows was drawn.
    const auto note_unit_drawn = [&](uint16_t unit_index, const oa::Unit& drawn, bool blended) {
        ++frame_draws_.units_drawn;
        frame_draws_.units_between_ticks += blended ? 1 : 0;
        if (unit_index == frame_draws_.probe_unit) {
            frame_draws_.probe_drawn = true;
            frame_draws_.probe_x = drawn.position.x;
            frame_draws_.probe_z = drawn.position.z;
        }
    };
    // Photo mode keeps the player's camera on the match. A selection box
    // drawn from that camera sits where the unit was before the photo camera
    // moved. With Show selection on, the box uses the camera this frame
    // draws, which is the photo camera, so it surrounds the unit on screen
    // and in the photo. Every other frame keeps the match's camera, and makes
    // no copy of the game.
    std::optional<oa::Game> photo_selection_game;
    const oa::Game* selection_game = &world_record.game;
    if (photo_show_selection()) {
        auto& photo_game = photo_selection_game.emplace(world_record.game);
        photo_game.camera_x = static_cast<uint32_t>(renderer.camera_x);
        photo_game.camera_y = static_cast<uint32_t>(renderer.camera_y);
        selection_game = &photo_game;
    }
    // The dots of a frame of dots, drawn over the fog, and the colour of a
    // selected unit's frame: the selection boxes' own.
    std::vector<FarViewDot> far_dots;
    const auto palette_rgb = [this](uint8_t index) {
        const auto at = static_cast<std::size_t>(index) * 4U;
        return std::array<uint8_t, 3>{
            match_palette_[at], match_palette_[at + 1U], match_palette_[at + 2U]
        };
    };
    const auto selected_frame = palette_rgb(
        oa::present::world_renderer::game_ui_color(
            world_record.game, oa::present::world_renderer::ui_color_rotated_box
        )
    );
    // A unit at its place in the draw order: in a frame of dots its dot,
    // else what its plan worked out before (plan_unit_draws).
    const auto plan_unit = [&](uint16_t unit_index, UnitPlan& plan) {
        if (dots) {
            const auto& model = plan.model;
            if (model.instance == nullptr)
                return;
            // Where the unit shows: between the ticks, or on another
            // machine's playout, where its copies are drawn.
            const bool shown_elsewhere = between_ticks || plan.pose.has_value();
            const auto screen =
                shown_elsewhere
                    ? project_match_point(
                          viewport,
                          oa::sim::match_runtime::fixed_words(
                              shown_unit_position(models, world_record, unit_index)
                          )
                      )
                    : project_match_point(
                          viewport, oa::sim::match_runtime::fixed_words(model.unit->position)
                      );
            note_unit_drawn(unit_index, *model.unit, shown_elsewhere);
            // A carried unit shows in its carrier's dot.
            if (model.unit->attach_parent != 0)
                return;
            // Brain Lab's inspected unit is marked as a selected one is.
            const bool selected = show_boxes && ((model.unit->flags & OA_UNIT_FLAG_SELECTED) != 0 ||
                                                 brain_lab().marks(model.unit->id));
            // The seat is set only while cues are in effect, which is what
            // leaves the square out for the marker.
            const int seat = oa::present::colour_vision::shape_cues_active() &&
                                     model.unit->owner_index < OA_PLAYER_COUNT
                                 ? static_cast<int>(model.unit->owner_index)
                                 : -1;
            far_dots.push_back(
                {screen.x,
                 screen.y,
                 palette_rgb(oa::ui::hud::player_dot_color(world_record, model.unit->owner_index)),
                 selected,
                 selected_frame,
                 seat}
            );
            return;
        }
        if (plan.model.instance == nullptr)
            return;
        const auto& shown = plan.shown;
        note_unit_drawn(unit_index, *shown.unit, plan.from_copies);
        // A selected unit's box, and Brain Lab's inspected unit's, is
        // outlined before the unit draws, unless the interface is not drawn.
        if (show_boxes &&
            ((shown.unit->flags & OA_UNIT_FLAG_SELECTED) != 0 ||
             brain_lab().marks(shown.unit->id)) &&
            !shown.instance->model().objects.empty())
            oa::present::world_renderer::overlay_selection_box(
                *selection_game,
                selection_raster,
                &models.bridge.surface,
                *shown.unit,
                shown.instance->model().objects.front()
            );
        if (!plan.adds_draw)
            return;
        draw_list.models.push_back(std::move(plan.draw));
        add_draw(WorldDrawKind::model, draw_list.models.size() - 1);
        for (auto& carried : plan.carried)
            draw_list.models.push_back(std::move(carried));
    };
    // A record's shatter fragment, drawn into
    // the model bridge and written back before the record's sprite.
    const auto plan_fragment = [&](const oa::sim::effect_particles::ParticleDraw& item) {
        // A frame of dots draws no model.
        if (dots)
            return;
        const auto& fragment = *item.fragment;
        const auto& look = fragment.look;
        if (look.model == nullptr)
            return;
        const auto* prepared =
            prepared_type_model(models.library, loaded_commander_types_, *look.model);
        if (prepared == nullptr || look.object >= prepared->objects.size() ||
            look.primitive >= prepared->objects[look.object].primitives.size())
            return;
        // Part of the way through the ticks' flight and spin.
        const FixedVec3 at =
            point_along_step(item.position, item.motion, presentation.batch, presentation.fraction);
        oa::present::scene::Turn spin{item.spin[0], item.spin[1], item.spin[2]};
        if (between_ticks)
            spin = {
                angle_along_step(
                    item.spin[0], item.spin_motion[0], presentation.batch, presentation.fraction
                ),
                angle_along_step(
                    item.spin[1], item.spin_motion[1], presentation.batch, presentation.fraction
                ),
                angle_along_step(
                    item.spin[2], item.spin_motion[2], presentation.batch, presentation.fraction
                )
            };
        const oa::present::scene::FixedPoint position{
            wrap_sub(at.x, camera_fixed(renderer.camera_x)),
            at.y,
            wrap_sub(at.z, camera_fixed(renderer.camera_y))
        };
        const int32_t x = signed_high_word(position.x) + renderer.origin_x;
        const int32_t y =
            signed_high_word(position.z) - (signed_high_word(position.y) >> 1) + renderer.origin_y;
        // A turned point stays within the sum of its magnitudes.
        int32_t reach = 0;
        for (const auto& point : fragment.points)
            reach = std::max(
                reach,
                std::abs(signed_high_word(point.x)) + std::abs(signed_high_word(point.y)) +
                    std::abs(signed_high_word(point.z))
            );
        reach += kModelRegionMargin;
        add_fragment(
            draw_list,
            fragment,
            prepared->objects[look.object],
            look.primitive,
            position,
            spin,
            {x - reach, y - reach, x + reach, y + reach}
        );
        add_draw(WorldDrawKind::fragment, draw_list.fragments.size() - 1);
    };
    // The explosions' flashes light the frame as strongly as the player's
    // Explosion flash setting asks, held lower where the mod's profile
    // designs them lower (ui.explosion-flash); off, none is planned, and
    // none without the match's light table.
    const auto flash_level = view_rules::explosion_flash_drawn(ui_rules(), explosion_flash());
    const bool flashes_drawn = flash_level != oa::ui::engine_settings::ExplosionFlash::off &&
                               !picture_colours(oa::present::PictureUse::effect).light.empty();
    draw_list.flash_strength = flash_level == oa::ui::engine_settings::ExplosionFlash::reduced
                                   ? FlashStrength::reduced
                                   : FlashStrength::full;
    // Explosion records and the effect layers. An explosion record's flash
    // and sprite are raised by half the record's whole height rounded down,
    // as draw_explosions culls the record and the game places them, so an
    // odd height does not lift them a row; the layers' items are raised to
    // the nearest pixel.
    auto effect_lift = HeightLift::nearest;
    bool explosion_pass = false;
    uint16_t effect_layer = 0;
    auto plan_effect = [&](const oa::sim::effect_particles::ParticleDraw& item) {
        if (item.kind == oa::sim::effect_particles::DrawKind::fragment) {
            plan_fragment(item);
            return;
        }
        const std::array<uint32_t, 3> at{
            static_cast<uint32_t>(item.position.x),
            static_cast<uint32_t>(item.position.y),
            static_cast<uint32_t>(item.position.z)
        };
        try {
            if (item.sight_gated && !frame_shows_point(at))
                return;
        } catch (const std::exception&) {
            return;
        }
        // Part of the way through the ticks' steps, on the scene's map
        // pixels. The square is clipped here; the shared draw appends it.
        const auto shown_position =
            point_along_step(item.position, item.motion, presentation.batch, presentation.fraction);
        const auto shown_words = oa::sim::match_runtime::fixed_words(shown_position);
        if (shows_off_map(draw_list, shown_words, live_renderer_active()))
            return;
        const auto place = place_world_point(scene_view, shown_words, effect_lift);
        oa::present::effects::EffectItem effect;
        effect.place = {place.x, place.y};
        effect.world = scene_position(shown_position);
        effect.palette_index = item.color;
        effect.emissive = effect_layer == oa::sim::effect_particles::layer_nano;
        if (item.kind == oa::sim::effect_particles::DrawKind::pixel) {
            effect.kind = oa::present::effects::EffectKind::pixel;
            // The square covers the scene pixels of its map pixels, from
            // its top left corner at the point, and one at least; clipped to
            // the frame before it is filled.
            const uint32_t step = oa::present::scene_step(scene_view.scale);
            const auto span = [step](int32_t from, uint32_t into) {
                const int64_t first = oa::present::first_scene_pixel(from, step, into % step);
                const int64_t end = oa::present::first_scene_pixel(
                    int64_t{from} + oa::sim::effect_particles::pixel_item_side, step, into % step
                );
                return std::pair<int64_t, int64_t>{first, std::max(end, first + 1)};
            };
            const auto [left, right] = span(place.x, phase[0]);
            const auto [top, bottom] = span(place.y, phase[1]);
            effect.left = static_cast<int32_t>(std::clamp<int64_t>(left, 0, world_surface.width));
            effect.top = static_cast<int32_t>(std::clamp<int64_t>(top, 0, world_surface.height));
            effect.right = static_cast<int32_t>(std::clamp<int64_t>(right, 0, world_surface.width));
            effect.bottom =
                static_cast<int32_t>(std::clamp<int64_t>(bottom, 0, world_surface.height));
            const oa::present::effects::EffectItem items[]{effect};
            const oa::present::effects::EffectTables tables{match_palette_.data(), false, {}};
            oa::present::effects::dispatch_effects(draw_list, items, tables);
            return;
        }
        const bool flash = item.kind == oa::sim::effect_particles::DrawKind::flash;
        if ((item.kind != oa::sim::effect_particles::DrawKind::sprite && !flash) ||
            (flash && !flashes_drawn) || item.sequence == nullptr || item.frame < 0 ||
            static_cast<std::size_t>(item.frame) >= item.sequence->frames.size())
            return;
        const auto* decoded =
            effect_frame(draw_list, *item.sequence, static_cast<std::size_t>(item.frame));
        if (decoded == nullptr)
            return;
        effect.kind = flash ? oa::present::effects::EffectKind::flash
                            : oa::present::effects::EffectKind::sprite;
        effect.picture = decoded;
        effect.key = sprite_key(item.sequence->frames[static_cast<std::size_t>(item.frame)]);
        effect.surface_effect = explosion_pass && !flash;
        effect.explosion = explosion_pass;
        // The game mixes its smoke, sparks and flames with what is under them
        // through its alpha table; an explosion's picture is copied.
        effect.half = !explosion_pass;
        effect.ends_with_map = true;
        const oa::present::effects::EffectItem items[]{effect};
        const oa::present::effects::EffectTables tables{match_palette_.data(), false, {}};
        oa::present::effects::dispatch_effects(draw_list, items, tables);
    };
    const auto visit = [](void* context, const oa::sim::effect_particles::ParticleDraw& item) {
        (*static_cast<decltype(plan_effect)*>(context))(item);
    };
    const auto plan_effect_layers = [&](uint16_t first, uint16_t last) {
        plan_commit();
        for (uint16_t layer = first; layer <= last; ++layer) {
            effect_layer = layer;
            oa::sim::effect_particles::draw_layer(match_->effects(), layer, &plan_effect, visit);
        }
        effect_layer = 0;
    };

    // The features and units this frame draws, placed in the draw order: a
    // feature by the plot holding it, a unit by its depth.
    struct FeatureToDraw {
        MatchFeatureDraw* object{};
        const MatchGafFeatureDraw* sprite{};
        oa::present::model::FeatureDraw plan{};
        /// Where a sprite feature stands in the world, at the height its plan lifts it by.
        std::array<uint32_t, 3> stands{};
        /// Where a sprite feature stands on the scene's map pixels
        /// (place_world_point).
        oa::present::world_renderer::ScreenPoint place{};
    };

    const auto feature_height = [&](uint16_t feature_index) -> int8_t {
        return feature_index < world_record.feature_def_count
                   ? world_record.feature_defs[feature_index].height
                   : int8_t{0};
    };
    std::vector<FeatureToDraw> features_to_draw;
    std::vector<oa::present::world_renderer::FeatureDrawSite> feature_sites;
    // Room for every feature of both kinds, so that the lists do not grow
    // as a frame fills them.
    features_to_draw.reserve(match_features_.size() + match_gaf_features_.size());
    feature_sites.reserve(match_features_.size() + match_gaf_features_.size());
    // A feature off the battlefield is passed over before its fog and its
    // frames are looked at.
    for (auto& feature : match_features_) {
        // A sinking wreck's record moves after the draw was placed. The
        // picture follows it, and stays where the record rests.
        follow_feature_draw(feature, world_record);
        const auto feature_screen = project_match_point(
            viewport,
            {static_cast<uint32_t>(feature.position.x),
             static_cast<uint32_t>(feature.position.y),
             static_cast<uint32_t>(feature.position.z)}
        );
        if (!on_battlefield(feature_screen.x, feature_screen.y) ||
            feature_hidden_by_fog(feature.feature_index, feature.cell_x, feature.cell_z))
            continue;
        features_to_draw.push_back({&feature, nullptr, {}, {}, {}});
        feature_sites.push_back(
            {feature.cell_x, feature.cell_z, feature_height(feature.feature_index)}
        );
    }
    // A sprite feature is culled on the battlefield and drawn over the map
    // pixels it stands on, as the scene lays them at its scale.
    for (const auto& feature : match_gaf_features_) {
        const std::array<uint32_t, 3> position{
            static_cast<uint32_t>(feature.position.x),
            static_cast<uint32_t>(feature.position.y),
            static_cast<uint32_t>(feature.position.z)
        };
        const auto screen = project_match_point(viewport, position);
        if (!on_battlefield(screen.x, screen.y) ||
            feature_hidden_by_fog(feature.feature_index, feature.cell_x, feature.cell_z))
            continue;
        const auto plan =
            oa::present::model::plan_feature_draw(world_record, feature.cell_x, feature.cell_z);
        if (plan.object)
            continue;
        // The game lifts it by the mean height of its cell's corners, not by
        // the cell's own: on a slope the two differ by a few pixels.
        const std::array<uint32_t, 3> stands{
            position[0], static_cast<uint32_t>(plan.lift * 2) << 16, position[2]
        };
        features_to_draw.push_back(
            {nullptr,
             &feature,
             plan,
             stands,
             place_world_point(scene_view, stands, HeightLift::nearest)}
        );
        feature_sites.push_back(
            {feature.cell_x, feature.cell_z, feature_height(feature.feature_index)}
        );
    }
    list_prepare_span.stop();
    plan_work::Span unit_sites_span(plan_work::Phase::unit_sites, true);
    std::vector<uint16_t> units_to_draw;
    std::vector<oa::present::world_renderer::UnitDrawSite> unit_sites;
    auto& unit_plans = models.unit_plans;
    std::size_t attached_units{};
    for (auto& slot : match_->world().slots) {
        if (slot.unit_index == 0 || slot.unit == nullptr || slot.record.type_index == 0)
            continue;
        attached_units += slot.record.attach_parent != 0;
        try {
            if (!frame_shows_unit(slot.unit_index))
                continue;
        } catch (const std::exception&) {
            continue;
        }
        // A unit drawn on its playout is kept and ordered where it is drawn;
        // whether it is seen stays with its simulated place.
        const auto pose = mirrored_pose(models, world_record, slot.unit_index, moment);
        const auto unit_screen = project_match_point(
            viewport,
            pose ? oa::sim::match_runtime::fixed_words(pose->position) : slot.unit->position
        );
        if (!on_battlefield(unit_screen.x, unit_screen.y))
            continue;
        if (live_world && dots) {
            // Strategic dots use record interpolation alone: no model image,
            // piece pose, transform or carried model is prepared for them.
            if (!match_->runtime_state(slot.unit_index).instance)
                continue;
            const bool shown_elsewhere = between_ticks || pose.has_value();
            const auto shown = shown_elsewhere
                                   ? shown_unit_position(models, world_record, slot.unit_index)
                                   : slot.record.position;
            note_unit_drawn(slot.unit_index, slot.record, shown_elsewhere);
            if (slot.unit_index == frame_draws_.probe_unit) {
                frame_draws_.probe_x = shown.x;
                frame_draws_.probe_z = shown.z;
            }
            // Attached children share their carrier's dot, as in the classic view.
            if (slot.record.attach_parent == 0)
                draw_list.unit_markers.push_back(unit_marker_draw(&slot.record, shown));
            continue;
        }
        const auto model = unit_model(models, slot.unit_index);
        if (model.instance == nullptr)
            continue;
        // These lookups also serve the deferred plan: no tick runs between
        // finding a unit's draw site and preparing its model in draw order.
        const auto place = units_to_draw.size();
        if (unit_plans.plans.size() <= place)
            unit_plans.plans.emplace_back();
        auto& plan = unit_plans.plans[place];
        plan.unit_index = slot.unit_index;
        plan.model = model;
        plan.pose = pose;
        plan.preplanning_geometry = nullptr;
        plan.preplanning_owner = reinterpret_cast<uintptr_t>(slot.unit);
        plan.preplanning_generation = match_->runtime_state(slot.unit_index).instance_generation;
        if (models.preplanning_visibility.view && plan_frame.shadow_type_supported &&
            plan_frame.shadow_type_supported(plan_frame.shadow_type_context, model))
            plan.preplanning_geometry = preplanning_geometry(models, model);
        units_to_draw.push_back(slot.unit_index);
        unit_sites.push_back(
            {pose ? pose->position.z : model.unit->position.z,
             model.unit->flags,
             pose ? pose->position.x : model.unit->position.x,
             model.unit->footprint_x,
             model.unit->footprint_z}
        );
    }
    // A carrier may add one real child record beside that child's ordinary
    // false-linked slot. Features and the possible build ghost complete a
    // conservative upper bound before any sentinel can change allowances.
    static_assert(renderer_live_gpu::largest_model_instance_count < 65000);
    const uint64_t model_upper_bound =
        uint64_t{units_to_draw.size()} + attached_units + match_features_.size() + 1;
    models.preplanning_visibility.budget_safe =
        model_upper_bound < renderer_live_gpu::largest_model_instance_count;
    unit_sites_span.stop();
    plan_work::Span sort_span(plan_work::Phase::battlefield_sort, true);
    oa::present::world_renderer::BattlefieldDrawPlan draw_plan;
    // The game counts the ground's draw rows from the camera, so a Full
    // photo tile counts them from the whole photo's camera: a unit and a
    // feature that overlap then draw in the order the whole photo draws them.
    const int32_t order_camera_y = photo_tile_map_offset_.has_value()
                                       ? renderer.camera_y - (*photo_tile_map_offset_)[1]
                                       : renderer.camera_y;
    oa::present::world_renderer::plan_battlefield_draws(
        feature_sites, unit_sites, order_camera_y, draw_plan
    );
    sort_span.stop();
    const auto plan_feature = [&](uint32_t index) {
        auto& feature = features_to_draw[index];
        if (feature.object != nullptr)
            plan_object_feature(*feature.object);
        else
            plan_sprite_feature(*feature.sprite, feature.plan, feature.stands, feature.place);
    };
    // The units of a run of the draw order (UnitPlans::run) are planned
    // before the list takes them: what each is drawn as is found here, in
    // the order, then each is planned on whichever drawing thread takes it
    // (plan_unit_draws). A frame of dots plans none.
    const auto plan_unit_run = [&] {
        if (dots)
            return;
        plan_work::Span run_prepare_span(plan_work::Phase::run_prepare, true);
        for (const auto place : unit_plans.run) {
            const uint16_t unit_index = units_to_draw[place];
            auto& plan = unit_plans.plans[place];
            if (plan.model.instance == nullptr)
                continue;
            // The movement state's speed: an idle mobile shows the first
            // frame of its animated textures.
            plan.idle = false;
            if (unit_index < match_->world().slots.size())
                if (const auto* movement = match_->ground_runtime(unit_index))
                    plan.idle = movement->movement.speed == 0;
            // A unit of another machine's player draws from its copies on
            // every frame, whole ticks included: they stand on its playout,
            // near its simulated place and moved on ahead of it between
            // records.
            plan.from_copies =
                (primed_rigs && unit_or_cargo_primed(models, world_record, unit_index)) ||
                (between_ticks && unit_or_cargo_moved(models, world_record, unit_index)) ||
                plan.pose.has_value();
        }
        run_prepare_span.stop();
        plan_unit_draws(models, plan_frame, draw_pool_.get());
    };
    // The battlefield draws far to near: effect layers 0 to 2 (wakes among
    // them), the lying features, layers 3 and 4, then row by row the ground
    // units and the standing features, layers 5 and 6, the projectiles,
    // debris and explosions, layer 7, the units off the ground, then layers 8
    // and 9 (smoke); the fog goes over them all, and the order overlays over
    // the fog. The Full tier lays New unit shadows over the draws before the
    // ground pass (WorldDrawList::ground_pass_start).
    plan_effect_layers(0, 2);
    for (const auto index : draw_plan.lying_features)
        plan_feature(index);
    plan_effect_layers(3, 4);
    draw_list.ground_pass_start = draw_list.draws.size();
    unit_plans.run.clear();
    for (const auto& draw : draw_plan.ground)
        if (draw.kind == oa::present::world_renderer::DrawnThing::unit)
            unit_plans.run.push_back(draw.index);
    plan_unit_run();
    for (const auto& draw : draw_plan.ground) {
        if (draw.kind == oa::present::world_renderer::DrawnThing::unit)
            plan_unit(units_to_draw[draw.index], unit_plans.plans[draw.index]);
        else
            plan_feature(draw.index);
    }
    plan_effect_layers(5, 6);
    // The battlefield rectangle the load screen sets, over the visible map
    // area, which the projectiles' lenses and the explosion records are
    // culled to.
    const oa::sim::effect_particles::ExplosionView explosion_view{
        renderer.camera_x,
        renderer.camera_y,
        {oa::sim::effect_particles::battlefield_screen_x,
         oa::sim::effect_particles::battlefield_screen_y,
         oa::sim::effect_particles::battlefield_screen_x + vis_w - 1,
         oa::sim::effect_particles::battlefield_screen_y + vis_h - 1}
    };
    if (!dots)
        plan_projectile_models(models);
    // Every captured tile goes back to the frame after the projectiles.
    add_draw(WorldDrawKind::commit_always, 0);
    plan_match_projectiles(draw_list, scene_view, explosion_view);
    // Nano streams are the type-6 particles; the beam line is a debug aid.
    const auto debug_beams = options_.debug_order_lines
                                 ? match_->nano_lasers()
                                 : std::vector<oa::sim::match_runtime::Match::NanoLaser>{};
    for (const auto& beam : debug_beams) {
        const auto from = project_match_point(scene_view, beam.from);
        const std::array<uint32_t, 3> dest{
            static_cast<uint32_t>(beam.to_origin[0] + beam.to_extent[0] / 2),
            static_cast<uint32_t>(beam.to_origin[1] + beam.to_extent[1] / 2),
            static_cast<uint32_t>(beam.to_origin[2] + beam.to_extent[2] / 2)
        };
        const auto to = project_match_point(scene_view, dest);
        const auto pal = static_cast<std::size_t>(0xa1) * 4U;
        const std::array<uint8_t, 3> color =
            pal + 2 < match_palette_.size()
                ? std::array<
                      uint8_t,
                      3>{match_palette_[pal], match_palette_[pal + 1], match_palette_[pal + 2]}
                : std::array<uint8_t, 3>{80, 255, 80};
        add_world_line(draw_list, {from.x, from.y, to.x, to.y, color});
    }
    // The in-bounds pass starts with the debris pieces: each piece's object is turned
    // by its spin and drawn at its origin, culled on
    // that origin, in its unit's team colour.
    const auto& debris_table = match_->effects().debris;
    auto plan_debris_piece = [&](const oa::sim::effect_particles::DebrisPiece& live) {
        if (dots)
            return;
        // Part of the way through the tick's fall and spin, by the piece's slot.
        const auto slot = static_cast<std::size_t>(&live - std::begin(debris_table));
        const auto piece =
            presented_debris(presentation.debris, renderer.tick, slot, live, presentation.fraction);
        if (piece.model == nullptr || piece.object >= piece.model->objects.size())
            return;
        const auto& object = piece.model->objects[piece.object];
        const auto* prepared =
            prepared_type_model(models.library, loaded_commander_types_, *piece.model);
        if (prepared == nullptr)
            return;
        const auto* owner = oa::world_unit_at(&world_record, piece.unit);
        DebrisDraw drawn{};
        drawn.team = renderer.team_colors[(owner != nullptr ? owner->owner_index : 0) % 10];
        const int32_t x =
            signed_high_word(wrap_sub(piece.position.x, camera_fixed(renderer.camera_x))) +
            renderer.origin_x;
        const int32_t y =
            signed_high_word(wrap_sub(piece.position.z, camera_fixed(renderer.camera_y))) -
            (signed_high_word(piece.position.y) >> 1) + renderer.origin_y;
        // A turned point stays within the sum of its magnitudes.
        int32_t reach = 0;
        for (const auto& vertex : object.vertices)
            reach = std::max(
                reach,
                std::abs(signed_high_word(vertex.x)) + std::abs(signed_high_word(vertex.y)) +
                    std::abs(signed_high_word(vertex.z))
            );
        reach += kModelRegionMargin;
        const auto& prepared_object = prepared->objects[piece.object];
        drawn.body =
            object_part(object, prepared_object, {piece.spin[2], piece.spin[1], piece.spin[0]});
        drawn.origin = {piece.position.x, piece.position.y, piece.position.z};
        add_debris(
            draw_list, drawn, {{x - reach, y - reach, x + reach, y + reach}, &prepared_object}
        );
        add_draw(WorldDrawKind::debris, draw_list.debris.size() - 1);
    };
    // The pieces' particles start in the match's tick, never here.
    oa::sim::effect_particles::draw_debris(
        match_->effects(),
        &plan_debris_piece,
        [](void* context, const oa::sim::effect_particles::DebrisPiece& piece) {
            (*static_cast<decltype(plan_debris_piece)*>(context))(piece);
        }
    );
    effect_lift = HeightLift::down;
    explosion_pass = true;
    oa::sim::effect_particles::draw_explosions(
        match_->effects(), explosion_view, &plan_effect, visit
    );
    effect_lift = HeightLift::nearest;
    explosion_pass = false;
    plan_effect_layers(7, 7);
    unit_plans.run.assign(draw_plan.raised_units.begin(), draw_plan.raised_units.end());
    plan_unit_run();
    for (const auto index : draw_plan.raised_units)
        plan_unit(units_to_draw[index], unit_plans.plans[index]);
    // The building being placed, as the profile's build preview shows it.
    if (!bare && !dots && ready_build_preview(models)) {
        auto& preview = models.build_preview;
        const model_render::ModelRef model{
            &preview.instance,
            &model_render::prepare_model(models.library, preview.instance.model_handle()),
            &preview.state,
            &preview.unit,
            oa::world_unit_def(&world_record, preview.unit.def)
        };
        model_render::note_piece_changes(model);
        model_render::update_model_transforms(model);
        // Its look at this tick of its pulse, which starts again as the
        // player turns it, at every zoom and however often frames are drawn.
        constexpr uint32_t pulse = view_rules::build_preview_pulse_ticks;
        const uint32_t pulse_tick = (renderer.tick % pulse + pulse - build_turn_phase_) % pulse;
        // A sweep runs toward the facing the building is built in, which
        // the build order carries, also while the preview of a type that
        // faces its opponent is turned toward the nearest enemy.
        preview.state.build_bands = build_preview_bands(
            model, ui_rules().build_preview, pending_build_facing(), pulse_tick
        );
        draw_list.stand_ins.push_back(preview.unit);
        add_model(
            model,
            model_region(models, renderer, live_world, model, model_render::UnitSupersampling::off),
            false,
            model_render::UnitSupersampling::off,
            static_cast<int32_t>(draw_list.stand_ins.size() - 1)
        );
    }
    plan_effect_layers(8, 8);
    plan_effect_layers(9, 9);
    // Every band of the frame draws the list: on the drawing threads at
    // once, or in order on this one.
    std::ignore = collect_match_effect_sources();
    // The card's stages read the models as they stand once every one is
    // planned: a unit's records are shared by the draws that show it.
    if (card_world)
        describe_meshes(draw_list, renderer);
    auto& view = draw_list.view;
    view.camera_x = camera_x;
    view.camera_y = camera_y;
    view.phase_x = phase[0];
    view.phase_y = phase[1];
    view.scale = scene_view.scale;
    view.width = static_cast<int32_t>(world_surface.width);
    view.height = static_cast<int32_t>(world_surface.height);
    view.clip = {
        world_pixel_clip_.x,
        world_pixel_clip_.y,
        world_pixel_clip_.x + world_pixel_clip_.w,
        world_pixel_clip_.y + world_pixel_clip_.h
    };
    {
        // The scene's pixels that show the map, as its terrain was filled.
        const auto across = oa::present::world_renderer::shown_map_span(
            camera_x, static_cast<uint32_t>(map_width), draw_scale, phase[0]
        );
        const auto down = oa::present::world_renderer::shown_map_span(
            camera_y, static_cast<uint32_t>(map_height), draw_scale, phase[1]
        );
        view.shown_map = {across.first, down.first, across.end, down.end};
    }
    draw_list.projectile_shadow =
        models.projectile_shadow_picture.width != 0 ? &models.projectile_shadow_picture : nullptr;
    draw_list.line_thickness = 1;
    BandInputs frame_draw{};
    frame_draw.rgb = world_surface.rgb.data();
    frame_draw.palette = &band_palette;
    frame_draw.bridge = &models.bridge;
    frame_draw.display = &models.display;
    frame_draw.light_table = band_colours.light.empty() ? nullptr : band_colours.light.data();
    frame_draw.projectile_shadow = &models.projectile_shadow;
    frame_draw.debris_view = {0, 0, vis_w - 1, vis_h - 1};
    // A scene the area pass reduces draws its thin lines about one screen
    // pixel thick; every other frame draws them as the game always has.
    if (scaling.method == SceneMethod::area) {
        draw_list.line_thickness =
            oa::present::world_renderer::scene_line_thickness(draw_scale, match_zoom());
        frame_draw.bridge_line_thickness =
            oa::present::world_renderer::scene_line_thickness(1.0F, match_zoom());
    }
    // The card draws every kind of the list in the Full tier; the bands
    // draw nothing there. The open megamap covers the whole battlefield
    // (draw_megamap), so under it the processor draws neither the list nor
    // the fog: the planning above still runs, for what reads it.
    const bool covered = !directed && megamap_shown();
    if (!card_world && !live_world && !covered) {
        // Software and Hardware 2D enter the classic picture. The live slot
        // is not theirs.
        BandFrame prepared;
        prepared.models = &models;
        prepared.draw = &frame_draw;
        prepared.pool = draw_pool_.get();
        const auto width = view.width > 0 ? static_cast<uint32_t>(view.width) : 0U;
        const auto height = view.height > 0 ? static_cast<uint32_t>(view.height) : 0U;
        oa::present::renderer::Hooks hooks;
        hooks.context = &models;
        hooks.create_resources = picture_resources;
        hooks.resize = picture_resize;
        hooks.draw = draw_registered_bands;
        hooks.teardown = picture_teardown;
        const oa::ui::engine_settings::Renderer selected_renderer = active_renderer();
        const oa::ui::engine_settings::Renderer classic =
            picture_path(selected_renderer) == oa::present::renderer::Path::classic
                ? selected_renderer
                : oa::ui::engine_settings::Renderer::software;
        bind_engine_path(oa::present::renderer::Path::classic, classic, hooks);
        clear_engine_live_picture();
        oa::present::renderer::present(
            oa::present::renderer::Path::classic,
            oa::present::renderer::View{width, height},
            &prepared
        );
    }
    mark(Stage::match_post);
    oa::present::bind_display(bound_display);
    mark_profile(OA_PROFILE_RENDER_STUFF);
    const auto fog_pass = [&](FogPasses passes) {
        apply_match_fog(
            world_surface,
            camera_x,
            camera_y,
            scene_view.destination_x,
            scene_view.destination_y,
            scene_w,
            scene_h,
            draw_scale,
            passes
        );
    };
    // The dithered fog clears every other pixel of the scene. Where the card
    // enlarges the scene, or it is resampled nearest at another scale, those
    // pixels would grow into blocks or break into a pattern that moves with
    // the zoom, so the fog draws the even tone the dither averages to.
    fog_shading_.dither_even =
        scaling.method == SceneMethod::magnify ||
        (scaling.method == SceneMethod::nearest && draw_scale != match_zoom());
    if (!live_world && !covered)
        fog_pass(FogPasses::both);
    // The dots over the fog, as the minimap shows its units over its own.
    if (dots && !live_world) {
        const int32_t picture_w = static_cast<int32_t>(world_surface.width);
        const int32_t picture_h = static_cast<int32_t>(world_surface.height);
        for (FarViewDot& dot : far_dots) {
            if (dot.player < 0 || dot.player >= OA_PLAYER_COUNT)
                continue;
            // The picture is only part of the map. A unit whose centre is
            // outside it is not drawn at the edge.
            if (dot.x < 0 || dot.y < 0 || dot.x >= picture_w || dot.y >= picture_h) {
                dot.framed = false;
                continue;
            }
            const oa::ui::hud::CompactMarkerPlace place =
                oa::ui::hud::compact_marker_place(picture_w, picture_h, dot.x, dot.y);
            oa::ui::hud::stamp_compact_marker(
                world_surface.rgb.data(),
                picture_w,
                picture_h,
                dot.x,
                dot.y,
                dot.player,
                dot.colour[0],
                dot.colour[1],
                dot.colour[2]
            );
            // The frame follows the marker after it moves in from the edge.
            dot.x = place.left + oa::ui::hud::kCompactMarkerCentre;
            dot.y = place.top + oa::ui::hud::kCompactMarkerCentre;
        }
        // The selected frame is drawn after the marker, so the marker does
        // not cover it.
        draw_far_view_dots(
            world_surface.rgb.data(),
            static_cast<int32_t>(world_surface.width),
            static_cast<int32_t>(world_surface.height),
            far_dots
        );
    }
    // Magnified scenes must carry their effects through the same camera shift
    // and sampling as their terrain, rather than becoming fixed opaque overlays.
    if (!card_world && !live_renderer_active() && scaling.method == SceneMethod::magnify) {
        const auto place = drawn_view_place();
        const float zoom = match_zoom();
        compose_match_effect_pixels(
            world_surface.rgb,
            world_surface.width,
            world_surface.height,
            world_surface.width * 3,
            3,
            static_cast<float>((camera_x - place[0]) * zoom),
            static_cast<float>((camera_y - place[1]) * zoom),
            draw_scale / zoom,
            draw_scale / zoom
        );
    }
    // A scene drawn apart becomes the world layer's picture at the zoom, on
    // which everything after the fog is drawn in screen pixels.
    if (scaling.apart) {
        match_world_cpu_.width = static_cast<uint32_t>(bf_w);
        match_world_cpu_.height = static_cast<uint32_t>(bf_h);
        match_world_cpu_.rgb.resize(
            static_cast<std::size_t>(bf_w) * static_cast<std::size_t>(bf_h) * 3U
        );
        const oa::present::world_renderer::RgbSource scene{
            world_surface.rgb.data(), world_surface.width, world_surface.height, world_surface.width
        };
        const oa::present::world_renderer::RgbTarget picture{
            match_world_cpu_.rgb.data(),
            match_world_cpu_.width,
            match_world_cpu_.height,
            match_world_cpu_.width
        };
        // The passes a scene drawn apart adds are timed for the step-down.
        if (scaling.method == SceneMethod::area)
            area_filter_scene(world_surface);
        else if (
            const auto error = oa::present::world_renderer::resample_nearest_rgb24(
                scene,
                static_cast<float>(static_cast<double>(match_zoom()) / draw_scale),
                picture,
                draw_pool_.get()
            );
            error != oa::present::world_renderer::AreaError::none
        )
            throw std::runtime_error(
                std::string("cannot resample the battlefield's scene: ") +
                oa::present::world_renderer::area_error_text(error)
            );
        // The card magnifies the scene itself; what the painters change on
        // the nearest picture is found against it, the base.
        if (scaling.method == SceneMethod::magnify)
            accelerated_.base.assign(match_world_cpu_.rgb.begin(), match_world_cpu_.rgb.end());
        match_scene_cpu_ = {
            world_surface.width, world_surface.height, std::move(world_surface.rgb)
        };
        world_surface = {
            match_world_cpu_.width, match_world_cpu_.height, std::move(match_world_cpu_.rgb)
        };
        world_pixel_clip_ = {0, 0, bf_w, bf_h};
    }
    if (!card_world && !live_renderer_active() && scaling.method != SceneMethod::magnify)
        compose_match_effect_pixels(
            world_surface.rgb,
            world_surface.width,
            world_surface.height,
            world_surface.width * 3,
            3,
            0,
            0,
            1,
            1
        );
    // What the painters after the fog draw at places on the map goes where
    // the view shows those places: a view drawn between map pixels moves it
    // by the view's offset, to the nearest screen pixel.
    auto painted = viewport;
    align_order_overlay_viewport(painted);
    // Over the fog tiles: the local player's order overlays while the queue
    // modifier is held (asked of that role, not the pointer word), so that orders
    // queued onto never-mapped or unseen ground stay in view (in 3.1c the
    // smoke and the fog cover them), then the HUD overlay's outline of the
    // build site or the drag box. The fog's profile category takes the time
    // of both.
    if (!bare) {
        if (!live_renderer_active() &&
            (modifier_role_active("order.queue-modifier") || virtual_shift(ModifierUse::order)))
            // What the pass drew is for the checks alone.
            std::ignore = draw_order_overlays(world_surface, painted);
        // What the brains of a Brain Lab match draw, under its panels.
        if (!live_renderer_active() && brain_lab().drawing_shown())
            std::ignore = draw_brain_lab_drawing(world_surface, painted);
        if (build_queue_drag_ && build_queue_drag_->moved)
            draw_build_queue_drag(world_surface, painted);
        else
            draw_build_ghost(world_surface, painted);
        draw_move_formation(world_surface, painted);
        // The box is the pointer's, which a shake does not move.
        auto resting = painted;
        resting.source_x -= shake[0];
        resting.source_y -= shake[1];
        draw_selection_band(world_surface, resting);
    }
    mark_profile(OA_PROFILE_RENDER_FOG);
    match_world_cpu_ = {world_surface.width, world_surface.height, std::move(world_surface.rgb)};
    // Without the interface the frame is the world alone: no panel, bar,
    // label, message, board or overlay is painted over it.
    drawn_health_bars_.clear();
    if (bare) {
        // Photo mode's health bars, and nothing else of the interface, over
        // the processor's battlefield. A live frame draws its own bars after
        // the card's picture replaces this one.
        if (photo_show_health_bars() && !live_renderer_active()) {
            paint_on(PaintLayer::battlefield);
            const auto photo_bars = oa::ui::hud::health_bar_size(match_zoom());
            for (const auto& photo_slot : match_->world().slots) {
                if (photo_slot.unit_index == 0 || photo_slot.unit == nullptr ||
                    photo_slot.record.type_index == 0 || photo_slot.unit->type == nullptr)
                    continue;
                try {
                    if (photo_slot.owner_index != match_view_player() &&
                        !match_->unit_shown(
                            static_cast<uint8_t>(match_view_player()), photo_slot.unit_index
                        ))
                        continue;
                } catch (const std::exception&) {
                    continue;
                }
                const bool shown_elsewhere =
                    between_ticks ||
                    mirrored_pose(models, world_record, photo_slot.unit_index, moment).has_value();
                const auto at =
                    shown_elsewhere
                        ? project_match_point(
                              painted,
                              oa::sim::match_runtime::fixed_words(
                                  shown_unit_position(models, world_record, photo_slot.unit_index)
                              )
                          )
                        : project_match_point(painted, photo_slot.unit->position);
                const int column = at.x;
                const int row = at.y + photo_bars.below_unit;
                if (const auto& world = match_->state();
                    !dots && oa::ui::hud::draws_health_bar(world, photo_slot.record)) {
                    const auto* definition = oa::world_unit_def_of(&world, &photo_slot.record);
                    oa::ui::hud::HealthBar bar{};
                    if (definition != nullptr && oa::ui::hud::unit_health_bar(
                                                     world.game,
                                                     photo_slot.record,
                                                     *definition,
                                                     column,
                                                     row,
                                                     bar,
                                                     photo_bars,
                                                     ui_rules().health_bar_colours.enabled
                                                 )) {
                        const auto fill = [this](const oa::Rect32& rect, uint8_t color) {
                            fill_hud_rect(
                                rect.x1,
                                rect.y1,
                                rect.x2 - rect.x1 + 1,
                                rect.y2 - rect.y1 + 1,
                                color
                            );
                        };
                        fill(bar.trough, bar.trough_color);
                        fill(bar.fill, bar.fill_color);
                        drawn_health_bars_.push_back(bar);
                        notch_health_bar(bar);
                    }
                }
                if (!dots && photo_slot.record.owner_index < OA_PLAYER_COUNT) {
                    const bool marked = (photo_slot.record.flags & OA_UNIT_FLAG_SELECTED) != 0 ||
                                        photo_slot.record.id == hovered_match_unit_ ||
                                        photo_slot.record.id == match_->state().game.cursor_unit_id;
                    if (marked)
                        stamp_shape_marker(
                            at.x - 29,
                            at.y - 19,
                            static_cast<int>(photo_slot.record.owner_index),
                            oa::ui::hud::player_dot_color(
                                match_->state(), photo_slot.record.owner_index
                            )
                        );
                }
            }
        }
        // A turned director frame is the rotated view's picture, drawn here
        // as the frame with the interface draws it below; one the card
        // cannot draw ends the frame, as there.
        mark(Stage::match_live);
        const bool drawn = !live_world || render_live_match_surface();
        mark(Stage::match_after);
        overlay_target_ = nullptr;
        hud_source_space_ = false;
        paint_origin_ = {};
        work_frame.finish(drawn);
        return drawn;
    }
    // The HUD overlay: resource bars, bottom panel, then radar at
    // Game.radar_offset_x and radar_offset_y, then the GUI's child gadgets last.
    paint_on(PaintLayer::hud);
    blit_match_minimap();
    draw_shared_camera_rectangles();
    // Nothing selected leaves the side's idle page in the well: its panel
    // art is the emblem under the minimap, already on the HUD.
    paint_on(PaintLayer::battlefield);
    // The bars shrink as the view zooms out, and keep the game's size at
    // zoom 1 and in.
    const auto bar_size = oa::ui::hud::health_bar_size(match_zoom());
    // The digits lie over every unit's bar and over each other's boxes.
    std::optional<BackedText> unit_digits(std::in_place, *this);
    // Dots carry no health bar, squad digit or marker, so a frame of dots has
    // no unit overlay to place but the counts of self-destructing units.
    bool skip_dots = drawing.skipped_dot_overlays;
    if (skip_dots)
        for (uint8_t owner = 0; owner < OA_PLAYER_COUNT; ++owner) {
            const auto& player = world_record.game.players[owner];
            if (player.in_use != 0 && player.status == OA_PLAYER_STATUS_MIRRORED) {
                // A mirrored pose records the playout moment even where
                // nothing paints; keep that observation in its old order.
                skip_dots = false;
                break;
            }
        }
    auto* overlay_check = options_.check_render_tiers && classic_overlay_observations.watching
                              ? &classic_overlay_observations
                              : nullptr;
    if (overlay_check != nullptr && overlay_check->reference)
        skip_dots = false;
    for (const auto& slot : match_->world().slots) {
        if (live_renderer_active())
            break;
        if (slot.unit_index == 0 || slot.unit == nullptr || slot.record.type_index == 0 ||
            slot.unit->type == nullptr)
            continue;
        try {
            if (slot.owner_index != match_view_player() &&
                !match_->unit_shown(static_cast<uint8_t>(match_view_player()), slot.unit_index))
                continue;
        } catch (const std::exception&) {
            continue;
        }
        if (overlay_check != nullptr)
            ++overlay_check->eligible;
        const uint16_t count = self_destruct_count(slot.unit_index);
        if (skip_dots && count == 0) {
            // The visibility queries above are kept, including their fault
            // behavior; only the projection is left out.
            if (overlay_check != nullptr)
                ++overlay_check->skipped;
            continue;
        }
        if (overlay_check != nullptr)
            ++overlay_check->projected;
        // The bars and digits stay with the unit where it shows.
        const bool shown_elsewhere =
            between_ticks ||
            mirrored_pose(models, world_record, slot.unit_index, moment).has_value();
        const auto screen = shown_elsewhere
                                ? project_match_point(
                                      painted,
                                      oa::sim::match_runtime::fixed_words(
                                          shown_unit_position(models, world_record, slot.unit_index)
                                      )
                                  )
                                : project_match_point(painted, slot.unit->position);
        const int bar_x = screen.x;
        const int bar_y = screen.y + bar_size.below_unit;
        // Dots carry no health bar or squad digit, which would hide the
        // dots around them.
        if (const auto& world = match_->state();
            !dots && oa::ui::hud::draws_health_bar(world, slot.record)) {
            const auto* def = oa::world_unit_def_of(&world, &slot.record);
            oa::ui::hud::HealthBar bar{};
            if (def != nullptr && oa::ui::hud::unit_health_bar(
                                      world.game,
                                      slot.record,
                                      *def,
                                      bar_x,
                                      bar_y,
                                      bar,
                                      bar_size,
                                      ui_rules().health_bar_colours.enabled
                                  )) {
                const auto fill = [this](const oa::Rect32& rect, uint8_t color) {
                    fill_hud_rect(
                        rect.x1, rect.y1, rect.x2 - rect.x1 + 1, rect.y2 - rect.y1 + 1, color
                    );
                };
                fill(bar.trough, bar.trough_color);
                fill(bar.fill, bar.fill_color);
                drawn_health_bars_.push_back(bar);
                notch_health_bar(bar);
            }
        }
        if (!dots && slot.record.owner_index < OA_PLAYER_COUNT) {
            const bool marked = (slot.record.flags & OA_UNIT_FLAG_SELECTED) != 0 ||
                                slot.record.id == hovered_match_unit_ ||
                                slot.record.id == match_->state().game.cursor_unit_id;
            if (marked)
                stamp_shape_marker(
                    screen.x - 29,
                    screen.y - 19,
                    static_cast<int>(slot.record.owner_index),
                    oa::ui::hud::player_dot_color(match_->state(), slot.record.owner_index)
                );
        }
        // The squad digit of the viewpoint player's own unit in a squad,
        // two rows below its bar, and the figures over the bar. The digits
        // keep the game font's size at most, so that they stay clear of the
        // bar. A unit counting down to destroy itself carries no number in
        // 3.1c: its owner hears the count (ui.self-destruct-countdown).
        const PanelText unit_labels(*this);
        const int raised = dots ? 0 : draw_unit_counters(slot.record, bar_x, bar_y);
        const int lowered = dots ? 0 : draw_reload_bar(slot.record, bar_x, bar_y, bar_size);
        if (!dots && oa::ui::hud::draws_squad_digit(match_->state(), slot.record))
            draw_match_label(
                bar_x - 4,
                bar_y + bar_size.half_height + 2 + lowered,
                std::string(1, oa::ui::hud::squad_digit(slot.record)),
                squad_digit_colour()
            );
        if (count != 0) {
            if (overlay_check != nullptr)
                ++overlay_check->countdowns;
            draw_self_destruct_count(count, bar_x, bar_y, raised);
        }
    }
    unit_digits.reset();
    // The rotated view replaces the battlefield's picture, so it is drawn
    // before what lies over the battlefield: the megamap, the markers and
    // the commander placement. A rotated frame the card cannot draw ends the
    // frame here, before anything is drawn over the battlefield it left out.
    mark(Stage::match_live);
    const bool live_drawn = render_live_match_surface();
    mark(Stage::match_after);
    if (!live_drawn) {
        overlay_target_ = nullptr;
        hud_source_space_ = false;
        paint_origin_ = {};
        work_frame.finish(false);
        return false;
    }
    // ui.megamap draws over the battlefield in its place; where it covers
    // the canvas whole, the card draws none of the battlefield under it.
    if (draw_megamap() && card_world && !directed)
        note_full_world_covered();
    paint_on(PaintLayer::hud);
    {
        // The bars' text keeps to the game fonts' size at most; the chat
        // line follows the text size.
        const PanelText panel(*this);
        {
            // The bars' lines lie over every box laid among them: the
            // unit's status over the rate figures beside it, the figures
            // and the clock line over each other.
            const BackedText bars(*this);
            // The unit panel shows the unit under the cursor alone, never
            // the selection.
            draw_unit_panel();
            draw_resource_readout();
            draw_clock_line(PaintLayer::hud);
            draw_build_captions();
        }
        draw_key_badges();
        call_hook_or_report<&Extension::draw_match_hud>(extension_, hook_error_report(), *this);
    }
    darken_panel_under_chat_line();
    draw_chat_entry();
    paint_on(PaintLayer::battlefield);
    // The markers' map points are placed as the classic view draws them, so
    // the rotated view leaves them out rather than drawing them elsewhere.
    // Each overlay's lines lie over every box laid among them (BackedText).
    if (!live_renderer_active()) {
        const BackedText markers(*this);
        draw_whiteboard(painted);
    }
    draw_middle_pan_marks();
    {
        const BackedText prompt(*this);
        draw_commander_placement();
    }
    {
        const BackedText board(*this);
        draw_match_kill_board();
    }
    // Then the status strip over the bottom of the battlefield. The panels'
    // text keeps to the game fonts' size at most (PanelText).
    {
        const PanelText panel(*this);
        const BackedText strip(*this);
        draw_status_panel();
    }
    {
        const BackedText rows(*this);
        draw_resource_panel_overlay();
    }
    // The clock line, the game clock and the message log share the
    // battlefield's top left: their lines lie over each other's boxes and
    // the log's backdrops alike.
    {
        const BackedText lines(*this);
        draw_clock_line(PaintLayer::battlefield);
        draw_console_clock();
        draw_match_message_log();
    }
    {
        const BackedText debug_line(*this);
        draw_debug_status_line();
    }
    {
        const BackedText stats(*this);
        draw_frame_stats();
    }
    draw_key_latch_chips();
    {
        const BackedText texts(*this);
        draw_build_card();
    }
    draw_hold_ring();
    draw_extension_overlay();
    // The hourglass, and the outcome or the paused title (a menu's hold or
    // the pause bit), under every panel.
    draw_waiting_hourglass();
    draw_end_title();
    draw_chat_panel_over_battlefield();
    draw_risen_chat_line();
    draw_unit_info_panel();
    draw_profile_bars();
    // The menus over the battlefield.
    draw_end_overlay();
    outcome_frame_drawn_ = match_finished_;
    overlay_target_ = nullptr;
    hud_source_space_ = false;
    paint_origin_ = {};
    // Director mode composes its own frame (draw_director_frame).
    if (!match_use_layers_ && !directed)
        compose_match_frame(surface_);
    work_frame.finish(true);
    return true;
}

void Runtime::compose_shown_match(renderer::Surface& frame) {
    // A turned frame the card kept: its picture read back with what was
    // painted over it added on the processor, as the processor's frame
    // would have held it.
    if (turned_overlay_painted()) {
        renderer::Surface world;
        if (turned_picture(world)) {
            std::swap(match_world_cpu_, world);
            compose_match_layers(frame);
            std::swap(match_world_cpu_, world);
            return;
        }
    }
    // The card drew the battlefield, or magnified the processor's scene,
    // into a picture the world layer does not hold: that picture is read
    // back. Any other frame presented the world layer as it stands, the
    // area pass's picture below zoom 1 among them.
    const bool card_world = full_frame_drawn();
    const bool magnified = !card_world && !full_presentation() && !live_renderer_active() &&
                           accelerated_presentation() &&
                           accelerated_.frame.method == SceneMethod::magnify &&
                           accelerated_.magnified;
    if (!card_world && !magnified) {
        compose_match_layers(frame);
        return;
    }
    renderer::Surface presented;
    if (!read_presented_world(presented)) {
        ensure_screen_world();
        compose_match_layers(frame);
        return;
    }

    // The world layer stays the frame's own: the picture stands in for it
    // while the canvas is composed.
    struct WorldBack {
        renderer::Surface& world;
        renderer::Surface& kept;

        WorldBack(renderer::Surface& layer, renderer::Surface& picture)
            : world(layer), kept(picture) {
            std::swap(world, kept);
        }

        WorldBack(const WorldBack&) = delete;
        WorldBack& operator=(const WorldBack&) = delete;

        ~WorldBack() { std::swap(world, kept); }
    } world_back{match_world_cpu_, presented};

    compose_match_layers(frame);
}

bool Runtime::read_presented_world(renderer::Surface& world) {
    if (sdl_.renderer == nullptr || screen_ != Screen::match || !match_ || !match_use_layers_ ||
        match_world_cpu_.rgb.empty() || (render_run_ && render_run_->device_lost))
        return false;
    // Photo mode's battlefield has no HUD layer. Full classic can still be
    // read back while the picture is held; every other empty HUD cannot.
    if (match_hud_cpu_.rgb.empty() && !(photo_mode() && full_frame_drawn()))
        return false;
    const uint32_t bf_w = match_world_cpu_.width;
    const uint32_t bf_h = match_world_cpu_.height;
    if (bf_w == 0 || bf_h == 0)
        return false;

    // The frame drawn again as its tier presents it, from the layers and the
    // card's state the last frame left, into the window's frame, which the
    // next frame clears; finish_match_layers neither draws over it nor
    // presents it.
    struct ReadingBack {
        bool& flag;

        explicit ReadingBack(bool& reading) : flag(reading) { flag = true; }

        ReadingBack(const ReadingBack&) = delete;
        ReadingBack& operator=(const ReadingBack&) = delete;

        ~ReadingBack() { flag = false; }
    } reading_back{accelerated_.reading_back};

    try {
        if (full_frame_drawn()) {
            if (!full_presentation() || !present_full_match_layers(false))
                return false;
        } else {
            present_accelerated_match_layers(false);
            if (!accelerated_.magnified)
                return false;
        }
    } catch (const AccelerationError&) {
        // The next frame meets the failure again and handles it.
        return false;
    } catch (const PresentError&) {
        return false;
    }

    // The battlefield's place in the window's own pixels, through the
    // logical presentation and the scale the match is drawn with.
    SDL_Renderer* drawn_on = sdl_.renderer;
    int logical_width = 0;
    int logical_height = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    SDL_FRect shown{};
    float scale_x = 1.0F;
    float scale_y = 1.0F;
    if (!SDL_GetRenderLogicalPresentation(drawn_on, &logical_width, &logical_height, &mode) ||
        !SDL_GetRenderLogicalPresentationRect(drawn_on, &shown) ||
        !SDL_GetRenderScale(drawn_on, &scale_x, &scale_y))
        return false;
    if (mode != SDL_LOGICAL_PRESENTATION_DISABLED && logical_width > 0 && logical_height > 0) {
        scale_x *= shown.w / static_cast<float>(logical_width);
        scale_y *= shown.h / static_cast<float>(logical_height);
    } else {
        shown.x = 0.0F;
        shown.y = 0.0F;
    }
    const SDL_Rect area{
        static_cast<int>(std::lround(shown.x + static_cast<float>(match_layout_.left) * scale_x)),
        static_cast<int>(std::lround(shown.y + static_cast<float>(match_layout_.top) * scale_y)),
        std::max(1, static_cast<int>(std::lround(static_cast<float>(bf_w) * scale_x))),
        std::max(1, static_cast<int>(std::lround(static_cast<float>(bf_h) * scale_y)))
    };
    using SurfaceOwner = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
    SurfaceOwner rgb(nullptr, SDL_DestroySurface);
    {
        const RenderState state(drawn_on);
        state.use_window_pixels();
        const SurfaceOwner read(SDL_RenderReadPixels(drawn_on, &area), SDL_DestroySurface);
        oa::base::card_copies::taken(static_cast<std::size_t>(area.w) * area.h * 4);
        rgb.reset(read ? SDL_ConvertSurface(read.get(), SDL_PIXELFORMAT_RGB24) : nullptr);
    }
    if (!rgb || rgb->w <= 0 || rgb->h <= 0)
        return false;

    // Each layout pixel the mean of the window pixels it covers, which at
    // the layout's own scale is the one pixel under it.
    const auto read_w = static_cast<uint32_t>(rgb->w);
    const auto read_h = static_cast<uint32_t>(rgb->h);
    const auto* pixels = static_cast<const uint8_t*>(rgb->pixels);
    const auto pitch = static_cast<std::size_t>(rgb->pitch);
    renderer::Surface picture{bf_w, bf_h, std::vector<uint8_t>(std::size_t{bf_w} * bf_h * 3U)};
    for (uint32_t y = 0; y < bf_h; ++y) {
        const uint32_t top = static_cast<uint32_t>(uint64_t{y} * read_h / bf_h);
        const uint32_t bottom =
            std::max(top + 1U, static_cast<uint32_t>(uint64_t{y + 1U} * read_h / bf_h));
        for (uint32_t x = 0; x < bf_w; ++x) {
            const uint32_t left = static_cast<uint32_t>(uint64_t{x} * read_w / bf_w);
            const uint32_t right =
                std::max(left + 1U, static_cast<uint32_t>(uint64_t{x + 1U} * read_w / bf_w));
            std::array<uint32_t, 3> sum{};
            for (uint32_t row = top; row < bottom; ++row)
                for (uint32_t column = left; column < right; ++column) {
                    const uint8_t* source = pixels + row * pitch + std::size_t{column} * 3U;
                    for (std::size_t channel = 0; channel < 3; ++channel)
                        sum[channel] += source[channel];
                }
            const uint32_t count = (bottom - top) * (right - left);
            uint8_t* target = picture.rgb.data() + (std::size_t{y} * bf_w + x) * 3U;
            for (std::size_t channel = 0; channel < 3; ++channel)
                target[channel] = static_cast<uint8_t>((sum[channel] + count / 2U) / count);
        }
    }

    // The card drew at the display gamma, which the panel's presentation
    // applies again: each level goes back to the level the gamma takes
    // nearest to it.
    if (!gamma_identity_) {
        std::array<uint8_t, 256> undone{};
        for (int shown_level = 0; shown_level < 256; ++shown_level) {
            int nearest = 0;
            int nearest_distance = std::numeric_limits<int>::max();
            for (int level = 0; level < 256; ++level) {
                const int distance = std::abs(int{gamma_table_[level]} - shown_level);
                if (distance < nearest_distance) {
                    nearest = level;
                    nearest_distance = distance;
                }
            }
            undone[shown_level] = static_cast<uint8_t>(nearest);
        }
        for (uint8_t& channel : picture.rgb)
            channel = undone[channel];
    }
    world = std::move(picture);
    return true;
}

} // namespace oa::app

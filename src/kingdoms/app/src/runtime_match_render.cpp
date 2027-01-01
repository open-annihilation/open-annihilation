// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drawing the battle's world: models, shots, features and animation frames
// through the match's display.

#include "match_setup.hpp"

#include "match_radar.hpp"

#include "oa/base/rand15.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/core/packed_models.hpp"
#include "oa/kingdoms/present/core/picture_animation.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/picture_tiles.hpp"
#include "oa/kingdoms/present/core/polygon.hpp"
#include "oa/kingdoms/present/core/renderer_resources.hpp"
#include "oa/kingdoms/present/effects/airborne_particles.hpp"
#include "oa/kingdoms/present/effects/flames_and_spray.hpp"
#include "oa/kingdoms/present/effects/match_emitters.hpp"
#include "oa/kingdoms/present/effects/model_emitters.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"
#include "oa/kingdoms/present/model/feature.hpp"
#include "oa/kingdoms/present/model/indexed_layers.hpp"
#include "oa/kingdoms/present/model/layers.hpp"
#include "oa/kingdoms/present/model/model_cache.hpp"
#include "oa/kingdoms/present/model/object_pictures.hpp"
#include "oa/kingdoms/present/model/overlay.hpp"
#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/kingdoms/present/model/shot.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/kingdoms/present/scene/model_archive.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/shape_marks.hpp"
#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/kingdoms/sim/health/experience.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/scene/picture_use.hpp"
#include "oa/sim/sprite_animation.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

namespace {

/// The colour of a unit's owner as the radar shows it.
/// @param state the match
/// @param unit the unit
/// @return 0xRRGGBB
uint32_t sparkle_colour(Setup& state, const KingdomsUnit& unit) {
    constexpr uint32_t rgb = 0xffffff;
    const auto& player = state.game.players[unit.seat_byte];
    const auto colours = player_mark_colours(state);
    const std::size_t number = player_info(&state, player.player_info)->colour;
    return colours[std::min(number, colours.size() - 1)] & rgb;
}

/// Answers the sparkles' picture lookup with the copy in `sparkle_colour`,
/// which it makes and gives the renderer the first time.
/// @param owner the match
/// @param slot the sequence
/// @return the copy
const formats::gaf::Sequence& tinted_sparkle(void* owner, oa_ref32 slot) {
    auto& state = match(owner);
    const auto [entry, fresh] =
        state.tinted_sparkles.try_emplace(std::pair{slot, state.sparkle_colour});
    if (fresh) {
        const auto* sequence = state.animations.sequence(slot);
        if (sequence == nullptr)
            records::not_implemented("building sparkle sequence");
        entry->second = effects::tinted_sequence(*sequence, state.sparkle_colour);
        const auto& frames = entry->second.frames;
        if (!frames.empty() && frames.front().pixel_format != formats::gaf::PixelFormat::index8)
            state.software->upload_animation(
                entry->second, frames.front().pixel_format == formats::gaf::PixelFormat::argb4444
            );
    }
    return entry->second;
}

/// Readies a model the first time a frame names it. It stays so for the match.
void ready_mesh(Setup& state, present::model::LoadedGeometry& geometry) {
    if (geometry.mesh.model.model)
        return;
    present::model::load_source_model(*state.catalogue.files, geometry);
    present::model::prepare_mesh_model(state.geometry, geometry.root);
}

/// Returns the model an installed graphics pack gives in place of a unit's
/// own, readied for the frame, or null to draw the game's own: what the
/// match's replacements find for the model's archive name
/// (oa::present::model_binding::Replacements::find).
/// @param[in,out] active the match, which keeps the models found
/// @param[in,out] geometry the unit's own model
/// @param type the unit's type, which names the model; not read for a feature
/// @param feature the model is a map feature's, named as the cache holds it
/// @param colour_set the set of colours the unit's pictures take
present::model::DrawnGeometry* replacement_model(
    Setup& active,
    present::model::LoadedGeometry& geometry,
    const KingdomsUnitDef& type,
    bool feature,
    uint8_t colour_set
) {
    const auto* lookup = oa::present::gpu_world::bound_model_replacements();
    if (lookup == nullptr || lookup->model_count() == 0)
        return nullptr;
    ready_mesh(active, geometry);
    auto& archive = active.model_archives[geometry.root];
    if (archive.empty()) {
        std::string_view object_name;
        std::string_view unit_name;
        if (feature) {
            for (const auto& [name, root] : active.geometry.names)
                if (root == geometry.root)
                    object_name = name;
        } else {
            object_name = active.types.units.at(type.id).assets.object_name;
            unit_name = {type.unitname, strnlen(type.unitname, sizeof(type.unitname))};
        }
        archive = present::scene::unit_model_archive_name(object_name, unit_name);
    }
    const auto found =
        active.replacements.find(lookup, archive, *geometry.source.model, active.profile.rules);
    if (!found)
        return nullptr;
    return &present::model::prepare_mesh_model(
        active.geometry, geometry.root, found, colour_set, active.replacements
    );
}

/// Draw operations for a unit and its attached pictures. A second presentation
/// consumes the captured commands without touching these simulation owners.
struct MatchPainter : present::model::IndexedLayers {
    Setup& active;
    present::scene::MeshRequest request{};
    /// The model's place among the frame's meshes, from 1; 0 until it is recorded.
    uint32_t recorded{};
    /// That place, once its shadow holds it.
    std::optional<uint32_t> reserved{};
    uint8_t build_colours{}; ///< the colour set of the glow over its construction
    /// The model an installed graphics pack gives the unit, and the unit's
    /// own model whose pose it takes; null for the game's own.
    present::model::DrawnGeometry* drawn{};
    MatchModel* live{};
    /// The side's colours, and those of the glow over a construction; null
    /// for a map feature's.
    const MatchPalette* colours{};
    const MatchPalette* building{};
    bool doubled{};    ///< the cached pieces are drawn at twice the size and halved
    bool mesh_alone{}; ///< the card draws the body from its mesh, so no picture of it is made

    /// Tells whether a layer is one of the body's two whose picture nothing shows.
    bool unmade(const KingdomsModelLayer& layer) const {
        return mesh_alone && (&layer == &scene.layers.object.first_surface ||
                              &layer == &scene.layers.object.second_surface);
    }

    /// Refreshes one body layer through the steps below.
    void layer(bool cached, int32_t detail) {
        present::model::ui_hud_draw_overlay_layer(*this, scene.layers, cached, detail);
    }

    /// The body's steps over the picture it was painted into, left out where
    /// none was.
    void copy_depth() const {
        if (!mesh_alone)
            IndexedLayers::copy_depth();
    }

    void mask(const KingdomsModelLayer& target, uint8_t value) const {
        if (!unmade(target))
            IndexedLayers::mask(target, value);
    }

    void tint(const KingdomsModelLayer& target, uint8_t threshold) const {
        if (!unmade(target))
            IndexedLayers::tint(target, threshold);
    }

    void erase(const KingdomsModelLayer& target, uint8_t threshold) const {
        if (!unmade(target))
            IndexedLayers::erase(target, threshold);
    }

    [[nodiscard]] bool pack(const KingdomsModelLayer& target) const {
        return !unmade(target) && IndexedLayers::pack(target);
    }

    /// Returns what the frame's draws need of a unit a pack gives the model
    /// of, noted the first time one of its layers is reached.
    /// @param place the unit's place among the frame's meshes
    PackDraw& noted(uint32_t place) {
        auto& draws = active.pack_draws;
        if (draws.empty() || draws.back().mesh != place) {
            const auto found = std::ranges::find(draws, place, &PackDraw::mesh);
            if (found != draws.end())
                return *found;
            auto& note = draws.emplace_back();
            note.mesh = place;
            note.kept = &pack_picture(active, *live);
            note.colours = colours;
            note.building = building;
            note.doubled = doubled;
            note.filter = scene.filter;
        }
        return draws.back();
    }

    /// Reads how the display mixes the rectangle the walk is about to lay.
    PackMix mix() const {
        const auto& record = active.software->record;
        return {
            record.blend_enabled,
            record.weighted_blend,
            record.key_enabled,
            record.index_key,
            record.sample_key
        };
    }

    /// Numbers the pose just recorded: a pack's model is posed again each
    /// frame, and its number changes only when a piece has moved or shows
    /// otherwise.
    /// @param first the first of the pieces the pose added to the frame
    uint64_t pose_revision(std::size_t first) {
        constexpr uint64_t prime = 0x100000001b3;
        uint64_t folded = 0xcbf29ce484222325;
        const auto fold = [&](uint64_t word) { folded = (folded ^ word) * prime; };
        const auto& world = active.software->world;
        for (const auto& piece : std::span(world.mesh_pieces).subspan(first)) {
            fold(piece.object);
            fold(piece.flags);
            for (const auto& point : piece.points) {
                fold(static_cast<uint32_t>(point.x));
                fold(static_cast<uint32_t>(point.y));
                fold(static_cast<uint32_t>(point.z));
            }
        }
        auto& kept = pack_picture(active, *live);
        if (kept.pose != folded || kept.pose_revision == 0) {
            kept.pose = folded;
            kept.pose_revision = world.revision;
        }
        return kept.pose_revision;
    }

    /// Tells whether this frame's picture is made by the turned view.
    bool turned() const { return active.camera && active.camera->turned_camera() != nullptr; }

    /// Makes the colours of the glow over units under construction for this
    /// tick, which the turned view repeats over their faces.
    void ready_glow_pattern() const {
        // The wave table's 256 places are read at half a step across the
        // picture, and at a whole one down it.
        constexpr uint16_t across = 512;
        constexpr uint16_t down = 256;
        auto& world = active.software->world;
        if (world.glow_tick == scene.tick)
            return;
        auto& pattern = world.glow_pattern;
        pattern.width = across;
        pattern.height = down;
        pattern.transparency_index = present::model::model_image_key;
        // Any index but the key takes the glow's colours.
        pattern.pixels.assign(
            std::size_t{across} * down, static_cast<uint8_t>(~pattern.transparency_index)
        );
        colour_glow(pattern.pixels, across, down, pattern.transparency_index);
        world.glow_tick = scene.tick;
    }

    /// Gives the pixels of a shape the colours the game gives its own model's.
    /// @param[in,out] pixels the shape, a row after another
    /// @param width pixels across
    /// @param height and down
    /// @param key the index outside the shape
    void
    colour_glow(std::vector<uint8_t>& pixels, int32_t width, int32_t height, uint8_t key) const {
        present::core::Picture image{};
        image.width = static_cast<uint16_t>(width);
        image.height = static_cast<uint16_t>(height);
        image.key = key;
        image.data = 1;
        present::core::PictureAccess access{};
        access.context = pixels.data();
        access.resolve = [](void* bytes, oa_ref32) { return static_cast<uint8_t*>(bytes); };
        present::model::render_build_shimmer(cache.record, &image, scene.tick, access);
    }

    /// Records the model's pose at this place among the draws, once.
    void record() {
        auto& display = *active.software;
        if (recorded || !display.recording)
            return;
        auto& world = display.world;
        const auto first = world.mesh_pieces.size();
        ready_mesh(active, pose.geometry);
        if (drawn)
            present::model::pose_mesh(
                *live->state,
                *drawn,
                request.colour_set,
                live->drawn,
                world.mesh_pieces,
                world.points.emplace_back()
            );
        else
            present::model::pose_mesh(
                pose.state, pose.geometry, world.mesh_pieces, world.points.emplace_back()
            );
        const auto& object = scene.layers.object;
        request.shows_cached =
            scene.layers.unit.build_remaining < 0.5f && object.first_surface.picture;
        request.shows_moving = object.second_surface.picture != 0;
        request.glows = scene.layers.unit.build_remaining != 0 && turned();
        if (drawn)
            request.pose_revision = pose_revision(first);
        recorded = present::scene::record_mesh(world, request, first, reserved) + 1;
    }

    /// Finds a finished layer's indices for the frame's record.
    /// @param layer a layer with a picture
    /// @param[out] unpacked holds them where the layer keeps packed rows
    present::scene::LayerPicture
    layer_picture(const KingdomsModelLayer& layer, std::vector<uint8_t>& unpacked) const {
        constexpr uint32_t index_runs = 7;
        const auto image = picture(layer);
        const auto size = size_t(image.width) * image.height;
        std::span<const uint8_t> pixels{pose.pixels.pixels(image), size};
        if (active.software->texture(layer.resource).format == index_runs) {
            unpacked.resize(size);
            present::model::render_unpack_model_picture(pixels, image.key, image.width, unpacked);
            pixels = unpacked;
        }
        // A layer drawn a tile at a time keeps its own size.
        const bool tiled = layer.uploaded_width < layer.picture_width ||
                           layer.uploaded_height < layer.picture_height;
        return {
            pixels,
            image.width,
            layer.width,
            layer.height,
            image.origin_x,
            image.origin_y,
            image.key,
            tiled ? 1 : std::max<int32_t>(layer.detail_divisor, 1)
        };
    }

    /// What the model an installed graphics pack gives the unit covers, as a
    /// layer's picture: 1 where it falls, over a key of 0. Empty where it
    /// covers nothing.
    /// @param shadow its shadow on the ground, not its body
    present::scene::LayerPicture cover_picture(bool shadow) const {
        const auto& cover =
            present::model::cover_drawn_model(*live->state, *drawn, live->drawn, shadow);
        return {
            cover.pixels,
            cover.width,
            cover.width,
            cover.height,
            cover.origin_x,
            cover.origin_y,
            0,
            1
        };
    }

    /// Records the mesh just before the first rectangle of its body, its
    /// shadow and its glow each before their own, and names it on the
    /// rectangles of its body. A model from a graphics pack casts its own
    /// shadow and glows over its own shape, not the shapes of the game's
    /// model, which those layers hold.
    void quad(KingdomsModelLayer& layer, present::core::PicturePoint at, uint8_t alpha) {
        auto& display = *active.software;
        const auto& unit = scene.layers.unit;
        std::vector<uint8_t> unpacked;
        const oa::formats::gaf::RenderedFrame* glowing = nullptr;
        if (&layer != &scene.layers.object.shadow) {
            record();
            if (display.recording && &layer == &scene.layers.object.build_shimmer) {
                auto glow = drawn ? cover_picture(false) : layer_picture(layer, unpacked);
                if (drawn) {
                    unpacked.assign(glow.pixels.begin(), glow.pixels.end());
                    colour_glow(unpacked, glow.width, glow.height, glow.key);
                    glow.pixels = unpacked;
                }
                if (!glow.pixels.empty()) {
                    if (request.glows)
                        ready_glow_pattern();
                    present::scene::record_shimmer(
                        display.world,
                        glow,
                        at,
                        {unit.pos_x, unit.pos_y, unit.pos_z},
                        alpha,
                        build_colours,
                        request.glows ? std::optional(recorded - 1) : std::nullopt
                    );
                    glowing = &display.world.pictures.back();
                }
            }
        } else if (display.recording) {
            const bool fades =
                (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0 && unit.build_remaining != 0;
            const auto shape = drawn ? cover_picture(true) : layer_picture(layer, unpacked);
            if (!shape.pixels.empty()) {
                reserved = present::scene::record_shadow(
                    display.world,
                    shape,
                    std::max<int32_t>(scene.layers.sea, height(unit)),
                    fades ? std::optional(alpha) : std::nullopt
                );
                // The frame's draws reach the shadow before the mesh is recorded.
                if (drawn)
                    display.world.meshes[*reserved].model = request.model;
            }
        }
        if (drawn) {
            // A pack's model has no rectangle of the game's: the frame's
            // draws lay its shadow, its body and its glow where the mesh and
            // its shadow stand among them (draw_pack_model, draw_pack_shadow).
            if (!display.recording)
                return;
            const auto& object = scene.layers.object;
            if (&layer == &object.shadow) {
                if (!reserved)
                    return;
                auto& note = noted(*reserved);
                note.shows_shadow = true;
                note.shadow_at = at;
                note.shadow_opacity = alpha;
                note.shadow = mix();
                return;
            }
            auto& note = noted(recorded - 1);
            if (&layer == &object.build_shimmer) {
                // A unit less than half built shows its glow alone.
                note.at = at;
                note.glow_picture = glowing;
                note.glow_opacity = alpha;
                note.glow = mix();
                return;
            }
            if (note.shows_body)
                return;
            note.shows_body = true;
            note.at = at;
            note.opacity = alpha;
            note.body = mix();
            note.detail = std::max<uint8_t>(layer.detail_divisor, 1);
            const int32_t height = unit.pos_y >> 16;
            if (height < scene.layers.sea) {
                note.tints = true;
                note.cut = static_cast<uint8_t>(present::model::water_line(scene.layers));
            } else if (scene.layers.traits & OA_KINGDOMS_TRAIT_DIGGER) {
                constexpr uint8_t digger_ground = 125;
                note.erases = true;
                note.cut = digger_ground;
            }
            return;
        }
        const auto& object = scene.layers.object;
        if (unmade(layer))
            return;
        const auto first = display.world.layers.size();
        IndexedLayers::quad(layer, at, alpha);
        if (!display.deferred() ||
            (&layer != &object.first_surface && &layer != &object.second_surface))
            return;
        for (auto& rectangle : std::span(display.world.layers).subspan(first))
            rectangle.mesh = recorded;
    }

    /// Rolls the redraw decision on the picture's own stream. How many models
    /// a frame draws follows the view and the frame rate, so these rolls leave
    /// the tick's stream where the simulation put it.
    int32_t random() const { return oa::base::rand15::rand15_step(&active.picture_seed); }

    /// Samples ground at the unit, independent of its current flight height.
    int32_t height(const KingdomsUnit& unit) const {
        return sim::map::map_ground_height(
            active.game, active.plots, {unit.pos_x, unit.pos_y, unit.pos_z}
        );
    }

    /// Draws a completed passenger before its carrier and a building passenger after.
    void carried(oa_ref32 link, bool unfinished) const {
        auto& host = active.scene;
        const auto& unit = host.unit(host.context, link);
        if (!(unit.flags & present::model::hidden_attachment) &&
            (unit.build_remaining != 0) == unfinished)
            present::model::render_draw_side_model(
                host, host.model(host.context, unit.script_machine).state
            );
    }

    /// Selects the front or back half of the construction particle list.
    void energy(oa_ref32 link, bool front) const {
        const auto paint =
            front ? effects::render_draw_energy_in_front : effects::render_draw_energy_behind;
        const auto& emitter = active.build_slots.at(link - 1).emitter;
        if (!active.view_hacks.team_coloured_nanolathe.enabled) {
            paint(emitter, active.energy, active.game, draw);
            return;
        }
        auto store = active.energy;
        active.sparkle_colour = sparkle_colour(active, store.units.at(emitter.owner));
        store.pictures.sequence = tinted_sparkle;
        paint(emitter, store, active.game, draw);
    }

    /// Draws an attached picture through the same animation store as world effects.
    void animation(
        const KingdomsFeatureCursor& cursor,
        present::core::PicturePoint at,
        uint8_t shadow = 0,
        int32_t fade = 0,
        uint32_t opacity = 0
    ) const {
        auto& pictures = active.world_effects.pictures;
        const auto* frame = present::core::render_frame_pointer(
            cursor, active.animations.sequence(cursor.sequence)
        );
        // It lies on the ground under the unit.
        const auto& unit = scene.layers.unit;
        constexpr int fixed_shift = 16;
        const auto ground = static_cast<uint32_t>(sim::map::map_ground_height(
            active.game, active.env.plots, {unit.pos_x, unit.pos_y, unit.pos_z}
        ));
        pictures.place(
            pictures.context,
            present::view::unproject_point(
                at,
                static_cast<int32_t>(ground << fixed_shift),
                active.game.view_x,
                active.game.view_y
            )
        );
        pictures.draw(pictures.context, frame, at.x, at.y, shadow, fade, opacity);
    }

    /// Advances a moving unit's alternate shadow unless the game is paused.
    void alternate(present::core::PicturePoint at) const {
        const auto& unit = scene.layers.unit;
        auto& cursor = pose.state.object.alternate_shadow;
        if (unit.motion && !(active.game.pause_bit & 1)) {
            const auto& motion = active.motions.at(unit.motion - 1);
            if ((motion.speed >> 16) || motion.turn)
                (void)present::core::render_step_frame(
                    cursor, active.animations.sequence(cursor.sequence)
                );
        }
        if (unit.build_remaining < 0.5f) {
            const bool fade = unit.build_remaining > 0;
            auto& sprites = active.software->world.sprites;
            const std::size_t first = sprites.size();
            state(active.software->holder.backend, 8);
            animation(
                cursor,
                at,
                !fade,
                fade,
                fade ? present::model::overlay::alpha((0.5 - unit.build_remaining) * 255) : 255
            );
            for (std::size_t index = first; index < sprites.size(); ++index)
                sprites[index].under_unit = true;
        }
    }

    /// Dispatches an attached smoke, spray or flame emitter.
    void emitter(oa_ref32 link) const { draw_attached(active, link); }

    static void draw_attached(Setup& active, oa_ref32 link) {
        if (link > spray_base) {
            auto& spray = model_spray(active, link);
            const auto& box = drawn_area(active);
            effects::render_draw_spray_particles(
                spray.emitter.list,
                spray.store.drops,
                active.spray_points,
                active.game,
                {box.x1, box.y1, box.x2, box.y2},
                point_picture_hooks(active, active.drops_drawn),
                point_places(active)
            );
            return;
        }
        if (link <= fire_base)
            records::not_implemented("unit particle emitter draw");
        if (link > smoke_base) {
            const auto& smoke = attached_smoke(active, link);
            draw_smoke_ring(active, smoke.storage.slot.emitter, smoke.nodes);
            return;
        }
        const auto& list = model_fire(active, link).emitter;
        const auto& hooks = active.battle.hooks;
        const auto camera = particle_view(active);
        const effects::ParticleDrawHooks device{
            hooks.context, hooks.holder, hooks.acquire, hooks.release
        };
        effects::render_draw_sprite_list(list, active.fire_store.nodes, camera, device);
    }
};

/// Loads a side's tables once, retaining the indexed textures and display palette.
MatchPalette& model_palette(Setup& active, size_t index) {
    auto& colours = active.model_colours.at(index);
    if (!colours.set.ramp) {
        const auto& files = *active.catalogue.files;
        const auto& names = active.sides.assets[index];
        const auto palette_stem = [](const char* path) {
            return oa::platform::path_to_utf8(oa::platform::path_from_utf8(path).stem());
        };
        const auto name = palette_stem(names.palette);
        const auto* stem = name.c_str();
        if (!colours.open(files, stem, active.game.sides[index].palette))
            records::not_implemented("model side palette");
        colours.open_table(
            files, stem, ".shd", &palettes::TableFiles::shade, &palettes::TableSet::shade
        );
        colours.open_table(
            files, stem, ".blu", &palettes::TableFiles::blue, &palettes::TableSet::blue
        );
        colours.open_table(
            files, stem, ".alp", &palettes::TableFiles::alpha, &palettes::TableSet::alpha
        );
        if (names.build_palette[0])
            active.build_colours.at(index).open(
                files,
                palette_stem(names.build_palette).c_str(),
                active.game.sides[index].build_palette
            );
    }
    return colours;
}

/// Looks up one frame in the match's bound model textures.
present::core::Picture model_texture(void* context, oa_ref32 slot, uint16_t frame) {
    auto& active = match(context);
    const auto& sequence = *active.geometry.textures.at(slot - 1);
    const auto& cel = sequence.frames.at(frame);
    if (!cel.layers.empty() || cel.pixels.size() != size_t(cel.width) * cel.height)
        records::not_implemented("indexed model texture");
    auto image = frame_header(cel);
    const auto pixels = active.radar_images.access();
    image.data = pixels.refer(pixels.context, cel.pixels.data());
    return image;
}

/// Projectiles share the model texture catalogue and indexed polygon rasterizer.
struct ShotPaint {
    Setup& state;
    std::vector<present::core::DepthVertex> points{};
    std::array<present::core::PolygonSpanRow, 256> rows{};
    present::core::PictureAccess access{};
    uint16_t frame{};

    void face(
        const present::core::PictureSurface& surface,
        std::span<const present::core::PicturePoint> outline,
        oa_ref32 texture,
        uint8_t colour
    ) {
        namespace core = present::core;
        core::Picture image{};
        image.data = surface.pixels;
        image.width = static_cast<uint16_t>(surface.width);
        image.height = static_cast<uint16_t>(surface.height);
        points.clear();
        for (const auto& vertex : outline)
            points.push_back({vertex.x, vertex.y, 0});
        const core::FaceTarget target{image, access, rows, {}, 0, false, false};
        if (texture) {
            const auto material = model_texture(&state, texture, frame);
            const auto clear = static_cast<uint8_t>(state.texture_key);
            core::ui_hud_build_overlay_span(target, material, points, {}, clear);
            frame = 0;
        } else
            core::ui_hud_project_overlay_span(target, points, colour);
    }
};

/// Draws one model into the active command stream at its current world anchor.
void draw_match_model(void* context, present::model::ModelView view) {
    namespace model = present::model;
    auto& active = match(context);
    auto& game = active.game;
    auto& object = view.object;
    const auto& feature = active.map_features.feature_unit;
    const bool placed = object.unit == game.feature_unit;
    const bool order_preview = object.unit == active.order_marks.preview_ref;
    const bool preview = object.unit == active.selection.ghost_slot || order_preview;
    const auto& storage = *active.world_effects.manager;
    const bool flying = object.unit == storage.pool_base + offsetof(effects::EffectPool, preview);
    const auto& unit = placed          ? feature.unit
                       : order_preview ? active.order_marks.preview
                       : preview       ? active.selection.ghost
                       : flying        ? storage.pool.preview
                                       : active.slots.at(object.unit - 1);
    // A preview carries a packed definition reference and its catalogue index.
    const auto& type =
        placed ? feature.definition : active.definitions.at(preview ? unit.type_index : unit.def);
    auto* live = flying ? nullptr : &match_model(context, unit.script_machine);
    auto& geometry = live ? *live->geometry : active.geometry.models.at(type.model);
    const auto owner_link = live ? live->state->cache_owner
                                 : flying_picture_base + (unit.script_machine - storage.cache_base);
    const auto& side = active.scene.side(context, object.palette_slot);
    const bool scenery_colours = &side == &active.feature_colours;
    const auto side_index = static_cast<size_t>(&side - game.sides);
    auto& colours = scenery_colours ? active.scenery_colours : model_palette(active, side_index);
    const auto& options = active.visual;
    auto& software = *active.software;
    const auto pixels = active.radar_images.access();
    const auto at = present::view::project_world_point(game, {unit.pos_x, unit.pos_y, unit.pos_z});
    // A feature has no owner, and its stand-in sits in the first seat. A wall a
    // player has finished is a feature, in the first player's colour.
    const uint8_t team = player_info(context, game.players[unit.seat_byte].player_info)->colour;
    paint_displayed_colours(active);
    model::ModelOverlay scene{
        {object, unit, type.trait_flags, side.palette, game.sea_level, options.shading != 0},
        at,
        game.view_y,
        type.special_flags,
        side.build_palette,
        game.sim_tick,
        options.unit_scale,
        options.shadow_scale,
        options.unit_redraw_pct,
        options.draw_shadows != 0,
        options.bilinear_filter != 0,
        options.scale_all != 0
    };
    model::ModelMesh mesh{
        view,
        geometry,
        pixels,
        type.trait_flags,
        team,
        static_cast<uint8_t>(active.texture_key),
        active.profile.rules.model,
        colours.tables.shade,
        context,
        model_texture,
        options.anti_alias && (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE)
    };
    auto& cache = active.active_types.pictures;
    mesh.composite = &cache.picture;
    mesh.workspace = {cache.planes.get(), size_t(cache.picture.aux - cache.picture.data) * 2};
    mesh.alpha = colours.tables.alpha;
    present::core::PictureTiles tiles{};
    tiles.tile = active.model_tile;
    tiles.context = context;
    tiles.pixels = [](void* owner, oa_ref32 ref) -> std::span<const uint8_t> {
        auto& setup = match(owner);
        auto& memory = setup.active_types.pictures.memory;
        const auto access = setup.radar_images.access();
        auto* first = access.resolve(access.context, ref);
        return {first, memory.base + memory.capacity};
    };
    tiles.refresh = [](void* owner, oa_ref32, oa_ref32 handle) {
        auto& display = *match(owner).software;
        display.backend.track_bytes(display.texture(handle));
    };
    const auto blue =
        colours.tables.blue.empty() ? 0 : pixels.refer(pixels.context, colours.tables.blue.data());
    model::IndexedLayers indexed{
        scene, mesh, cache, software.drawing(), tiles, blue, owner_link, context
    };
    indexed.upload = [](void* owner, KingdomsModelLayer& layer, oa_ref32 palette, uint8_t packed) {
        auto& setup = match(owner);
        const auto access = setup.radar_images.access();
        const auto i = (palette >> 4) - 1;
        const auto& ramp = palette == setup.game.feature_palette    ? setup.scenery_colours.set
                           : palette == setup.game.sides[i].palette ? setup.model_colours.at(i).set
                                                                    : setup.build_colours.at(i).set;
        if (!ramp.ramp)
            records::not_implemented("model texture palette");
        setup.software->bind_model_layer(layer, access.refer(access.context, ramp.ramp), packed);
    };
    const auto cover = model::cover_texture(object);
    const bool mixes_half = model::overlay::mixes_half(scene);
    const uint8_t colour_set =
        scenery_colours ? present::scene::feature_colour_set : static_cast<uint8_t>(side_index);
    // A unit an installed graphics pack gives a model of its own is drawn
    // from that model, posed as its own, and so is what is left of one in
    // stone or ice. The map's other models and thrown pieces stay the game's.
    const bool replaceable =
        live && software.recording && (!placed || object.is_stone || object.is_frozen);
    auto* const drawn =
        replaceable ? replacement_model(active, geometry, type, placed, colour_set) : nullptr;
    const present::scene::MeshRequest request{
        .model = drawn ? &drawn->meshes.at(colour_set).model : &geometry.mesh.model,
        .pose = &object,
        .id = unit.slot_index,
        .type = unit.type_index,
        .owner = unit.seat_byte,
        .team = team,
        .colour_set = colour_set,
        .position = {unit.pos_x, unit.pos_y, unit.pos_z},
        .turn =
            {static_cast<int16_t>(unit.bank),
             static_cast<int16_t>(unit.heading),
             static_cast<int16_t>(unit.pitch)},
        .traits = type.trait_flags,
        .lit = scene.layers.lit(),
        .structure = (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0,
        .own = unit.seat_byte == game.local_seat,
        .translucent = mixes_half,
        .scenery = placed || preview || flying,
        .cover = cover ? model::face_pictures(active.geometry, cover).data() : nullptr,
        .opacity = object.use_opacity && !mixes_half
                       ? std::optional(model::overlay::alpha(double(object.opacity) * 255))
                       : std::nullopt,
        .silhouette = object.silhouette != 0,
        .condition = {
            .health = unit.health,
            .damage_countdown = unit.attach_extra,
            .kills = unit.kill_count,
            .cloaked = (unit.flags & OA_KINGDOMS_UNIT_CLOAKED) != 0,
            // A building under the pointer is no unit of the match, so its type is named here.
            .veterancy = placed ? std::nullopt
                                : std::optional(
                                      static_cast<uint32_t>(std::max(
                                          sim::health::veteran_level(
                                              unit,
                                              type,
                                              active.walk_state.veteran_limit,
                                              active.walk_state.rules.veterancy.model
                                          ),
                                          0
                                      ))
                                  ),
            .to_build = unit.build_remaining
        }
    };
    MatchPainter painter{indexed, active, request};
    painter.drawn = drawn;
    painter.live = live;
    painter.colours = &colours;
    painter.doubled = mesh.double_size;
    if (!scenery_colours) {
        painter.build_colours = present::scene::build_colour_set(static_cast<uint8_t>(side_index));
        painter.building = &active.build_colours.at(side_index);
    }
    // The game's own picture of a unit a pack gives the model of is not
    // shown, so it is neither painted nor handed to the display. A pack
    // turned off during the battle leaves that picture to be made again. The
    // card draws the game's own model from its mesh as well. A unit under
    // construction keeps its picture, whose shape its glow takes.
    painter.mesh_alone = !drawn && live && active.picture && active.card_alone &&
                         software.recording && unit.build_remaining == 0;
    const bool unpainted = drawn || painter.mesh_alone;
    if (unpainted)
        scene.layers.paint = scene.layers.upload = false;
    else if (live && live->own_picture_skipped)
        object.refresh_layers = 1;
    if (live)
        live->own_picture_skipped = unpainted;
    model::ui_hud_draw_overlay_scene(painter, scene, active.pace->refresh);
    // A model with nothing of its body to show is in the frame too.
    painter.record();
    if (active.sampled == active.snapshot_tick) {
        auto& out = *active.report;
        if (placed)
            out << "Feature model " << unit.script_machine;
        else if (flying)
            out << "Flying piece " << type.unitname;
        else if (preview)
            out << "Build preview " << type.unitname;
        else
            out << "Model slot " << unit.slot_index;
        out << " at " << at.x << ',' << at.y << " layers";
        for (const auto* layer : {&object.first_surface, &object.second_surface}) {
            if (!layer->picture)
                out << " empty";
            else
                out << ' ' << at.x + layer->left << ',' << at.y + layer->top << ".."
                    << at.x + layer->right << ',' << at.y + layer->bottom;
        }
        out << " shadow "
            << (object.shadow.picture              ? "projected"
                : object.alternate_shadow.sequence ? "animated"
                                                   : "none")
            << '\n';
    }
}

/// Names a feature drawn on fire, and the frames its flames have reached.
void report_fire(const Setup& active, const sim::map::MapPlot& plot, int32_t x, int32_t z) {
    const auto* fire = sim::features::burning_feature(active.feature_objects, plot);
    if (!fire)
        return;
    auto& out = *active.report;
    out << "Burning feature " << active.battle.features[plot.feature].name << " at " << x << ','
        << z << " cells";
    if (fire->front_flame.sequence)
        out << " front flame " << fire->front_flame.frame;
    if (fire->back_flame.sequence)
        out << " back flame " << fire->back_flame.frame;
    out << '\n';
}

/// Names the kind of picture a retained palette colours. None for a palette of no picture.
std::optional<oa::present::PictureUse> picture_use(const Setup& state, oa_ref32 palette) {
    using oa::present::PictureUse;
    if (!palette)
        return std::nullopt;
    if (palette == state.terrain.tile_set.palette)
        return PictureUse::terrain;
    if (palette == state.game.fx_pcx)
        return PictureUse::effect;
    if (palette == state.game.feature_palette)
        return PictureUse::feature;
    if (palette == state.game.cursors_pcx)
        return PictureUse::cursor;
    return std::nullopt;
}

} // namespace

namespace match_calls {
void draw_smoke_ring(
    Setup& state,
    const effects::ParticleChain& chain,
    std::span<const effects::ParticleNode<effects::SmokePuff>> nodes
) {
    // The links are one-based slots. The draw resolves records through a lookup, so the
    // packed view of each puff is made as it is asked for.
    struct SmokeView {
        std::span<const effects::ParticleNode<effects::SmokePuff>> nodes;
        effects::SmokeNode current{};
    } view{nodes};

    effects::EffectRecords<const effects::SmokeNode> lookup{};
    lookup.context = &view;
    lookup.resolve = [](void* record_view, oa_ref32 slot) -> const effects::SmokeNode& {
        auto& source = *static_cast<SmokeView*>(record_view);
        if (!slot || slot > source.nodes.size())
            records::not_implemented("smoke particle slot");
        const auto& item = source.nodes[slot - 1];
        source.current = {
            item.next, item.previous, std::bit_cast<effects::SmokeSprite>(item.particle)
        };
        return source.current;
    };
    effects::EffectDrawHooks smoke_draw{};
    smoke_draw.context = &state;
    smoke_draw.smoke = [](void* session, const effects::SmokeSprite& puff) {
        auto& active = match(session);
        const auto& box = drawn_area(active);
        effects::render_draw_smoke_sprite(
            active.game,
            {box.x1, box.y1, box.x2, box.y2},
            std::bit_cast<effects::SmokePuff>(puff),
            effect_pictures(active)
        );
    };
    smoke_draw.device = state.software->drawing();
    effects::render_draw_effect_list(
        {chain.calls, chain.allocator, chain.sentinel, chain.count}, lookup, smoke_draw
    );
}

namespace {

/// Where one unit's mark is drawn. `shown` is false when the point is off the picture.
struct FieldMark {
    int32_t x{};
    int32_t y{};
    int seat{};
    oa::present::colour_vision::Rgb colour{};
    bool shown{};
};

/// The mark sits up and to the left of the unit, where the live picture lays
/// the shape: the numbered marker's top left is 29 by 19 back from the point,
/// and the shape's centre is 6 in from that corner.
constexpr int32_t mark_back_x = 29 - 6;
constexpr int32_t mark_back_y = 19 - 6;

/// One alive unit's mark. The shape is the seat. The colour is that player's.
FieldMark field_mark(Setup& state, const KingdomsUnit& unit) {
    namespace vision = oa::present::colour_vision;
    FieldMark mark{};
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit.flags & OA_KINGDOMS_UNIT_DYING) != 0 ||
        unit.seat_byte >= OA_KINGDOMS_PLAYER_COUNT || !vision::shape_cues_active())
        return mark;
    int colour = unit.seat_byte;
    const auto& player = state.game.players[unit.seat_byte];
    if (player.player_info != 0) {
        if (const KingdomsPlayerInfo* info = player_info(&state, player.player_info))
            if (info->colour < vision::kPlayerCount)
                colour = info->colour;
    }
    const sim::map::CellPoint point{unit.pos_x, unit.pos_y, unit.pos_z};
    present::core::PicturePoint at{};
    if (state.camera != nullptr && state.camera->places_points()) {
        if (!state.camera->screen_place(point, at))
            return mark;
    } else {
        at = present::view::project_world_point(state.game, point);
        if (state.camera != nullptr)
            at = state.camera->scaled_place(at);
    }
    // A card's desktop moves by the margin past the map once it is whole. A
    // picture Software drew has moved already.
    if (state.camera != nullptr && state.software && !state.software->for_card) {
        const auto margin = state.camera->past_margin();
        at.x += margin.across();
        at.y += margin.down();
    }
    mark.x = at.x - mark_back_x;
    mark.y = at.y - mark_back_y;
    mark.seat = unit.seat_byte;
    mark.colour = vision::preview_player_srgb(vision::active_mode(), colour);
    mark.shown = true;
    return mark;
}

/// Writes one compact marker. `plot` receives a pixel that is inside the picture.
template <typename Plot>
void plot_mark(int32_t width, int32_t height, const FieldMark& mark, Plot&& plot) {
    namespace marks = oa::present::shape_marks;
    if (!mark.shown || width < marks::kCompactMarkerSide || height < marks::kCompactMarkerSide)
        return;
    const auto place = marks::compact_marker_place(width, height, mark.x, mark.y);
    const auto ink = marks::numeral_ink(mark.colour.red, mark.colour.green, mark.colour.blue);
    for (int32_t row = 0; row < marks::kCompactMarkerSide; ++row) {
        for (int32_t column = 0; column < marks::kCompactMarkerSide; ++column) {
            const auto kind = marks::compact_marker_pixel(mark.seat, column, row);
            if (kind == marks::MarkerPixel::clear)
                continue;
            const int32_t x = place.left + column;
            const int32_t y = place.top + row;
            if (x < 0 || y < 0 || x >= width || y >= height)
                continue;
            const bool shape = kind == marks::MarkerPixel::shape;
            plot(
                x,
                y,
                shape ? mark.colour.red : ink[0],
                shape ? mark.colour.green : ink[1],
                shape ? mark.colour.blue : ink[2]
            );
        }
    }
}

} // namespace

void stamp_field_marks(Setup& setup) {
    if (!oa::present::colour_vision::shape_cues_active() || !setup.software)
        return;
    auto& frame = setup.software->frame;
    const int32_t width = frame.width();
    const int32_t height = frame.height();
    const int32_t stride = frame.stride();
    uint16_t* const pixels = frame.pixels();
    if (pixels == nullptr || width <= 0 || height <= 0)
        return;
    // The panels are drawn already, and a unit behind one shows no mark on it.
    const auto field = battle_screen_area(setup);
    const auto on_field = [&](int32_t x, int32_t y) {
        return field.x1 <= x && x <= field.x2 && field.y1 <= y && y <= field.y2;
    };
    // The units the walk drew: one hidden by fog or cloak gives nothing away.
    const auto listed = std::min(
        setup.hot.size(), static_cast<std::size_t>(std::max<int32_t>(setup.game.hot_index, 0))
    );
    setup.drawn_units.assign(
        setup.hot.begin(), setup.hot.begin() + static_cast<std::ptrdiff_t>(listed)
    );
    for (const uint16_t id : setup.drawn_units) {
        if (id >= setup.slots.size())
            continue;
        const FieldMark mark = field_mark(setup, setup.slots[id]);
        // The place is held inside the picture, which would pile up along its
        // edges the marks of units the player does not see.
        if (!mark.shown || !on_field(mark.x + mark_back_x, mark.y + mark_back_y))
            continue;
        plot_mark(
            width,
            height,
            mark,
            [&](int32_t x, int32_t y, uint8_t red, uint8_t green, uint8_t blue) {
                if (!on_field(x, y))
                    return;
                pixels
                    [static_cast<std::size_t>(y) * static_cast<std::size_t>(stride) +
                     static_cast<std::size_t>(x)] = present::palette::pack_opaque(red, green, blue);
            }
        );
    }
}

void stamp_turned_marks(
    Setup& setup,
    std::vector<uint32_t>& pixels,
    int32_t width,
    int32_t height,
    std::array<int32_t, 2> corner
) {
    if (!oa::present::colour_vision::shape_cues_active() || width <= 0 || height <= 0 ||
        pixels.size() < static_cast<std::size_t>(width) * static_cast<std::size_t>(height))
        return;
    int32_t origin_x = corner[0];
    int32_t origin_y = corner[1];
    if (setup.camera != nullptr && setup.camera->places_points()) {
        const auto& area = setup.camera->screen_area();
        origin_x += area.x1;
        origin_y += area.y1;
    }
    for (const uint16_t id : setup.drawn_units) {
        if (id >= setup.slots.size())
            continue;
        FieldMark mark = field_mark(setup, setup.slots[id]);
        mark.x -= origin_x;
        mark.y -= origin_y;
        plot_mark(
            width,
            height,
            mark,
            [&](int32_t x, int32_t y, uint8_t red, uint8_t green, uint8_t blue) {
                pixels
                    [static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                     static_cast<std::size_t>(x)] =
                        0xFF000000u | (uint32_t{red} << 16) | (uint32_t{green} << 8) | blue;
            }
        );
    }
}

void match_minimap_dots(const Setup& setup) {
    if (setup.effect_colours.set.ramp != nullptr)
        oa::present::colour_vision::match_player_dots(setup.effect_colours.colours);
}

void paint_displayed_colours(Setup& setup) {
    namespace vision = oa::present::colour_vision;
    const uint64_t stamp = vision::mode_stamp();
    if (setup.colour_stamp == stamp)
        return;
    // A radar plot can ask before any side palette is open. Consuming the
    // stamp then would leave the units that open afterwards in their file
    // colours. The stamp sticks once a palette was open and the frames painted.
    for (MatchModel& model : setup.models) {
        if (model.state)
            model.state->object.refresh_layers = 1;
    }
    // The file palette stays. A pixel where a team texture's frames differ
    // takes that frame's colour, and a pixel they share, including trim whose
    // index is also a shade, stays. Two players of one kingdom differ because
    // each has its own frame. The usual view, Hardware 2D, Full 3D and the
    // turned view all read those frames.
    const bool follow = vision::mode_on_ramps() && vision::active_mode() != vision::Mode::off;
    std::span<const uint8_t> bytes;
    int painted = 0;
    const auto paint_open = [&](MatchPalette& palette) {
        if (palette.set.ramp == nullptr)
            return;
        present::palette::bind(palette.colours, palette.tables, palette.ramp, palette.set);
        if (bytes.empty())
            bytes = std::span<const uint8_t>(palette.colours.data(), palette.colours.size());
        ++painted;
    };
    for (MatchPalette& palette : setup.model_colours)
        paint_open(palette);
    for (MatchPalette& palette : setup.build_colours)
        paint_open(palette);
    if (painted == 0)
        return;
    present::scene::paint_team_frames(
        setup.textures.archives, bytes, setup.profile.rules.model, follow
    );
    if (setup.picture != nullptr && setup.picture->card.drop_models != nullptr)
        setup.picture->card.drop_models(setup.picture->card.context);
    setup.colour_stamp = stamp;
    setup.replacements.recolour(setup.profile.rules);
}

present::core::SoftwareBackend& display_backend(Setup& state, oa_ref32 device) {
    if (!state.software || !device || device != state.software->holder.backend)
        records::not_implemented("battle renderer");
    return state.software->backend;
}

present::core::PictureHooks point_picture_hooks(Setup& state, uint32_t& drawn) {
    state.points_drawn = &drawn;
    auto pictures = model_picture_hooks(&state);
    // The software device draws points directly, without a texture stage.
    pictures.state = [](void* owner, int32_t, int32_t) {
        auto& active = match(owner);
        (void)display_backend(active, active.software->holder.backend);
    };
    pictures.fan =
        [](void* owner, int32_t primitive, std::span<const present::core::MarkerVertex> vertices) {
            auto& active = match(owner);
            const auto target = active.software->drawing();
            target.lines(target.context, active.software->holder.backend, primitive, vertices);
            *active.points_drawn += static_cast<uint32_t>(vertices.size());
        };
    return pictures;
}

void draw_shot_model(
    void* owner,
    const sim::map::CellPoint& point,
    oa_ref32 root,
    std::span<const std::byte, 8> orientation,
    uint32_t palette_member
) {
    namespace core = present::core;
    auto& state = match(owner);
    auto& software = *state.software;
    const auto side = palette_member - offsetof(KingdomsSide, palette) - 1;
    auto& colours = model_palette(state, side);
    ShotPaint paint{state};
    paint.access = state.radar_images.access();
    const auto& access = paint.access;
    const auto palette = access.refer(access.context, colours.set.ramp);
    // Recorded pictures borrow their textures until the last camera has consumed them.
    const auto index = software.deferred() ? state.next_layer++ : 0u;
    if (index == state.shot_layers.size()) {
        auto& layer = *state.shot_layers.emplace_back(std::make_unique<ShotLayer>());
        auto& surface = layer.picture.surface;
        surface.flags = core::picture_surface_in_memory;
        surface.pixels = access.refer(access.context, layer.bytes.data());
        layer.picture.texture = software.backend.bind_surface(6, 256, 256, surface.pixels, palette);
    }
    auto& picture = state.shot_layers.at(index)->picture;
    present::model::ShotDisplay display{};
    display.draw = software.drawing();
    display.context = &paint;
    display.clear = [](void* context, core::PictureSurface& surface, uint8_t key) {
        auto& painter = *static_cast<ShotPaint*>(context);
        painter.state.software->backend.set_color8(key);
        (void)core::render_fill_surface(painter.access, surface, key);
    };
    display.current = [](void* context, const KingdomsFeatureCursor& cursor) {
        auto& painter = *static_cast<ShotPaint*>(context);
        const auto& sequence = *painter.state.geometry.textures.at(cursor.sequence - 1);
        const auto* frame = core::render_frame_pointer(cursor, &sequence);
        painter.frame = static_cast<uint16_t>(frame - sequence.frames.data());
        return cursor.sequence;
    };
    display.solid = [](void* context,
                       const core::PictureSurface& surface,
                       std::span<const core::PicturePoint> outline,
                       uint8_t colour) {
        static_cast<ShotPaint*>(context)->face(surface, outline, 0, colour);
    };
    display.textured = [](void* context,
                          const core::PictureSurface& surface,
                          std::span<const core::PicturePoint> outline,
                          oa_ref32 texture) {
        static_cast<ShotPaint*>(context)->face(surface, outline, texture, 0);
    };
    display.palette = [](void* context, oa_ref32 handle, oa_ref32 ramp) {
        auto& device = *static_cast<ShotPaint*>(context)->state.software;
        device.backend.set_surface_palette(device.texture(handle), ramp);
    };
    display.changed = [](void* context, oa_ref32 handle) {
        auto& device = *static_cast<ShotPaint*>(context)->state.software;
        device.backend.track_bytes(device.texture(handle));
    };
    sim::core::battle::AxisAngles angles{};
    std::memcpy(&angles, orientation.data(), sizeof(angles));
    auto& geometry = state.geometry.models.at(root);
    if (software.recording) {
        ready_mesh(state, geometry);
        const auto counted = software.world.projectiles.size();
        present::scene::record_shot(
            software.world,
            geometry.mesh.model,
            point,
            {angles.xy, angles.xz, angles.yz},
            static_cast<uint8_t>(side)
        );
        // The weapon, the firer and the tick of creation name the shot. The
        // place just recorded is that shot's live place.
        if (software.world.projectiles.size() == counted + 1 && state.shot_env.pool != nullptr) {
            auto& drawn = software.world.projectiles.back();
            const auto& pool = *state.shot_env.pool;
            for (int32_t shot = 0; shot < pool.count; ++shot) {
                const auto& live = pool.shots[shot];
                if (live.live_x != point.x || live.live_y != point.y || live.live_z != point.z)
                    continue;
                drawn.weapon = live.weapon;
                drawn.source = live.owner;
                drawn.created = live.tick;
                break;
            }
        }
    }
    const auto old_key = software.record.index_key;
    present::model::render_project_shot(
        state.game, point, geometry, angles, palette, picture, display
    );
    software.backend.set_color8(old_key);
}

oa_ref32* model_picture_slot(Setup& state, oa_ref32 link) noexcept {
    KingdomsModelObject* model{};
    size_t position{};
    oa_ref32* gone = nullptr;
    if (link >= flying_picture_base) {
        state.gone_piece_picture = 0;
        gone = &state.gone_piece_picture;
        auto& storage = *state.world_effects.manager;
        for (const auto block : storage.pool.slots) {
            if (!block)
                continue;
            const auto offset =
                block + static_cast<oa_ref32>(offsetof(sim::script::calls::FlyingBlock, machine));
            position = link - flying_picture_base - offset;
            if (position < sizeof(KingdomsModelObject)) {
                model = &storage.flying_block(storage.cache_base + offset).machine;
                break;
            }
        }
        if (!model)
            return gone;
    } else {
        const auto slot = (link - 1) / sizeof(KingdomsModelObject);
        position = (link - 1) % sizeof(KingdomsModelObject);
        if (slot >= state.models.size() || !state.models[slot].state)
            return nullptr;
        model = &state.models[slot].state->object;
    }
    auto& object = *model;
    for (auto* layer :
         {&object.first_surface, &object.second_surface, &object.shadow, &object.build_shimmer}) {
        const auto offset = reinterpret_cast<const uint8_t*>(&layer->picture) -
                            reinterpret_cast<const uint8_t*>(&object);
        if (position == static_cast<size_t>(offset))
            return &layer->picture;
    }
    return gone;
}

namespace {

/// Poses the units a picture is about to draw, several at once. Each ends as
/// drawing it alone would leave it: a model's pose comes from its own unit and
/// pieces only.
void pose_units(void* context, std::span<const KingdomsUnit* const> units) {
    // Fewer units are posed sooner than threads wake.
    constexpr std::size_t enough = 16;
    constexpr uint32_t most_threads = 8;
    constexpr std::size_t band_units = 4;
    auto& setup = display_match(context);
    if (units.size() < enough)
        return;
    auto& posing = setup.posing;
    posing.clear();
    for (const auto* unit : units)
        (void)present::model::visit_posed_units(
            setup.scene, *unit, &posing, [](void* owner, const KingdomsUnit& posed) {
                static_cast<std::vector<const KingdomsUnit*>*>(owner)->push_back(&posed);
            }
        );
    // A row with more units than it holds lists some twice.
    std::ranges::sort(posing);
    const auto repeated = std::ranges::unique(posing);
    posing.erase(repeated.begin(), repeated.end());
    if (!setup.pose_pool)
        setup.pose_pool = std::make_unique<oa::platform::job_pool::Pool>(
            std::min(battle_threads(), most_threads)
        );
    const auto bands = static_cast<uint32_t>((posing.size() + band_units - 1) / band_units);
    oa::platform::job_pool::run_bands(setup.pose_pool.get(), bands, [&](uint32_t band) {
        const auto first = band * band_units;
        const auto last = std::min(first + band_units, posing.size());
        for (auto i = first; i < last; ++i) {
            auto model = setup.scene.model(setup.scene.context, posing[i]->script_machine);
            present::model::render_build_object_rotation(model.state, *posing[i], model.geometry);
        }
    });
}

} // namespace

void bind_model_scene(Setup& setup) {
    namespace model = present::model;
    auto& scene = setup.scene;
    scene.context = &setup;
    scene.draw = draw_match_model;
    auto& cache = setup.active_types.pictures.memory;
    cache.context = &setup;
    cache.resolve_slot = [](void* context, oa_ref32 link) noexcept -> oa_ref32* {
        return model_picture_slot(match(context), link);
    };
    scene.unit = [](void* owner, oa_ref32 ref) -> const KingdomsUnit& {
        return *match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    scene.side = [](void* owner, oa_ref32 palette) -> const KingdomsSide& {
        auto& game = match(owner).game;
        if (palette == offsetof(KingdomsGame, feature_palette)) {
            auto& tables = match(owner).feature_colours;
            tables.palette = game.feature_palette;
            tables.shade_file = game.feature_shade;
            tables.blue_file = game.feature_blue;
            tables.alpha_file = game.feature_alpha;
            return tables;
        }
        const auto side = palette - offsetof(KingdomsSide, palette);
        if (!side || side > std::size(game.sides))
            records::not_implemented("model palette side");
        return game.sides[side - 1];
    };
    scene.model = [](void* owner, oa_ref32 ref) -> model::SceneModel {
        auto& state = match(owner);
        if (ref <= state.models.size()) {
            auto& live = match_model(owner, ref);
            return {model::ModelView{*live.state}, live.geometry->pieces()};
        }
        auto& storage = *state.world_effects.manager;
        auto& block = storage.flying_block(ref);
        auto& cache = storage.cache;
        const auto root = state.definitions.at(block.request.definition).model;
        return {
            model::ModelView{block.machine, cache.remaining, sizeof(cache.first)},
            state.geometry.models.at(root).pieces()
        };
    };
    setup.battle.hooks.bounds = [](void* context,
                                   oa_ref32 root,
                                   sim::core::battle::AxisVector& low,
                                   sim::core::battle::AxisVector& high,
                                   int32_t recurse) {
        auto& geometry = display_match(context).geometry.models.at(root);
        present::core::PictureAccess access{};
        access.context = &geometry;
        access.resolve = [](void* owner, oa_ref32 link) {
            auto& tree = *static_cast<model::LoadedGeometry*>(owner);
            return &tree.bytes.at(link - tree.root);
        };
        present::core::PackedNode node{};
        std::memcpy(&node, geometry.bytes.data(), sizeof node);
        present::core::ModelPoint minimum{}, maximum{};
        present::core::render_node_bounds(node, minimum, maximum, recurse, access);
        low = {minimum.x, minimum.y, minimum.z};
        high = {maximum.x, maximum.y, maximum.z};
    };
    setup.battle.hooks.model = [](void* context, KingdomsUnit& unit) {
        display_unit(display_match(context), unit);
    };
    if (battle_threads() > 1)
        setup.battle.hooks.pose = pose_units;
}

void draw_feature(void* context, sim::map::MapPlot& plot, int32_t x, int32_t z) {
    auto& active = display_match(context);
    auto& view = active.battle;
    present::model::FeatureDraw draw{};
    draw.context = &active;
    draw.shadows = active.visual.draw_shadows != 0;
    draw.model = [](void* owner, oa_ref32 link) -> present::model::FeatureModel {
        auto& feature = match(owner).map_features.feature_unit;
        return {feature.unit, feature.definition, match_model(owner, link).state->object};
    };
    draw.submit = [](void* owner, const KingdomsUnit& unit) { display_unit(match(owner), unit); };
    draw.effect = [](void* owner, oa_ref32 link) {
        MatchPainter::draw_attached(match(owner), link);
    };
    draw.acquire = [](void* owner) {
        const auto& h = match(owner).battle.hooks;
        return h.acquire(h.context, h.holder(h.context));
    };
    draw.release = [](void* owner) {
        const auto& h = match(owner).battle.hooks;
        h.release(h.context, h.holder(h.context));
    };
    draw.state = [](void* owner, oa_ref32 device, int32_t state) {
        const auto& h = match(owner).battle.hooks;
        h.state(h.context, device, state);
    };
    draw.draw = active.world_effects.pictures.draw;
    draw.standing = [](void* owner, const present::model::StandingPicture& picture) {
        present::scene::SpriteRequest request{
            {picture.x, picture.y}, picture.blend, picture.mode, picture.alpha, picture.elevation
        };
        request.attached = !picture.shadow;
        request.scenery = true;
        request.lies = picture.shadow;
        draw_world_frame(match(owner), picture.frame, request);
    };
    draw.place = active.world_effects.pictures.place;
    draw.first = [](void* owner, oa_ref32 link) -> const formats::gaf::Frame* {
        const auto* sequence = match(owner).animations.sequence(link);
        return sequence && !sequence->frames.empty() ? &sequence->frames.front() : nullptr;
    };
    draw.current = [](void* owner, const KingdomsFeatureCursor& picture) {
        oa::sim::sprite_animation::Cursor cursor{};
        cursor.frame_index = picture.frame;
        if (picture.sequence)
            cursor.sequence = match(owner).animations.sequence(picture.sequence);
        return oa::sim::sprite_animation::current_frame(cursor);
    };
    draw.whitened = [](void* owner, const formats::gaf::Frame* frame) {
        auto& pictures = match(owner).whitened_features;
        auto found = pictures.find(frame);
        if (found == pictures.end())
            found = pictures.emplace(frame, present::model::whitened_frame(*frame)).first;
        return static_cast<const formats::gaf::Frame*>(&found->second);
    };
    const auto offset = static_cast<size_t>(&plot - view.plots.data());
    present::model::render_draw_map_feature(
        active.game,
        view.plots.subspan(offset),
        view.features[plot.feature],
        active.feature_objects.animations,
        x,
        z,
        draw
    );
    if (active.sampled == active.snapshot_tick)
        report_fire(active, plot, x, z);
}

const uint16_t* match_ramp(const Setup& state, oa_ref32 palette) {
    using oa::present::PictureUse;
    const auto use = picture_use(state, palette);
    if (!use)
        return nullptr;
    switch (*use) {
    case PictureUse::terrain:
        return state.ground.set.ramp;
    case PictureUse::effect:
        return state.effect_colours.set.ramp;
    case PictureUse::feature:
        return state.scenery_colours.set.ramp;
    default:
        return state.cursor_colours.set.ramp;
    }
}

void draw_world_frame(
    Setup& active, const formats::gaf::Frame* frame, const present::scene::SpriteRequest& request
) {
    if (!frame || !active.software)
        records::not_implemented("world animation frame");
    active.software->draw_animation(*frame, request, picture_use(active, frame->palette_handle));
}

} // namespace match_calls

} // namespace oa::kingdoms::app

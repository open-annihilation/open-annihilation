// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The units' models: their slots and emitters, loading and drawing hooks, the
// features' models, and what a unit script does to its model.

#include "match_setup.hpp"

#include "oa/app/shell/live_picture_replacements.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/present/gpu_world/face_textures.hpp"

namespace oa::kingdoms::app {

namespace {

/// Returns an available one-based model slot, shared by both allocation paths.
oa_ref32 reserve_model(const Setup& setup) {
    for (std::size_t i = 0; i < setup.models.size(); ++i)
        if (!setup.models[i].state)
            return static_cast<oa_ref32>(i + 1);
    records::not_implemented("model slots exhausted");
}

/// Each live model has one list head in the match's construction table.
present::model::BuildSlot& reserve_emitter(Setup& setup, oa_ref32 slot) {
    auto& build = setup.build_slots.at(slot - 1);
    build.reference = slot;
    build.methods = static_cast<oa_ref32>(ModelEmitter::construction);
    build.head = slot;
    return build;
}

/// Reclaim live particles before returning the model's embedded list head.
oa_ref32 release_model_emitter(void* owner, oa_ref32 link, uint8_t flags) {
    auto& state = match(owner);
    if (link > spray_base) {
        release_spray(state, link);
        return link;
    }
    if (link > smoke_base) {
        state.models.at(link - smoke_base - 1).smoke.reset();
        return link;
    }
    if (link > fire_base) {
        auto& fire = model_fire(state, link);
        if (effects::render_release_damage_flames(
                fire.emitter, state.fire_store, flags, static_cast<oa_ref32>(ModelEmitter::inactive)
            ))
            fire = {};
        return link;
    }
    if (link > Setup::model_count) {
        auto& wake = state.models.at(link - Setup::model_count - 1).wake;
        if (!wake || wake->storage.slot.reference != link)
            records::not_implemented("release model wake");
        wake.reset();
        return link;
    }
    auto& build = state.build_slots.at(link - 1);
    if (build.reference != link || build.emitter.head != link ||
        build.emitter.methods != static_cast<oa_ref32>(ModelEmitter::construction))
        records::not_implemented("model emitter kind");
    const bool release = effects::render_release_build_energy(
        build.emitter, state.energy, flags, static_cast<oa_ref32>(ModelEmitter::inactive)
    );
    // The last node returned belongs to the model slot. Only the particles
    // following it can be allocated by a different model.
    state.energy.free_head = build.links.next;
    if (release)
        build = {};
    return link;
}

} // namespace

namespace match_calls {

present::core::PictureHooks model_picture_hooks(void* context) {
    present::core::PictureHooks pictures{};
    pictures.context = context;
    pictures.lock = [](void* owner) { (void)match(owner).software->acquire(); };
    pictures.unlock = [](void* owner) { match(owner).software->leave(); };
    pictures.release = [](void* owner, oa_ref32& handle) {
        match(owner).software->backend.release_surface(handle);
    };
    return pictures;
}

void bind_model_replacements(Setup& setup, bool card) {
    const auto map = map_stem(setup.selected.strings[1]);
    if (card && setup.picture && !setup.picture->graphics.empty())
        oa::app::bind_live_picture_replacements(
            oa::ui::engine_settings::Renderer::full_3d,
            setup.picture->graphics.parent_path(),
            map,
            {},
            oa::platform::kingdoms().id
        );
    else
        oa::present::gpu_world::bind_drawing_replacements(nullptr, map);
}

void bind_models(Setup& setup) {
    // A team's parts of a replacement model take their shades from the
    // match's own team textures, which the first model loaded indexes.
    setup.profile.textures = &setup.geometry.texture_index;
    auto& hooks = setup.scripts.hooks;
    hooks.exists = [](void* owner, const char* path) {
        auto* file = match(owner).catalogue.files->open(path);
        if (!file)
            return false;
        AssetStore::close(file);
        return true;
    };
    hooks.geometry = [](void* owner, std::string_view name) {
        auto& state = match(owner);
        const std::string stem(name);
        char path[260]{};
        base::text::build_variant_path(
            path,
            "objects3d",
            stem.c_str(),
            "3DO",
            state.scripts.variant,
            [&](const char* candidate) { return state.scripts.hooks.exists(owner, candidate); }
        );
        return present::model::load_unit_geometry(
            state.game,
            state.geometry,
            state.textures,
            *state.catalogue.files,
            state.profile.rules,
            name,
            path
        );
    };
    hooks.height = [](void* owner, oa_ref32 root) {
        return present::model::render_max_piece_extent(match(owner).geometry, root);
    };
    hooks.allocate_object = [](void* owner, oa_ref32 root, oa_ref32 palette) {
        auto& state = match(owner);
        const auto slot = reserve_model(state);
        auto& instance = state.models[slot - 1];
        instance.geometry = &state.geometry.models.at(root);
        instance.state = present::model::render_alloc_model_object_state(
            slot, root, palette, instance.geometry->pieces()
        );
        instance.state->cache_owner =
            static_cast<oa_ref32>(1 + (slot - 1) * sizeof(KingdomsModelObject));
        return slot;
    };
    hooks.build_object =
        [](void* owner, oa_ref32 root, const formats::cob::CobProgram& image, KingdomsUnit& unit) {
            auto& state = match(owner);
            const auto slot = reserve_model(state);
            auto& definition = state.scripts.definitions[unit.def];
            const auto& assets = state.types.units.at(unit.def).assets;
            if (definition.shadow)
                definition.shadow = shadow_animation(state, assets);
            const std::vector<std::string_view> names(
                image.piece_names.begin(), image.piece_names.end()
            );
            const present::model::UnitModel model{
                unit.slot_index + 1u,
                unit,
                definition,
                names,
                state.animations.sequence(definition.shadow),
                true,
                state.pace->refresh.detail_limit,
                present::model::ModelRefresh::detail_end
            };
            auto& build = reserve_emitter(state, slot);
            auto& instance = state.models[slot - 1];
            instance.geometry = &state.geometry.models.at(root);
            instance.state = present::model::render_build_unit_object_state(
                slot, root, model, &build, instance.geometry->pieces()
            );
            instance.state->cache_owner =
                static_cast<oa_ref32>(1 + (slot - 1) * sizeof(KingdomsModelObject));
            return slot;
        };
    setup.env.calls.release_script_machine = [](void* owner, oa_ref32 link) {
        auto& state = match(owner);
        auto& model = state.models.at(link - 1).state;
        if (!model)
            records::not_implemented("unit model release");
        state.models.at(link - 1).drawn.reset();
        present::model::PieceHooks release{};
        release.context = owner;
        release.drop_emitter = release_model_emitter;
        present::model::render_free_model_object_state(
            model, &state.active_types.pictures.memory, model_picture_hooks(owner), release
        );
    };
}

void bind_feature_assets(Setup& setup) {
    auto& host = setup.feature_host;
    host.user = &setup;
    host.open_picture = [](void* owner, const char* stem) {
        auto& state = match(owner);
        return state.animations.open_gaf(*state.catalogue.files, stem, state.game.feature_palette);
    };
    host.open_sequence = [](void* owner, oa_ref32 file, const char* name) {
        return match(owner).animations.find(file, name);
    };
    host.open_flame = [](void* owner, const char* name) {
        return animation(match(owner), name, name);
    };
    host.open_model = [](void* owner, const char* name) {
        return match(owner).scripts.hooks.geometry(owner, name);
    };
    host.open_burn_weapon = [](void* owner, const formats::tdf::Block* block) {
        auto& state = match(owner);
        const defs::LoadContext context{
            .movement = &state.movement,
            .sides = state.game.sides,
            .side_count = state.game.side_count,
            .lava_map = state.selected.lava_world == 1
        };
        return defs::add_weapon(&state.feature_weapons, block, &context);
    };
    host.mark_sequence = [](void* owner, oa_ref32 link, uint8_t mode) {
        set_feature_mode(*match(owner).animations.repeat_flags(link), mode);
    };
    host.start_cursor = [](void* owner, KingdomsFeatureCursor* cursor, oa_ref32 link) {
        present::model::start_picture_cursor(*cursor, match(owner).animations.sequence(link), link);
    };
    auto& hooks = setup.feature_objects.hooks;
    hooks.create_model = [](void* owner, oa_ref32 root, oa_ref32 palette) {
        auto& state = match(owner);
        // Side features name the palette itself. The scene takes its member slot.
        for (int32_t i = 0; i < state.game.side_count; ++i) {
            if (state.game.sides[i].palette == palette) {
                palette = static_cast<oa_ref32>(i + 1 + offsetof(KingdomsSide, palette));
                break;
            }
        }
        return state.scripts.hooks.allocate_object(owner, root, palette);
    };
    hooks.release_model = setup.env.calls.release_script_machine;
    hooks.release_effect = [](void* owner, oa_ref32 link, int32_t) {
        match(owner).feature_smoke.at(link - feature_smoke_base - 1).reset();
    };
    hooks.bind_bounds = [](void* owner, oa_ref32 slot, const sim::features::FeatureBounds& bounds) {
        auto& state = match(owner);
        auto& build = reserve_emitter(state, slot);
        present::model::bind_build_emitter(
            state.models.at(slot - 1).state->object,
            &build,
            bounds.unit,
            bounds.radius,
            bounds.height,
            bounds.range
        );
    };
}

MatchModel& match_model(void* owner, oa_ref32 link) {
    auto& models = match(owner).models;
    if (!link || link > models.size() || !models[link - 1].state)
        records::not_implemented("unit model");
    return models[link - 1];
}

sim::script::HostModel script_model(void* owner, oa_ref32 link) {
    auto& model = *match_model(owner, link).state;
    return {model.object, model.pieces};
}

oa_ref32 match_unit_ref(const Setup& state, const KingdomsUnit& unit) {
    return state.game.unit_array_begin +
           static_cast<oa_ref32>(unit.slot_index * sizeof(KingdomsUnit));
}

void launch_script_piece(void* owner, const sim::combat::SpreadBurst& burst) {
    auto& state = match(owner);
    auto& unit = *state.pieces.hooks.unit_for_ref(owner, burst.source);
    auto& model = match_model(owner, unit.script_machine);
    const auto table = model.table();
    const auto* definition = unit_definition(owner, unit);
    auto* storage = state.world_effects.manager.get();
    if (!definition || !storage || burst.subject >= table.pieces.size())
        records::not_implemented("script burst model");
    sim::script::calls::FlyingRequest request{};
    request.unit = burst.source;
    request.piece_index = static_cast<int32_t>(burst.subject);
    request.velocity = {burst.along, burst.across, burst.vertical};
    request.lifetime = burst.reach;
    request.carried = static_cast<uint32_t>(burst.primary);
    request.flags = burst.marks;
    auto& cache = storage->cache;
    sim::script::calls::FlyingHooks spray{};
    spray.context = owner;
    spray.make_emitter = make_spray;
    spray.place_emitter = place_spray;
    sim::combat::sim_forward_unit_blood(
        {storage->pool, {reinterpret_cast<uint8_t*>(&cache), sizeof(cache)}},
        request,
        unit,
        *definition,
        model.state->object,
        model.state->pieces.data(),
        state.visual.pixel_sampling,
        table.links,
        state.announcements.scripts,
        spray
    );
}

void append_sprite(Setup& active, const sim::map::CellPoint& position, oa_ref32 art) {
    auto& list = active.world_sprites;
    if (art && !list.returned) {
        const auto offset = active.sprite_nodes.size() * sizeof(effects::SpriteNode);
        if (offset > std::numeric_limits<oa_ref32>::max() - list.nodes.base)
            records::not_implemented("world sprite address");
        active.sprite_nodes.emplace_back();
        active.spare_sprites.resize(active.sprite_nodes.size() - 1);
        list.nodes.records = active.sprite_nodes;
        list.available = active.spare_sprites;
        list.available[list.returned++] = list.nodes.base + static_cast<oa_ref32>(offset);
    }
    effects::render_append_world_sprite(
        list, {position.x, position.y, position.z}, art, active.world_effects.pictures
    );
}

void script_effect(void* owner, KingdomsUnit& unit, uint32_t piece, int32_t code) {
    auto& state = match(owner);
    auto& model = match_model(owner, unit.script_machine);
    effects::PieceEffectHooks hooks{};

    struct Source {
        Setup& state;
        MatchModel& model;
        oa_ref32 slot{};
    } source{state, model, unit.script_machine};

    hooks.context = &source;
    hooks.visible = [](void* context, const KingdomsPlayer& viewer, const KingdomsUnit& actor) {
        return unit_in_sight(&static_cast<Source*>(context)->state, viewer, actor);
    };
    hooks.transform =
        [](void* context, const KingdomsUnit& actor, uint32_t index) -> const KingdomsModelPiece& {
        auto& live = static_cast<Source*>(context)->model;
        present::model::render_build_object_rotation(*live.state, actor, live.geometry->pieces());
        return live.state->pieces.at(index);
    };
    hooks.vertices = [](void* context, oa_ref32 ref) -> const KingdomsPoint* {
        const auto links = static_cast<Source*>(context)->model.table().links;
        return links.vertices(links.context, ref);
    };
    hooks.picture = [](void* context, const KingdomsPoint& position, oa_ref32 art) {
        auto& active = static_cast<Source*>(context)->state;
        append_sprite(active, {position.x, position.y, position.z}, art);
    };
    hooks.wake = [](void* context,
                    const KingdomsPoint& from,
                    const KingdomsPoint& to,
                    int32_t period,
                    KingdomsModelObject& object) {
        auto& active = *static_cast<Source*>(context);
        auto& wake = active.model.wake;
        if (!object.wake_emitter) {
            const auto link = static_cast<oa_ref32>(Setup::model_count + active.slot);
            wake = std::make_unique<ModelWake>(
                active.slot, link, static_cast<oa_ref32>(ModelEmitter::wake)
            );
        }
        if (!wake)
            records::not_implemented("script wake");
        effects::ParticleSpawnHooks spawn{};
        spawn.context = &active.state;
        spawn.wake = [](void* data,
                        oa_ref32 link,
                        uint32_t count,
                        const KingdomsPoint& a,
                        const KingdomsPoint& b,
                        int32_t life) {
            auto& session = match(data);
            auto& target = model_wake(session, link);
            effects::WakeStore store{std::span(target.nodes).subspan(1), target.free_head};
            effects::render_spawn_nodes_along_segment(
                target.storage.slot.emitter.list, store, session.runtime_seed, count, a, b, life
            );
            target.free_head = store.free_head;
        };
        effects::render_make_fx_list(from, to, period, object, wake->storage, spawn);
    };
    const auto smoke = []<auto emit>() {
        return +[](void* context, const KingdomsPoint& point, KingdomsModelObject& object) {
            auto& active = *static_cast<Source*>(context);
            auto& ring = active.model.smoke;
            if (!object.smoke_emitter)
                ring =
                    std::make_unique<ModelSmoke>(static_cast<oa_ref32>(smoke_base + active.slot));
            if (!ring)
                records::not_implemented("model smoke storage");
            effects::ParticleSpawnHooks spawn{};
            spawn.context = &active.state;
            spawn.smoke = spawn_attached_smoke<KingdomsPoint, uint32_t, bool>;
            emit(point, &object, ring->storage, spawn);
        };
    };
    hooks.smoke = smoke.operator()<effects::render_construct_particle_emitter>();
    hooks.dark = smoke.operator()<effects::render_emit_dark_smoke>();
    hooks.steam = smoke.operator()<effects::render_emit_steam>();
    hooks.damage =
        [](void* context, const KingdomsPoint& at, int32_t size, KingdomsModelObject& object) {
            auto& active = *static_cast<Source*>(context);
            emit_fire(active.state, object, active.slot, at, size);
        };
    hooks.bubbles =
        [](void*, const KingdomsPoint& from, const KingdomsPoint& to, int32_t life, int32_t layer) {
            effects::render_submerged_bubbles(from, to, life, layer);
        };
    effects::render_emit_piece_fx(state.game, unit, model.state->object, piece, code, hooks);
}

void model_bounds(
    Setup& state,
    oa_ref32 root,
    sim::core::battle::AxisVector& low,
    sim::core::battle::AxisVector& high,
    int32_t recurse
) {
    namespace core = present::core;
    auto& model = state.geometry.models.at(root);
    const auto pieces = model.pieces();
    const auto node = std::bit_cast<core::PackedNode>(pieces.node(pieces.context, root));
    core::PictureAccess access{};
    access.context = &model;
    access.resolve = [](void* context, oa_ref32 ref) {
        auto& tree = *static_cast<present::model::LoadedGeometry*>(context);
        return &tree.bytes.at(ref - tree.root);
    };
    core::ModelPoint minimum{}, maximum{};
    core::render_accumulate_bounds(node, {}, minimum, maximum, recurse, access);
    low = {minimum.x, minimum.y, minimum.z};
    high = {maximum.x, maximum.y, maximum.z};
}

} // namespace match_calls

} // namespace oa::kingdoms::app

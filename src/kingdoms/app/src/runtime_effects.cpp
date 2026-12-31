// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's effects: smoke, blood, wakes, fire, flames, bolts, waves and
// hail.

#include "match_setup.hpp"

#include "oa/base/rand15.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/combat/point.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/core/picture_animation.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/present/effects/airborne_particles.hpp"
#include "oa/kingdoms/present/effects/flames_and_spray.hpp"
#include "oa/kingdoms/present/effects/lightning.hpp"
#include "oa/kingdoms/present/effects/match_emitters.hpp"
#include "oa/kingdoms/present/effects/model_emitters.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/sim/combat/flight.hpp"
#include "oa/kingdoms/sim/combat/pulses.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/sim/particles_shared/pool.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <optional>
#include <span>

namespace oa::kingdoms::app {

namespace {

HailSpray& hail_spray(Setup& state, oa_ref32 ref) {
    auto& item = state.hail_sprays.at(ref - hail_base(state) - 1);
    if (!item)
        records::not_implemented("missing hail emitter");
    return *item;
}

} // namespace

namespace match_calls {

ModelSmoke& attached_smoke(Setup& state, oa_ref32 link) {
    if (link > feature_smoke_base)
        return state.feature_smoke.at(link - feature_smoke_base - 1).value();
    auto& smoke = state.models.at(link - smoke_base - 1).smoke;
    if (!smoke || smoke->storage.slot.reference != link)
        records::not_implemented("model smoke");
    return *smoke;
}

ModelSpray& model_spray(Setup& state, oa_ref32 link) {
    if (link <= spray_base || link - spray_base > state.sprays.size() ||
        !state.sprays[link - spray_base - 1])
        records::not_implemented("model spray");
    return *state.sprays[link - spray_base - 1];
}

oa_ref32
make_spray(void* owner, uint32_t capacity, const KingdomsUnitDef& definition, uint32_t colours) {
    auto& state = match(owner);
    auto& sprays = state.sprays;
    if ((capacity != ModelSpray::wound_capacity && capacity != ModelSpray::piece_capacity) ||
        colours != ModelSpray::colour_count)
        records::not_implemented("spray emitter size");
    const auto free = std::find(sprays.begin(), sprays.end(), nullptr);
    if (free == sprays.end())
        records::not_implemented("spray emitter storage");
    *free = std::make_unique<ModelSpray>(capacity, definition, state.spray_vertices);
    return spray_base + static_cast<oa_ref32>(free - sprays.begin() + 1);
}

void emit_spray(
    void* owner,
    oa_ref32 link,
    int32_t count,
    const sim::map::CellPoint& point,
    const sim::map::CellPoint& direction
) {
    auto& state = match(owner);
    auto& spray = model_spray(state, link);
    effects::render_emit_scaled_heading(
        spray.emitter,
        spray.store,
        state.runtime_seed,
        static_cast<uint32_t>(count),
        point,
        direction
    );
}

void place_spray(void* owner, oa_ref32 link, uint32_t count, const sim::map::CellPoint& position) {
    auto& state = match(owner);
    auto& spray = model_spray(state, link);
    effects::render_emit_on_random_heading(
        spray.emitter, spray.store, state.runtime_seed, count, position
    );
}

uint8_t step_spray(Setup& state, oa_ref32 link) {
    auto& spray = model_spray(state, link);
    return effects::render_step_spray_freelist(
        spray.emitter, spray.store, state.game, state.plots, state.splash.list, state.emitters.spots
    );
}

void release_spray(Setup& state, oa_ref32 link) {
    auto& spray = model_spray(state, link);
    spray.emitter.destroy(spray.store);
    state.sprays[link - spray_base - 1].reset();
}

void spawn_shared_smoke(
    Setup& state,
    uint32_t count,
    const sim::map::CellPoint& point,
    int32_t period,
    uint8_t dark,
    uint8_t steam
) {
    effects::render_spawn_smoke(
        state.smoke,
        state.emitters.puffs,
        state.game,
        effects::ParticleSequences(state.animations),
        state.runtime_seed,
        count,
        point,
        period,
        dark,
        steam
    );
}

bool advance_smoke(Setup& state, effects::MatchEmitters& emitters) {
    return effects::render_cull_dead_effects(
        emitters, state.game, &state.runtime_seed, [](void* source) {
            return oa::base::rand15::rand15_step(static_cast<uint32_t*>(source));
        }
    );
}

ModelWake& model_wake(Setup& state, oa_ref32 link) {
    auto& wake = state.models.at(link - Setup::model_count - 1).wake;
    if (!wake || wake->storage.slot.reference != link)
        records::not_implemented("model wake");
    return *wake;
}

void launch_flame(Setup& state, KingdomsShot& shot, const KingdomsFlameWeapon& behavior) {
    auto& slots = state.flames;
    const auto free = std::find(slots.begin(), slots.end(), nullptr);
    if (free == slots.end())
        records::not_implemented("flame emitter capacity");
    effects::EmitterSlot<effects::FlameEmitter> slot{};
    free->reset(new (std::nothrow) effects::FlameEmitter{});
    auto& store = state.flame_store;
    if (*free) {
        reserve_particle_node(store, state.flame_nodes);
        slot.reference = static_cast<oa_ref32>(free - slots.begin() + 1);
        slot.operations = static_cast<oa_ref32>(ModelEmitter::flame);
        slot.head = store.free_head;
        store.free_head = store.nodes[slot.head - 1].next;
    }
    effects::render_attach_flame(shot, behavior, slot);
    if (*free) {
        **free = slot.emitter;
        auto& head = store.nodes[slot.head - 1];
        head.next = slot.sentinel.next;
        head.previous = slot.sentinel.previous;
    }
}

effects::FlameEmitter& flame_emitter(Setup& state, oa_ref32 ref) {
    const auto& emitter = state.flames.at(ref - 1);
    if (!emitter)
        records::not_implemented("missing flame emitter");
    return *emitter;
}

void emit_fire(
    Setup& active,
    KingdomsModelObject& model,
    oa_ref32 slot,
    const KingdomsPoint& point,
    int32_t variant
) {
    auto& fire = active.fires.at(slot - 1);
    if (!model.damage_flame_emitter) {
        reserve_particle_node(active.fire_store, active.fire_nodes);
        auto& store = active.fire_store;
        fire.reference = static_cast<oa_ref32>(fire_base + slot);
        fire.operations = static_cast<oa_ref32>(ModelEmitter::damage);
        fire.head = store.free_head;
        store.free_head = store.nodes[fire.head - 1].next;
    }
    effects::ParticleSpawnHooks hooks{&active};
    hooks.damage =
        [](void* owner, oa_ref32 link, uint32_t count, const KingdomsPoint& origin, int32_t size) {
            auto& state = match(owner);
            auto& attached = model_fire(state, link);
            auto& list = attached.emitter;
            auto& store = state.fire_store;
            if (!list.count) {
                auto& head = store.nodes[list.sentinel - 1];
                head.next = attached.sentinel.next;
                head.previous = attached.sentinel.previous;
            }
            if (list.count < list.cap)
                reserve_particle_node(state.fire_store, state.fire_nodes);
            const auto& table = state.spray.flames;
            const auto total =
                static_cast<size_t>(table.small.count + table.medium.count + table.large.count);
            effects::DamageFlamePools pools{
                {table.small, table.medium, table.large},
                {table.sequences, total},
                effects::ParticleSequences(state.animations)
            };
            effects::render_spawn_spray_variants(
                list,
                store,
                state.runtime_seed,
                count,
                {origin.x, origin.y, origin.z},
                static_cast<uint32_t>(size),
                pools
            );
        };
    effects::render_emit_damage_flame(point, variant, model, fire, hooks);
}

void draw_flame(Setup& state, const KingdomsShot& shot) {
    struct Segment {
        Setup& active;
        const KingdomsShot& shot;
        oa_ref32 holder{};
    } segment{state, shot};

    sim::map::SegmentEnds ends{};
    ends.hud = {shot.live_x, shot.live_y, shot.live_z};
    std::memcpy(&ends.first, shot.block_after_live, sizeof ends.first);
    ends.second = {shot.pos_a, shot.pos_b, shot.pos_c};
    sim::map::SegmentHooks draw{};
    draw.context = &segment;
    draw.endpoint_visible = [](void* context, const sim::map::CellPoint& point) -> int32_t {
        auto& active = static_cast<Segment*>(context)->active;
        return present::view::console_test_point_in_view(active.game, point);
    };
    draw.hud_key = [](void* context, const sim::map::SegmentMark*) -> int32_t {
        auto& source = *static_cast<Segment*>(context);
        const auto& visible = source.active.battle.sight.effect_hooks;
        return visible.sprite(
            visible.context, std::as_bytes(std::span{source.shot.weapon_art_state})
        );
    };
    draw.draw_hud = [](void* context,
                       int32_t slot,
                       int32_t x,
                       int32_t y,
                       int32_t shadow,
                       int32_t fade,
                       int32_t alpha) {
        auto& source = *static_cast<Segment*>(context);
        const auto& visible = source.active.battle.sight.effect_hooks;
        visible.draw_sprite(
            visible.context, slot, x, y, shadow, fade, alpha, source.shot.live_y >> 16
        );
    };
    draw.begin_scene = [](void* context) {
        auto& source = *static_cast<Segment*>(context);
        const auto& h = source.active.battle.hooks;
        source.holder = h.holder(h.context);
    };
    draw.device = [](void* context) -> void* {
        auto& source = *static_cast<Segment*>(context);
        const auto& h = source.active.battle.hooks;
        (void)h.acquire(h.context, source.holder);
        return &source.active.software->backend;
    };
    draw.begin_pass = [](void* context, int32_t mode) {
        static_cast<Segment*>(context)->active.software->backend.set_state(mode);
    };
    draw.draw_object = [](void* context) {
        auto& source = *static_cast<Segment*>(context);
        auto& active = source.active;
        effects::render_draw_flame_frames(
            flame_emitter(active, source.shot.object_a).list,
            active.flame_store.nodes,
            particle_view(active),
            particle_device(active)
        );
    };
    draw.end_scene = [](void* context) {
        auto& source = *static_cast<Segment*>(context);
        const auto& h = source.active.battle.hooks;
        h.release(h.context, source.holder);
    };
    const auto* spell = sim::combat::weapon_from(state.shot_env.weapons, shot.weapon);
    sim::map::map_draw_segment_if_visible(
        state.game,
        ends,
        state.rules,
        state.sight_words,
        state.los.at(state.game.periodic_seat),
        spell->weapon_art != 0,
        nullptr,
        draw
    );
}

oa_ref32 animation(Setup& state, const char* file, const char* name) {
    const auto archive = state.animations.open_taf(*state.catalogue.files, file);
    return state.animations.find(archive, name);
}

void bind_wave_pictures(Setup& state, defs::WeaponAssets& assets) {
    auto& remote = assets.remote;
    if (!assets.shot_art.empty())
        remote.shot_art = animation(state, assets.shot_art.c_str(), assets.shot_art.c_str());
    if (remote.radius_begin || assets.radius_art.empty())
        return;
    const auto next = [&] {
        return static_cast<oa_ref32>(1 + state.wave_pictures.size() * sizeof(oa_ref32));
    };
    remote.radius_begin = next();
    for (const auto& name : assets.radius_art)
        state.wave_pictures.push_back(animation(state, name.c_str(), name.c_str()));
    remote.radius_end = next();
    remote.radius_cap = remote.radius_end;
}

std::optional<sim::combat::WaveImpact> wave_impact(defs::BehaviorKind kind) {
    using enum defs::BehaviorKind;
    using sim::combat::WaveImpact;
    switch (kind) {
    case remote_other:
        return WaveImpact::strike;
    case earthquake:
        return WaveImpact::earthquake;
    case remote_mind:
        return WaveImpact::convert;
    case remote_frozen:
        return WaveImpact::freeze;
    default:
        return std::nullopt;
    }
}

sim::combat::BeamHooks beam_area(Setup& state) {
    sim::combat::BeamHooks hooks{};
    hooks.context = &state;
    hooks.storage = state.bolt_targets;
    hooks.visit = [](void* owner,
                     const sim::map::CellPoint& point,
                     int32_t radius,
                     void (*accept)(void*, const KingdomsUnit&),
                     void* data) {
        struct Visit {
            void (*call)(void*, const KingdomsUnit&){};
            void* context{};
        } visit{accept, data};
        sim::map::sim_visit_area(
            point,
            radius,
            match(owner).env.map,
            [](void* context, KingdomsUnit& unit) {
                const auto& op = *static_cast<Visit*>(context);
                op.call(op.context, unit);
            },
            &visit
        );
    };
    return hooks;
}

namespace {

/// Finds the picture's own copy of an area bolt, which keeps the target it is
/// drawn to from one picture to the next.
KingdomsShot& drawn_area_bolt(Setup& state, const KingdomsShot& shot) {
    auto& kept = state.drawn_bolts;
    const auto same = [](const KingdomsShot& a, const KingdomsShot& b) {
        return a.owner == b.owner && a.weapon == b.weapon && a.ready_tick == b.ready_tick;
    };
    const auto found =
        std::ranges::find_if(kept, [&](const KingdomsShot& bolt) { return same(bolt, shot); });
    if (found != kept.end())
        return *found;
    const auto flying = std::span{state.shots.shots}.first(static_cast<size_t>(state.shots.count));
    std::erase_if(kept, [&](const KingdomsShot& bolt) {
        return std::ranges::none_of(flying, [&](const KingdomsShot& live) {
            return same(bolt, live);
        });
    });
    return kept.emplace_back(shot);
}

} // namespace

void draw_bolt(Setup& state, const defs::WeaponAssets& assets, const KingdomsShot& shot) {
    auto* owner = &state;
    const auto* caster = sim::combat::unit_from(state.shot_env.units, shot.owner);
    if (!caster)
        records::not_implemented("lightning caster");
    const auto& frame = state.software->frame;
    // A bolt's jagged line, and the target an area bolt is drawn to, are
    // rolled once per drawn frame, so they use the picture's stream.
    auto drawn = state.shot_env;
    drawn.random_state = &state.picture_seed;
    effects::LightningDraw bolt{drawn};
    bolt.clip = {frame.clip_left(), frame.clip_top(), frame.clip_right(), frame.clip_bottom()};
    bolt.width = frame.width();
    bolt.height = frame.height();
    // Two signed whole coordinates, half the height and a quarter of the short axis.
    constexpr size_t reach = 65535 + 32767 + 65535 / 4;
    state.bolt_points.resize(reach + 1);
    bolt.points = state.bolt_points;
    bolt.lines.context = owner;
    bolt.lines.visible = state.battle.sight.effect_hooks.on_screen;
    bolt.lines.draw = state.software->drawing();
    bolt.lines.state = [](void* context, oa_ref32 device, uint32_t mode, uint32_t value) {
        const auto draw = match(context).software->drawing();
        draw.bind(draw.context, device, static_cast<int32_t>(mode), value);
    };
    bolt.lines.submit = [](void* context,
                           oa_ref32 device,
                           uint32_t primitive,
                           std::span<const present::core::HandlerVertex> vertices) {
        auto& display = *match(context).software;
        const auto kind = static_cast<int32_t>(primitive);
        // A step of a bolt joins the frame's record as one, which every
        // renderer draws alike. Anything else stays the lines it is.
        if (display.recording &&
            present::scene::record_bolt_step(
                display.world, kind, vertices, display.places_of(vertices.size())
            )) {
            display.placed.clear();
            return;
        }
        const auto draw = display.drawing();
        draw.lines(draw.context, device, kind, vertices);
    };
    // The shot's own picture is an effect's, as the bolt's lines are.
    bolt.sprites = effect_pictures(state);
    bolt.hooks.subdivide = [](void*,
                              std::span<present::core::PicturePoint> points,
                              int32_t first,
                              int32_t last,
                              int32_t amplitude,
                              uint32_t& seed) {
        effects::render_subdivide_lightning(points, first, last, amplitude, seed);
    };
    const auto& calls = state.announcements;
    bolt.pieces = match_model(owner, caster->script_machine).drawn_table();
    bolt.scripts = calls.scripts;
    bolt.settings = &state.rules;
    bolt.sight_grid = state.sight.buffers.grid;
    bolt.seat_sight = state.los.at(state.game.periodic_seat).data();

    // Drawing notes where a bolt starts and ends in the shot. The battle's own
    // record keeps what the battle put there.
    if (assets.kind == defs::BehaviorKind::lightning) {
        auto shown = shot;
        return effects::render_draw_textured_beam(assets.lightning, shown, bolt);
    }
    bolt.area = beam_area(state);
    auto& shown = drawn_area_bolt(state, shot);
    if (assets.kind == defs::BehaviorKind::remote_mind)
        return effects::render_draw_mind_control_lightning(assets.bolt, shown, bolt);
    effects::render_draw_freeze_lightning(assets.bolt, shown, bolt);
}

void step_viewed_shots(Setup& state) {
    sim::combat::FlightHooks shots{};
    shots.context = &state;
    shots.step = [](void* owner, oa_ref32 behavior, KingdomsShot& shot) {
        auto& active = match(owner);
        const auto kind = active.walk_state.spell_kind(behavior);
        if (kind == defs::BehaviorKind::wandering && active.game.sim_tick >= shot.ready_tick) {
            const auto ground = sim::map::map_ground_height(
                active.game, active.env.plots, {shot.live_x, shot.live_y, shot.live_z}
            );
            shot.live_y = static_cast<int32_t>(static_cast<uint32_t>(ground) << 16);
        }
        if (kind != defs::BehaviorKind::lightning)
            return;
        const auto* caster = sim::combat::unit_from(active.shot_env.units, shot.owner);
        if (!caster)
            records::not_implemented("lightning caster");
        effects::LightningDraw bolt{active.shot_env};
        bolt.pieces = active.announcements.calls.pieces(owner, *caster);
        bolt.scripts = active.announcements.scripts;
        (void)effects::start_beam_at_muzzle(shot, bolt);
    };
    sim::combat::sim_step_idle_shots(state.shot_env, shots);
}

void launch_hail(
    Setup& state,
    const KingdomsHailBehavior& hail,
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const sim::combat::LaunchSite& site
) {
    auto& pool = state.hail_sprays;
    const auto free = std::find(pool.begin(), pool.end(), nullptr);
    if (free == pool.end())
        records::not_implemented("hail emitter capacity");
    const auto ref = hail_base(state) + static_cast<oa_ref32>(free - pool.begin() + 1);

    struct Launch {
        Setup& state;
        const sim::combat::LaunchSite& site;
    } launch{state, site};

    sim::combat::HailHooks actions{};
    actions.context = &launch;
    actions.launch = [](void* owner,
                        const KingdomsHailBehavior&,
                        KingdomsShot& current,
                        const KingdomsUnit& caster,
                        const KingdomsWeaponSlot&) {
        auto& start = *static_cast<Launch*>(owner);
        sim::combat::sim_launch_remote_shot(
            current, caster, start.site, start.state.shot_env, start.state.shot_hooks.flight
        );
    };
    sim::combat::HailEmitter ring{};
    sim::combat::HailNode head{};
    sim::combat::sim_attach_hail_emitter(
        hail,
        shot,
        unit,
        slot,
        {&ring, &head, ref, 1, static_cast<oa_ref32>(ModelEmitter::hail)},
        state.game,
        actions
    );
    *free = std::make_unique<HailSpray>();
    auto& spray = **free;
    spray.emitter = std::bit_cast<effects::ParticleEmitter>(ring);
    spray.nodes.resize(ring.limit + 1u);
    spray.recycled.resize(ring.limit);
    spray.nodes.front().next = head.next;
    spray.nodes.front().previous = head.previous;
    spray.store = {ring.head, spray.nodes, 1, spray.recycled, 0};
}

void bind_hail(Setup& setup) {
    auto& hooks = setup.shot_hooks.hail;
    hooks.context = &setup;
    hooks.burst = [](void* owner,
                     oa_ref32 child,
                     int32_t count,
                     const sim::map::CellPoint& point,
                     oa_ref32 art,
                     int32_t explosion,
                     int32_t delay) {
        auto& state = match(owner);
        auto& spray = hail_spray(state, child);
        effects::render_spawn_velocity_burst(
            spray.emitter,
            spray.store,
            static_cast<uint32_t>(count),
            point,
            {art, state.animations.sequence(art)},
            explosion,
            delay,
            state.game
        );
    };
    hooks.reap = [](void* owner, oa_ref32 child) -> uint8_t {
        auto& state = match(owner);
        auto& spray = hail_spray(state, child);
        effects::ParticleHooks particles{};
        particles.context = owner;
        particles.smoke = [](void* context,
                             oa_ref32 ref,
                             uint32_t count,
                             const sim::map::CellPoint& point,
                             int32_t period,
                             uint8_t kind,
                             uint8_t steam) {
            auto& active = match(context);
            if (!ref || ref != active.spray.smoke)
                records::not_implemented("hail smoke");
            spawn_shared_smoke(active, count, point, period, kind, steam);
        };
        return oa::sim::particles_shared::walk_particles(
            spray, [&](effects::HailParticle& particle) {
                const auto* frames = state.animations.sequence(particle.animation.sequence);
                if (!frames)
                    records::not_implemented("hail animation");
                return !effects::render_step_particle_gravity(
                    particle, state.world_effects, state.plots, *frames, state.spray, particles
                );
            }
        );
    };
    hooks.draw = [](void* owner, oa_ref32 child) {
        auto& state = match(owner);
        const auto& spray = hail_spray(state, child);
        effects::render_draw_list_frames(
            std::bit_cast<effects::ParticleChain>(spray.emitter),
            spray.store,
            particle_view(state),
            particle_device(state)
        );
    };
}

void start_animation(Setup& state, KingdomsFeatureCursor& cursor, oa_ref32 art, int32_t frame) {
    const auto* sequence = state.animations.sequence(art);
    if (!sequence)
        records::not_implemented("spell animation");
    present::core::render_bind_frame_sequence(cursor, art, *sequence, frame);
}

void bind_model_effects(Setup& setup) {
    setup.game.fx_steam = animation(setup, "steam", "steam");
    const auto smoke =
        setup.animations.open_gaf(*setup.catalogue.files, "smoke", setup.game.fx_pcx);
    setup.game.fx_smoke = setup.animations.find(smoke, "smoke01");
    setup.game.fx_bigsmoke = animation(setup, "bigsmoke", "bigsmoke");
    // Side data names each picture by file and frame. The particle pool uses
    // the animation directory shared with models and map features.
    for (int32_t i = 0; i < setup.game.side_count; ++i) {
        auto& side = setup.game.sides[i];
        const auto& assets = setup.sides.assets[i];
        if (side.logo) {
            const auto file = setup.animations.open_gaf(
                *setup.catalogue.files, assets.logo.file, setup.game.colorlogos_pcx
            );
            side.logo = setup.animations.find(file, assets.logo.frame);
        }
        if (side.build_sparkle)
            side.build_sparkle =
                animation(setup, assets.build_sparkle.file, assets.build_sparkle.frame);
        if (side.resurrect_sparkle)
            side.resurrect_sparkle =
                animation(setup, assets.resurrect.file, assets.resurrect.frame);
        if (side.nimbus) {
            side.nimbus = animation(setup, assets.nimbus, assets.nimbus);
            // The ring round a caster turns once a cast, whatever its file says.
            if (auto* flags = setup.animations.repeat_flags(side.nimbus))
                set_feature_mode(*flags, 0);
        }
    }
    auto& store = setup.energy;
    store.nodes.context = &setup;
    store.nodes.resolve = [](void* owner, oa_ref32 link) -> effects::EnergyNode& {
        auto& state = match(owner);
        if (link <= Setup::model_count)
            return state.build_slots.at(link - 1).links;
        return state.sparks.at(link - Setup::model_count - 1);
    };
    // The model and its emitter hold the same one-based unit slot. The model of a
    // feature holds the unit that stands in for whichever feature was drawn last.
    store.units.context = &setup;
    store.units.resolve = [](void* owner, oa_ref32 ref) -> const KingdomsUnit& {
        const auto& state = match(owner);
        return ref == state.game.feature_unit ? state.map_features.feature_unit.unit
                                              : state.slots.at(ref - 1);
    };
    store.pictures = setup.world_effects.pictures;
    setup.walk_state.energy = &store;
    setup.walk_state.construction = setup.build_slots;
    setup.walk.step_emitter = [](void* context, oa_ref32 link) {
        auto& state = *static_cast<MatchWalk*>(context);
        if (link > spray_base) {
            (void)step_spray(match(state.env.calls.context), link);
            return;
        }
        if (link > smoke_base) {
            auto& active = match(state.env.calls.context);
            (void)advance_smoke(active, attached_smoke(active, link).emitters);
            return;
        }
        if (link > fire_base) {
            auto& active = match(state.env.calls.context);
            auto& fire = model_fire(active, link);
            (void)effects::render_step_damage_flames(
                fire.emitter, active.fire_store, effects::ParticleSequences(state.animations)
            );
            return;
        }
        if (link > Setup::model_count) {
            model_wake(match(state.env.calls.context), link).advance(state.env.map);
            return;
        }
        if (!link || link > state.construction.size())
            records::not_implemented("unit emitter slot");
        auto& build = state.construction[link - 1];
        if (build.reference != link ||
            build.emitter.methods != static_cast<oa_ref32>(ModelEmitter::construction))
            records::not_implemented("unit emitter method");
        (void)effects::render_step_build_energy_freelist(build.emitter, *state.energy);
    };
}

void draw_effect(
    Setup& state,
    const formats::gaf::Frame* frame,
    present::core::PicturePoint at,
    int32_t elevation,
    uint8_t shadow,
    int32_t fade,
    uint32_t alpha,
    bool attached
) {
    draw_world_frame(state, frame, {at, shadow, fade, alpha, elevation, attached, true, true});
}

present::view::SpriteHooks effect_pictures(Setup& state) {
    auto pictures = state.world_effects.pictures;
    pictures.draw = [](void* owner,
                       const formats::gaf::Frame* frame,
                       int32_t x,
                       int32_t y,
                       uint8_t shadow,
                       int32_t fade,
                       uint32_t alpha) {
        present::scene::SpriteRequest request{{x, y}, shadow, fade, alpha};
        request.effect = true;
        draw_world_frame(match(owner), frame, request);
    };
    pictures.standing =
        [](void* owner, const formats::gaf::Frame* frame, int32_t x, int32_t y, int32_t elevation) {
            present::scene::SpriteRequest request{.at = {x, y}, .elevation = elevation};
            request.effect = true;
            draw_world_frame(match(owner), frame, request);
        };
    return pictures;
}

effects::ParticleView particle_view(Setup& state) {
    const auto& box = drawn_area(state);
    return {state.game, {box.x1, box.y1, box.x2, box.y2}, effect_pictures(state)};
}

effects::ParticleDrawHooks particle_device(const Setup& state) {
    const auto& hooks = state.battle.hooks;
    return {hooks.context, hooks.holder, hooks.acquire, hooks.release};
}

effects::PointPlaces point_places(Setup& state) {
    // A picture that was placed and then not drawn leaves its place behind.
    state.software->placed.clear();
    return {&state, [](void* owner, const sim::map::CellPoint& position) {
                match(owner).software->placed.push_back({position.x, position.y, position.z});
            }};
}

} // namespace match_calls

} // namespace oa::kingdoms::app

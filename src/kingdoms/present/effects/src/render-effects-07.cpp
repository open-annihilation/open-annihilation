// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Model emitters, particle drawing and lightning.

#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/effects/render_effects_07.hpp"

#include "oa/base/geometry/camera.hpp"
#include "oa/base/rand15.hpp"
#include "oa/sim/particles_shared/emit_sfx.hpp"
#include "oa/kingdoms/present/effects.hpp"

#include <cstdlib>

namespace oa::kingdoms::present::effects {
namespace {

constexpr uint32_t smoke_limit = 10;
constexpr uint32_t single_particle = 1;
constexpr int32_t default_hold = 0;
constexpr uint32_t point_list = 1;
constexpr uint32_t point_state = 1;
constexpr uint32_t state_off = 0;
constexpr int world_fraction_bits = 16;
constexpr int owner_tag_shift = 24;

using core::require_hook;

/// Starts an empty list with both links pointing back to the sentinel.
void start_list(
    ParticleChain& list, ParticleLinks& sentinel, oa_ref32 head, oa_ref32 operations, uint32_t limit
) {
    sentinel = {head, head};
    list.sentinel = head;
    list.count = 0;
    list.cap = limit;
    list.calls = operations;
}

/// Attach the list once. Later pieces append to the same model emitter.
void attach_list(oa_ref32& link, EmitterSlot<ParticleChain>& slot, uint32_t limit) {
    if (link)
        return;
    if (slot.reference)
        start_list(slot.emitter, slot.sentinel, slot.head, slot.operations, limit);
    link = slot.reference;
}

/// Selects the shared smoke or the model's own ten-puff list.
void emit_puff(
    const KingdomsPoint& point,
    KingdomsModelObject* owner,
    SmokeStorage& storage,
    const ParticleSpawnHooks& hooks,
    bool dark,
    bool steam
) {
    oa_ref32 emitter = storage.shared;
    if (owner) {
        attach_list(owner->smoke_emitter, storage.slot, smoke_limit);
        emitter = owner->smoke_emitter;
    }
    require_hook(hooks.smoke, "render_spawn_smoke", not_implemented)(
        hooks.context, emitter, single_particle, point, default_hold, dark, steam
    );
}

/// Acquires the current draw holder and returns its device.
oa_ref32 enter_draw(const ParticleDrawHooks& hooks) {
    const auto holder = require_hook(hooks.holder, "draw holder", not_implemented)(hooks.context);
    return require_hook(hooks.enter, "enter draw", not_implemented)(hooks.context, holder);
}

/// Looks up the holder again at the end of a draw.
void leave_draw(const ParticleDrawHooks& hooks) {
    const auto holder = require_hook(hooks.holder, "draw holder", not_implemented)(hooks.context);
    require_hook(hooks.leave, "leave draw", not_implemented)(hooks.context, holder);
}

/// Walks the live nodes in link order. Projection and clipping belong to the sprite draw.
template <class Particle, class Draw>
void draw_sprites(
    const ParticleChain& emitter,
    std::span<const ParticleNode<Particle>> nodes,
    const ParticleDrawHooks& hooks,
    Draw draw
) {
    enter_draw(hooks);
    const auto node = [&](oa_ref32 slot) -> const ParticleNode<Particle>& {
        if (!slot || slot > nodes.size())
            not_implemented("particle list");
        return nodes[slot - 1];
    };
    for (auto i = node(emitter.sentinel).next; i != emitter.sentinel; i = node(i).next)
        draw(node(i).particle);
    leave_draw(hooks);
}

using Coordinates = std::array<int32_t, 3>;

struct PieceEvent {
    enum class Kind { thrust_flame, wake, white_smoke, black_smoke, sub_bubbles };
    Kind kind{};
    uint32_t unit{};
    uint32_t piece{};
    uint32_t code{};
    int32_t flags{};
    Coordinates first{};
    Coordinates second{};
};

struct PieceSource {
    Coordinates position{};
};

struct PieceSlot {
    PieceSource* unit{};
    uint32_t unit_index{};
};

KingdomsPoint point(const Coordinates& p) {
    return {p[0], p[1], p[2]};
}

Coordinates coordinates(const KingdomsPoint& p) {
    return {p.x, p.y, p.z};
}

/// Adapts the live model and its emitters to the shared piece dispatcher.
struct PieceEffects {
    const KingdomsGame& game;
    const KingdomsUnit& actor;
    KingdomsModelObject& model;
    uint32_t index{};
    const PieceEffectHooks& hooks;
    const KingdomsModelPiece* piece{};
    const KingdomsPoint* ends{};

    bool visible(const PieceSlot&) const {
        if (game.periodic_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
            not_implemented("piece viewer");
        return require_hook(hooks.visible, "piece sight", not_implemented)(
                   hooks.context, game.players[game.periodic_seat], actor
               ) != 0;
    }

    void refresh_transform(PieceSlot& slot) {
        piece = &require_hook(hooks.transform, "piece transform", not_implemented)(
            hooks.context, actor, index
        );
        slot.unit->position = {actor.pos_x, actor.pos_y, actor.pos_z};
    }

    Coordinates piece_origin(const PieceSlot&, uint32_t) const {
        return coordinates(piece->centre);
    }

    Coordinates piece_start(const PieceSlot&, uint32_t) {
        ends = require_hook(hooks.vertices, "piece vertices", not_implemented)(
            hooks.context, piece->vertices
        );
        if (!ends)
            not_implemented("piece endpoints");
        return coordinates(ends[0]);
    }

    Coordinates piece_end(const PieceSlot&, uint32_t) const { return coordinates(ends[1]); }

    int32_t sea_level_fixed() const { return static_cast<int32_t>(game.sea_level) << 16; }

    void effect(const PieceEvent& event) const {
        const auto a = point(event.first);
        const auto b = point(event.second);
        switch (event.kind) {
        case PieceEvent::Kind::thrust_flame:
            require_hook(hooks.flame, "piece flame", not_implemented)(
                hooks.context, a, b, 1, event.flags, 7
            );
            break;
        case PieceEvent::Kind::wake:
            require_hook(hooks.wake, "piece wake", not_implemented)(
                hooks.context, a, b, event.flags, model
            );
            break;
        case PieceEvent::Kind::white_smoke:
            require_hook(hooks.smoke, "piece smoke", not_implemented)(hooks.context, a, model);
            break;
        case PieceEvent::Kind::black_smoke:
            require_hook(hooks.dark, "piece dark smoke", not_implemented)(hooks.context, a, model);
            break;
        case PieceEvent::Kind::sub_bubbles:
            require_hook(hooks.bubbles, "piece bubbles", not_implemented)(
                hooks.context, a, b, 8, 7
            );
            break;
        }
    }

    void other_effect(const PieceSlot&, const PieceEvent& event) const {
        const auto a = point(event.first);
        switch (event.code) {
        case 0x104:
        case 0x105:
        case 0x106:
            require_hook(hooks.damage, "piece damage flame", not_implemented)(
                hooks.context, a, static_cast<int32_t>(event.code - 0x104u), model
            );
            break;
        case 0x107:
        case 0x108:
            require_hook(hooks.picture, "piece picture", not_implemented)(
                hooks.context, a, event.code == 0x107 ? game.fx_purpledeath_b : game.fx_pillar
            );
            break;
        case 0x109:
            require_hook(hooks.steam, "piece steam", not_implemented)(hooks.context, a, model);
            break;
        default:
            break;
        }
    }
};

} // namespace

void render_emit_piece_fx(
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    KingdomsModelObject& model,
    uint32_t piece,
    int32_t code,
    const PieceEffectHooks& hooks
) {
    PieceSource source{};
    PieceSlot slot{&source, unit.slot_index};
    PieceEffects effects{game, unit, model, piece, hooks};
    oa::sim::particles_shared::emit_sfx<PieceEvent>(effects, effects, slot, piece, code);
}

void render_make_fx_list(
    const KingdomsPoint& from,
    const KingdomsPoint& to,
    int32_t life,
    KingdomsModelObject& owner,
    WakeStorage& storage,
    const ParticleSpawnHooks& hooks
) {
    if (!owner.wake_emitter) {
        auto& slot = storage.slot;
        if (slot.reference) {
            auto& wake = slot.emitter;
            start_list(
                wake.list,
                slot.sentinel,
                slot.head,
                slot.operations,
                static_cast<uint32_t>(storage.vertices.size())
            );
            wake.owner_tag = static_cast<uint8_t>(storage.owner >> owner_tag_shift);
            wake.begin = storage.buffer;
            wake.end = storage.buffer;
            wake.capacity_end = storage.buffer + static_cast<uint32_t>(sizeof(storage.vertices));
        }
        owner.wake_emitter = slot.reference;
    }
    require_hook(hooks.wake, "render_spawn_nodes_along_segment", not_implemented)(
        hooks.context, owner.wake_emitter, single_particle, from, to, life
    );
}

void render_submerged_bubbles(const KingdomsPoint&, const KingdomsPoint&, int32_t, int32_t) {
}

void render_attach_flame(
    KingdomsShot& shot, const KingdomsFlameWeapon& behavior, EmitterSlot<FlameEmitter>& slot
) {
    constexpr uint32_t flame_limit = 500;
    shot.next_tick = shot.ready_tick + static_cast<uint32_t>(behavior.emit_time);
    if (slot.reference) {
        start_list(slot.emitter.list, slot.sentinel, slot.head, slot.operations, flame_limit);
        slot.emitter.kind = behavior.kind;
    }
    shot.object_a = slot.reference;
}

void render_emit_damage_flame(
    const KingdomsPoint& point,
    int32_t variant,
    KingdomsModelObject& owner,
    EmitterSlot<ParticleChain>& slot,
    const ParticleSpawnHooks& hooks
) {
    constexpr uint32_t flame_limit = 40;
    attach_list(owner.damage_flame_emitter, slot, flame_limit);
    require_hook(hooks.damage, "render_spawn_spray_variants", not_implemented)(
        hooks.context, owner.damage_flame_emitter, single_particle, point, variant
    );
}

void render_construct_particle_emitter(
    const KingdomsPoint& point,
    KingdomsModelObject* owner,
    SmokeStorage& storage,
    const ParticleSpawnHooks& hooks
) {
    emit_puff(point, owner, storage, hooks, false, false);
}

void render_emit_dark_smoke(
    const KingdomsPoint& point,
    KingdomsModelObject* owner,
    SmokeStorage& storage,
    const ParticleSpawnHooks& hooks
) {
    emit_puff(point, owner, storage, hooks, true, false);
}

void render_emit_steam(
    const KingdomsPoint& point,
    KingdomsModelObject* owner,
    SmokeStorage& storage,
    const ParticleSpawnHooks& hooks
) {
    emit_puff(point, owner, storage, hooks, false, true);
}

void render_submit_point_batch(
    WakeStorage& storage,
    std::span<sim::map::SprayNode> nodes,
    const ParticleView& camera,
    const ParticleDrawHooks& hooks
) {
    const auto device = enter_draw(hooks);
    const auto& list = storage.slot.emitter.list;
    size_t count = 0;
    for (auto i = storage.slot.sentinel.next; i != list.sentinel; i = nodes[i].next) {
        auto& pixel = nodes[i].drop;
        view::ParticlePoint projected{};
        projected.position = {pixel.x, pixel.y, pixel.z};
        const bool visible = view::render_point_batch_visible(camera.game, camera.clip, projected);
        pixel.screen_x = projected.screen.x;
        pixel.screen_y = projected.screen.y;
        if (!visible)
            continue;
        if (count == storage.vertices.size())
            not_implemented("wake vertex list full");
        auto& v = storage.vertices[count++];
        v.x = static_cast<float>(pixel.screen_x);
        v.y = static_cast<float>(pixel.screen_y);
        v.depth = static_cast<float>(pixel.depth);
        v.reciprocal_w = 1.0f;
        v.colour = pixel.phase_value;
        v.u = 0.0f;
        v.v = 0.0f;
    }
    if (count) {
        require_hook(hooks.mode, "point state", not_implemented)(
            hooks.context, device, point_state, state_off
        );
        require_hook(hooks.submit, "point list", not_implemented)(
            hooks.context, device, point_list, {storage.vertices.data(), count}
        );
    }
    leave_draw(hooks);
}

void render_draw_sprite_list(
    const ParticleChain& emitter,
    std::span<const ParticleNode<DamageFlame>> nodes,
    const ParticleView& camera,
    const ParticleDrawHooks& hooks
) {
    draw_sprites(emitter, nodes, hooks, [&](const DamageFlame& p) {
        view::render_blit_world_sprite(
            camera.game, camera.clip, {p.position, p.cursor}, camera.sprites
        );
    });
}

void render_draw_flame_frames(
    const ParticleChain& emitter,
    std::span<const ParticleNode<FlameParticle>> nodes,
    const ParticleView& camera,
    const ParticleDrawHooks& hooks
) {
    draw_sprites(emitter, nodes, hooks, [&](const FlameParticle& flame) {
        render_draw_flame_sprite(camera.game, camera.clip, flame, camera.sprites);
    });
}

void render_draw_list_frames(
    const ParticleChain& emitter,
    const ParticleRange<HailParticle>& store,
    const ParticleView& camera,
    const ParticleDrawHooks& hooks
) {
    const auto node = [&](oa_ref32 ref) -> const ParticleNode<HailParticle>& {
        constexpr auto stride = sizeof(ParticleNode<HailParticle>);
        const uint32_t offset = ref - store.base;
        if (offset % stride || offset / stride >= store.nodes.size())
            not_implemented("hail particle list");
        return store.nodes[offset / stride];
    };
    enter_draw(hooks);
    for (auto i = node(emitter.sentinel).next; i != emitter.sentinel; i = node(i).next) {
        const auto& p = node(i).particle;
        view::render_blit_keyed_sprite(
            camera.game, camera.clip, {p.position, {}, p.animation}, camera.sprites
        );
    }
    leave_draw(hooks);
}

void render_draw_sequence_frames(
    const ParticleChain& emitter,
    std::span<const ParticleNode<CircleParticle>> nodes,
    const ParticleView& camera,
    const ParticleDrawHooks& hooks
) {
    draw_sprites(emitter, nodes, hooks, [&](const CircleParticle& p) {
        view::render_blit_timed_sprite(
            camera.game, camera.clip, {p.position, {}, p.sequence, p.life, p.total}, camera.sprites
        );
    });
}

void render_blit_particle_frame(
    const SteamPuff& puff,
    core::PictureSurface& target,
    int16_t view_x,
    int16_t view_y,
    const core::PictureAccess& access,
    const core::CursorDisplay& display,
    const SteamHooks& hooks
) {
    const auto y = static_cast<int16_t>(
        oa::base::geometry::whole_view_row(puff.position.y, puff.position.z, view_y)
    );
    const auto x = static_cast<int16_t>((puff.position.x >> world_fraction_bits) - view_x);
    const auto* frame = require_hook(hooks.frame, "steam frame", not_implemented)(
        hooks.context, puff.sequence, puff.frame
    );
    if (!frame)
        not_implemented("missing steam frame");
    core::render_blit_frame(target, *frame, x, y, access, display);
}

void render_subdivide_lightning(
    std::span<core::PicturePoint> points,
    int32_t low,
    int32_t high,
    int32_t amplitude,
    uint32_t& seed
) {
    constexpr int32_t draw_range = oa::base::rand15::kRand15Max + 1;
    while (high - low > 1) {
        const int32_t mid =
            static_cast<int32_t>(static_cast<uint32_t>(low) + static_cast<uint32_t>(high)) / 2;
        const auto a = points[static_cast<size_t>(low)];
        const auto b = points[static_cast<size_t>(high)];
        // Sums and deltas wrap before signed division and comparison.
        const auto ax = static_cast<uint32_t>(a.x);
        const auto ay = static_cast<uint32_t>(a.y);
        const auto bx = static_cast<uint32_t>(b.x);
        const auto by = static_cast<uint32_t>(b.y);
        auto& centre = points[static_cast<size_t>(mid)];
        centre.x = static_cast<int32_t>(ax + bx) / 2;
        centre.y = static_cast<int32_t>(ay + by) / 2;
        const auto draw = static_cast<uint32_t>(oa::base::rand15::rand15_step(&seed));
        const auto product = static_cast<int32_t>(draw * static_cast<uint32_t>(amplitude) * 2u);
        const auto offset =
            static_cast<uint32_t>(product / draw_range) - static_cast<uint32_t>(amplitude);
        const auto dy = static_cast<int32_t>(by - ay);
        const auto magnitude = static_cast<int32_t>(std::abs(static_cast<int64_t>(dy)));
        if (static_cast<int32_t>(bx - ax) < magnitude)
            centre.x = static_cast<int32_t>(static_cast<uint32_t>(centre.x) + offset);
        else
            centre.y = static_cast<int32_t>(static_cast<uint32_t>(centre.y) + offset);
        if (amplitude > 1)
            --amplitude;
        if (mid - low > 1)
            render_subdivide_lightning(points, low, mid, amplitude, seed);
        low = mid;
    }
}

std::span<const std::string_view> not_implemented_render_effects_07() noexcept {
    return {};
}

} // namespace oa::kingdoms::present::effects

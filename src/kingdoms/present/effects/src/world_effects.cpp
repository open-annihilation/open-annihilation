// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/drawing_lock.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/effects.hpp"

#include "oa/present/model_pipeline.hpp"
#include "oa/sim/particle_steps.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/base/rand15.hpp"
#include "oa/base/geometry.hpp"
#include "oa/kingdoms/sim/features/picture_cursor.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>

namespace oa::kingdoms::present::effects {
using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_neg;
using oa::base::game_math::wrap_sub;

namespace {
namespace packed = oa::kingdoms::sim::features::picture;
namespace animation = oa::sim::sprite_animation;
namespace math = oa::base::game_math;

constexpr int32_t random_range = oa::base::rand15::kRand15Max + 1;
constexpr int32_t absent = -1;
constexpr int fraction_bits = 16;

using core::require_hook;

/// Resolves a playing cursor's picture.
const formats::gaf::Sequence* picture(oa_ref32 token, const PictureHooks& pictures) {
    if (!token)
        return nullptr;
    return &require_hook(pictures.sequence, "effect sequence", not_implemented)(
        pictures.context, token
    );
}

/// Binds a picture without disturbing the bytes between repeat and sequence.
void start(KingdomsFeatureCursor& cursor, oa_ref32 token, const PictureHooks& pictures) {
    packed::bind(cursor, picture(token, pictures), token);
}

/// Steps a packed cursor and clears a spent picture.
void advance(KingdomsFeatureCursor& cursor, const PictureHooks& pictures) {
    packed::step(cursor, picture(cursor.sequence, pictures));
}

/// Returns a sprite's slot to the match after crossing its two links.
oa_ref32 remove_sprite(WorldSprites& list, oa_ref32 slot) {
    const auto& sprite = list.nodes.at(slot);
    const auto next = sprite.next;
    list.nodes.at(sprite.previous).next = next;
    list.nodes.at(next).previous = sprite.previous;
    if (list.returned == list.available.size())
        not_implemented("world sprite free list full");
    list.available[list.returned++] = slot;
    --list.count;
    return next;
}

/// Tests the viewport first, then the viewing player's coverage.
bool in_sight(
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const sim::visibility::SightBuffers& sight,
    const CellPoint& position
) {
    if (!view::console_test_point_in_view(game, position))
        return false;
    const auto seat = game.periodic_seat;
    if (seat >= std::size(game.players))
        not_implemented("world sprite viewer");
    return sim::visibility::local_seat_sees_point(
        game.players[seat], position, settings, sight.grid, sight.los[seat], seat
    );
}

/// The script cache stores offsets from the first block header.
template <class Record>
Record& flying_record(EffectCacheBuffer& cache, oa_ref32 slot) {
    if (slot < sizeof(cache.first) || slot > sizeof(cache) - sizeof(Record))
        not_implemented("flying piece cache reference");
    return *reinterpret_cast<Record*>(cache.remaining.data() + (slot - sizeof(cache.first)));
}

} // namespace

void render_append_world_sprite(
    WorldSprites& list, const CellPoint& position, oa_ref32 sequence, const PictureHooks& pictures
) {
    if (!sequence)
        return;
    view::WorldSprite sprite{position, {}};
    start(sprite.cursor, sequence, pictures);
    if (!list.returned)
        not_implemented("world sprite store");
    const auto slot = list.available[--list.returned];
    auto& head = list.nodes.at(list.head);
    list.nodes.at(slot) = {list.head, head.previous, sprite};
    list.nodes.at(head.previous).next = slot;
    head.previous = slot;
    ++list.count;
}

void render_clear_effects_while_loading(WorldSprites& list) {
    const auto head = list.head;
    auto slot = list.nodes.at(head).next;
    while (slot != head)
        slot = remove_sprite(list, slot);
}

void render_clear_effects_on_leave(WorldSprites& list) {
    render_clear_effects_while_loading(list);
}

void gui_draw_visible_effect_nodes(
    const WorldSprites& list,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const sim::visibility::SightBuffers& sight,
    const PictureHooks& pictures
) {
    auto slot = list.nodes.at(list.head).next;
    while (slot != list.head) {
        const auto& node = list.nodes.at(slot);
        if (in_sight(game, settings, sight, node.sprite.position))
            view::draw_visible_sprite(game, node.sprite, pictures);
        slot = node.next;
    }
}

sim::script::calls::FlyingBlock& EffectStorage::flying_block(oa_ref32 machine) {
    using sim::script::calls::FlyingBlock;
    const auto offset = machine - cache_base;
    if (machine < cache_base || offset < offsetof(FlyingBlock, machine))
        not_implemented("flying model reference");
    return flying_record<FlyingBlock>(
        cache, static_cast<oa_ref32>(offset - offsetof(FlyingBlock, machine))
    );
}

WorldEffect& EffectStorage::effect(oa_ref32 slot) {
    const auto offset = slot - pool_base;
    if (offset >= sizeof(pool.effects.nodes) || offset % sizeof(WorldEffect))
        not_implemented("world effect slot");
    return pool.effects.nodes[offset / sizeof(WorldEffect)];
}

void render_draw_flying_pieces(
    EffectStorage& storage,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const sim::visibility::SightBuffers& sight,
    const FlyingDraw& draw
) {
    using sim::script::calls::FlyingBlock;
    auto& unit = storage.pool.preview;
    for (auto slot : storage.pool.slots) {
        if (!slot)
            continue;
        auto& block = flying_record<FlyingBlock>(storage.cache, slot);
        const auto& flight = block.request;
        if (!in_sight(game, settings, sight, flight.position))
            continue;
        const auto& piece = flying_record<KingdomsModelPiece>(storage.cache, flight.piece);
        unit.script_machine = storage.cache_base + slot + offsetof(FlyingBlock, machine);
        unit.def = flight.definition;
        unit.seat_byte = static_cast<uint8_t>(flight.seat);
        unit.pos_x = flight.position.x;
        unit.pos_y = flight.position.y;
        unit.pos_z = flight.position.z;
        unit.bank = static_cast<uint16_t>(piece.bank);
        unit.pitch = static_cast<uint16_t>(piece.pitch);
        unit.heading = static_cast<uint16_t>(piece.heading);
        block.machine.unit = storage.pool_base + offsetof(EffectPool, preview);
        block.machine.transform_dirty = 1;
        auto& root = flying_record<KingdomsModelPiece>(storage.cache, block.machine.root_piece);
        root.transform_stamp = 0;
        if (root.flags & 2)
            block.machine.draw_count = 0;
        require_hook(draw.paint, "render_draw_unit_models", not_implemented)(
            draw.context, unit, block
        );
    }
}

void render_advance_effect_nodes(WorldSprites& list, const PictureHooks& pictures) {
    auto slot = list.nodes.at(list.head).next;
    while (slot != list.head) {
        auto& node = list.nodes.at(slot);
        advance(node.sprite.cursor, pictures);
        slot = node.sprite.cursor.sequence ? node.next : remove_sprite(list, slot);
    }
}

void render_tick_anim_plays(
    const KingdomsGame& game,
    EffectRecords<const oa_ref32> slots,
    EffectRecords<KingdomsFeatureCursor> cursors,
    const PictureHooks& pictures
) {
    const std::size_t plays =
        game.anim_play_count > 0 ? static_cast<std::size_t>(game.anim_play_count) : 0;
    oa::present::model_pipeline::step_cursors_last_first(plays, [&](std::size_t place) {
        const auto ref = game.anim_play_list +
                         static_cast<uint32_t>(place) * static_cast<uint32_t>(sizeof(oa_ref32));
        advance(cursors.at(slots.at(ref)), pictures);
    });
}

EffectPool& render_init_effect_pool(EffectStorage& storage) {
    auto& pool = storage.pool;
    pool.held = 0;
    auto slot = storage.pool_base;
    for (auto& node : pool.effects.nodes) {
        slot += sizeof(WorldEffect);
        node.next = slot;
    }
    pool.effects.nodes[std::size(pool.effects.nodes) - 1].next = 0;
    pool.free_head = storage.pool_base;
    pool.effects.active = 0;
    pool.capacity = effect_cache_bytes;
    pool.storage = storage.cache_base;
    pool.cursor = static_cast<int32_t>(storage.cache_base);
    storage.cache.first = {0, effect_cache_bytes};
    for (size_t i = 0; i < std::size(pool.slots); ++i)
        pool.slots[i] = 0;
    pool.preview = {};
    return pool;
}

oa_ref32 render_pop_effect_freelist(EffectStorage& storage) {
    auto& pool = storage.pool;
    const auto slot = pool.free_head;
    if (!slot)
        return 0;
    auto& node = storage.effect(slot);
    pool.free_head = node.next;
    node.next = pool.effects.active;
    pool.effects.active = slot;
    return slot;
}

void render_free_explosion_classes(ExplosionClasses& classes) {
    for (int32_t i = 0; i < classes.count; ++i) {
        const auto& row = classes.rows[size_t(i)];
        const auto name = row.name;
        classes.names.erase(name);
        const auto sequences = row.sequences;
        classes.sequences.erase(sequences);
    }
    classes.rows.reset();
    classes.count = 0;
}

oa_ref32
render_random_explosion_sequence(const ExplosionClasses& classes, int32_t index, uint32_t& random) {
    const auto& row = classes.rows[size_t(index)];
    const auto draw = oa::base::rand15::rand15_step(&random);
    const auto choice = int64_t(draw) * row.child_count / random_range;
    const auto slot = row.sequences;
    const auto block = std::prev(classes.sequences.upper_bound(slot));
    const auto first = (slot - block->first) / sizeof(oa_ref32);
    return block->second[first + size_t(choice)];
}

void render_spawn_world_effect(
    EffectStorage& storage,
    WorldEffects& world,
    const CellPoint& position,
    int32_t kind,
    int32_t light
) {
    if (kind == absent && light == absent)
        return;
    const auto slot = render_pop_effect_freelist(storage);
    if (!slot)
        return;
    auto& node = storage.effect(slot);
    node.position = position;
    if (kind == absent)
        node.cursor.sequence = 0;
    else
        start(
            node.cursor,
            render_random_explosion_sequence(world.classes, kind, world.random),
            world.pictures
        );
    node.timed = 0;
    if (light >= 0) {
        node.light = light;
        node.start = world.game.sim_tick;
        node.timed = 1;
    }
    if ((position.y >> fraction_bits) > world.game.sea_level) {
        constexpr int32_t size = 7, duration = 15, layer = 9;
        require_hook(world.hooks.column, "smoke column", not_implemented)(
            world.hooks.context, position, size, duration, layer
        );
    }
}

void render_expire_effect_nodes(EffectStorage& storage, WorldEffects& world) {
    constexpr uint32_t light_ticks[] = {15, 22, 22};
    auto& pool = storage.pool;
    require_hook(world.hooks.settle, "settle flying pieces", not_implemented)(
        world.hooks.context, pool
    );
    oa_ref32 previous = 0;
    auto slot = pool.effects.active;
    while (slot) {
        auto& node = storage.effect(slot);
        if (node.cursor.sequence)
            advance(node.cursor, world.pictures);
        if (node.timed && world.game.sim_tick - node.start > light_ticks[node.light])
            node.timed = 0;
        const auto next = node.next;
        if (!node.cursor.sequence && !node.timed) {
            if (previous)
                storage.effect(previous).next = next;
            else
                pool.effects.active = next;
            node.next = pool.free_head;
            pool.free_head = slot;
        } else
            previous = slot;
        slot = next;
    }
}

void render_create_effect_manager(WorldEffects& world, std::unique_ptr<EffectStorage> storage) {
    if (storage)
        render_init_effect_pool(*storage);
    world.manager = std::move(storage);
}

void render_forward_spawn_effect(
    WorldEffects& world, const CellPoint& position, int32_t kind, int32_t light
) {
    render_spawn_world_effect(*world.manager, world, position, kind, light);
}

void render_draw_effect_list(
    const SmokeList& list, EffectRecords<const SmokeNode> nodes, const EffectDrawHooks& hooks
) {
    const core::DrawingLock lock(
        hooks.device, not_implemented, "draw holder", "acquire draw backend", "release draw backend"
    );
    auto slot = nodes.at(list.head).next;
    while (slot != list.head) {
        const auto& node = nodes.at(slot);
        require_hook(hooks.smoke, "render_draw_smoke_sprite", not_implemented)(
            hooks.context, node.sprite
        );
        slot = node.next;
    }
}

namespace {
/// Both model emitters unlink expired nodes from a circular list.
template <class Lookup, class Expired>
void recycle_particles(
    oa_ref32 head, uint32_t& count, oa_ref32& free_head, Lookup at, Expired expired
) {
    oa::sim::effect_particles::steps::walk(
        oa_ref32{at(head).next},
        head,
        [&](oa_ref32 link) { return at(link).next; },
        [&](oa_ref32 link) { return expired(at(link).particle); },
        [&](oa_ref32, oa_ref32 link, oa_ref32 next) {
            auto& node = at(link);
            const auto previous = node.previous;
            at(previous).next = next;
            at(next).previous = previous;
            node.next = free_head;
            free_head = link;
            --count;
        }
    );
}

/// Recycle the sentinel last, leaving the emitter detached.
template <class Lookup>
bool release_particles(
    oa_ref32& head, uint32_t& count, oa_ref32& free_head, Lookup at, uint8_t flags
) {
    recycle_particles(head, count, free_head, at, [](const auto&) { return true; });
    at(head).next = free_head;
    free_head = head;
    head = 0;
    count = 0;
    constexpr uint8_t release_storage = 1;
    return (flags & release_storage) != 0;
}

/// Both kinds of fire use one-based particle slots.
template <class Particle>
auto fire_nodes(ParticleStore<Particle>& store) {
    return [&store](oa_ref32 link) -> ParticleNode<Particle>& {
        if (!link || link > store.nodes.size())
            not_implemented("flame node");
        return store.nodes[link - 1];
    };
}
} // namespace

formats::gaf::Sequence tinted_sequence(const formats::gaf::Sequence& sequence, uint32_t colour) {
    constexpr uint32_t channel_mask = 0xff;
    const std::array<uint32_t, 3> hue{
        (colour >> 16) & channel_mask, (colour >> 8) & channel_mask, colour & channel_mask
    };
    const uint32_t strongest = std::ranges::max(hue);
    auto tinted = sequence;
    if (strongest == 0)
        return tinted;
    for (auto& frame : tinted.frames) {
        const bool four_bits = frame.pixel_format == formats::gaf::PixelFormat::argb4444;
        if (!four_bits && frame.pixel_format != formats::gaf::PixelFormat::argb1555)
            continue;
        const uint32_t bits = four_bits ? 4 : 5;
        const uint32_t mask = (1u << bits) - 1u;
        for (std::size_t at = 0; at + 1 < frame.pixels.size(); at += 2) {
            const uint32_t sample =
                frame.pixels[at] | (static_cast<uint32_t>(frame.pixels[at + 1]) << 8);
            const uint32_t bright =
                std::max({(sample >> (2 * bits)) & mask, (sample >> bits) & mask, sample & mask});
            uint32_t made = sample >> (3 * bits);
            for (const uint32_t channel : hue)
                made = (made << bits) | ((bright * channel + strongest / 2) / strongest);
            frame.pixels[at] = static_cast<uint8_t>(made);
            frame.pixels[at + 1] = static_cast<uint8_t>(made >> 8);
        }
    }
    return tinted;
}

bool render_step_build_energy_freelist(EnergyEmitter& emitter, EnergyStore& store) {
    recycle_particles(
        emitter.head,
        emitter.live,
        store.free_head,
        [&](oa_ref32 link) -> EnergyNode& { return store.nodes.at(link); },
        [&](auto& particle) { return !render_step_build_energy_frame(particle, store.pictures); }
    );
    return emitter.live != 0;
}

bool render_release_build_energy(
    EnergyEmitter& emitter, EnergyStore& store, uint8_t flags, oa_ref32 base_methods
) {
    const auto release = release_particles(
        emitter.head,
        emitter.live,
        store.free_head,
        [&](oa_ref32 link) -> EnergyNode& { return store.nodes.at(link); },
        flags
    );
    emitter.methods = base_methods;
    return release;
}

bool render_reap_life_particles(ParticleChain& list, ParticleStore<FlameParticle>& store) {
    auto head = list.sentinel;
    auto count = list.count;
    recycle_particles(head, count, store.free_head, fire_nodes(store), [](auto& particle) {
        return !render_step_particle_life(particle);
    });
    list.count = count;
    return count != 0;
}

bool render_release_flames(
    ParticleChain& list, ParticleStore<FlameParticle>& store, uint8_t flags, oa_ref32 base_methods
) {
    auto head = list.sentinel;
    auto count = list.count;
    const auto release = release_particles(head, count, store.free_head, fire_nodes(store), flags);
    list.sentinel = head;
    list.count = count;
    list.calls = base_methods;
    return release;
}

bool render_step_damage_flames(
    ParticleChain& list, ParticleStore<DamageFlame>& store, ParticleSequences sequences
) {
    recycle_particles(
        list.sentinel, list.count, store.free_head, fire_nodes(store), [&](auto& particle) {
            return !render_step_particle_transform(particle, sequences);
        }
    );
    return list.count != 0;
}

bool render_release_damage_flames(
    ParticleChain& list, ParticleStore<DamageFlame>& store, uint8_t flags, oa_ref32 base_methods
) {
    const auto release =
        release_particles(list.sentinel, list.count, store.free_head, fire_nodes(store), flags);
    list.calls = base_methods;
    return release;
}

namespace {
/// Each pass takes the device lock, even if no particles are on that side.
void draw_energy(
    const EnergyEmitter& emitter,
    const EnergyStore& store,
    const KingdomsGame& game,
    const core::HandlerDrawHooks& draw,
    bool behind
) {
    const core::DrawingLock lock(
        draw, not_implemented, "draw holder", "acquire draw backend", "release draw backend"
    );
    auto slot = store.nodes.at(emitter.head).next;
    while (slot != emitter.head) {
        const auto& node = store.nodes.at(slot);
        const auto& particle = node.particle;
        const auto& offset = particle.position;
        if ((offset.z < 0) == behind) {
            const auto& unit = store.units.at(particle.owner);
            const CellPoint point{
                wrap_add(unit.pos_x, offset.x),
                wrap_add(unit.pos_y, offset.y),
                wrap_add(unit.pos_z, offset.z)
            };
            view::draw_visible_sprite(game, {point, particle.cursor}, store.pictures);
        }
        slot = node.next;
    }
}
} // namespace

void render_draw_energy_behind(
    const EnergyEmitter& emitter,
    const EnergyStore& store,
    const KingdomsGame& game,
    const core::HandlerDrawHooks& draw
) {
    draw_energy(emitter, store, game, draw, true);
}

void render_draw_energy_in_front(
    const EnergyEmitter& emitter,
    const EnergyStore& store,
    const KingdomsGame& game,
    const core::HandlerDrawHooks& draw
) {
    draw_energy(emitter, store, game, draw, false);
}

bool render_step_build_energy_frame(EnergyParticle& particle, const PictureHooks& pictures) {
    if (particle.step < 0 ? particle.position.y <= 0 : particle.position.y > particle.limit)
        return false;
    particle.position.y = wrap_add(particle.position.y, particle.step);
    advance(particle.cursor, pictures);
    return true;
}

EnergyParticle& render_init_particle_velocity(
    EnergyParticle& particle,
    const EnergyStore& store,
    oa_ref32 owner,
    const CellPoint& position,
    int32_t speed,
    int32_t span,
    oa_ref32 sequence,
    uint8_t direction
) {
    particle.owner = owner;
    particle.position = position;
    if (!direction) {
        particle.position.y = wrap_add(particle.position.y, span);
        particle.step = wrap_neg(speed);
        particle.limit = position.y;
    } else {
        particle.step = speed;
        particle.limit = wrap_add(store.units.at(owner).pos_y, span);
    }
    start(particle.cursor, sequence, store.pictures);
    return particle;
}

void render_spawn_particles_on_headings(
    EnergyEmitter& emitter,
    EnergyStore& store,
    uint32_t amount,
    oa_ref32 sequence,
    uint8_t direction
) {
    if (emitter.live + amount > emitter.capacity)
        amount = emitter.capacity - emitter.live;
    constexpr uint32_t base_step = 2u << fraction_bits;
    while (amount) {
        const auto angle = static_cast<uint16_t>(oa::base::rand15::rand15_step(&store.random) * 2);
        const CellPoint heading{
            wrap_neg(math::sine_scaled(angle, emitter.radius)),
            0,
            wrap_neg(math::cosine_scaled(angle, emitter.radius))
        };
        // The upper half of the draw range wraps before the signed division.
        const auto draw = uint32_t(oa::base::rand15::rand15_step(&store.random));
        const auto speed =
            static_cast<int32_t>(draw * base_step) / random_range + int32_t(base_step);
        EnergyParticle particle{};
        render_init_particle_velocity(
            particle, store, emitter.owner, heading, speed, emitter.span, sequence, direction
        );
        auto& head = store.nodes.at(emitter.head);
        const auto tail = head.previous;
        const auto slot = store.free_head;
        if (!slot)
            not_implemented("build energy list full");
        auto& node = store.nodes.at(slot);
        store.free_head = node.next;
        node.next = emitter.head;
        node.previous = tail ? tail : slot;
        head.previous = slot;
        store.nodes.at(node.previous).next = slot;
        node.particle = particle;
        --amount;
        ++emitter.live;
    }
}

void render_emit_side_particle_burst(
    const KingdomsModelObject& model,
    EffectRecords<EnergyEmitter> emitters,
    EnergyStore& store,
    EffectRecords<const KingdomsUnitDef> definitions,
    EffectRecords<const KingdomsSide> sides,
    uint8_t direction,
    oa_ref32 sequence
) {
    if (!model.build_emitter)
        return;
    if (!sequence) {
        const auto& unit = store.units.at(model.unit);
        sequence = sides.at(definitions.at(unit.def).side).build_sparkle;
    }
    render_spawn_particles_on_headings(
        emitters.at(model.build_emitter), store, 1, sequence, direction
    );
}

namespace {
/// Makes a shared model name private before the loader takes its text.
const char* model_name(KingdomsUnitDef& row, ModelNames& store) {
    if (!row.object_name)
        return row.unitname;
    constexpr uint8_t private_name = 255;
    const auto offset = row.object_name - store.base;
    auto* text = store.bytes.data() + offset;
    const auto refs = uint8_t(text[-1]);
    if (refs && refs != private_name) {
        constexpr uint32_t allocation_mask = 31;
        const auto length = row.object_name_length;
        const auto capacity = length | allocation_mask;
        const size_t needed = size_t(capacity) + 2;
        if (needed > store.bytes.size() - store.used)
            not_implemented("model name store full");
        auto* copy = store.bytes.data() + store.used + 1;
        std::memcpy(copy, text, size_t(length) + 1);
        text[-1] = static_cast<char>(refs - 1);
        row.object_name = store.base + uint32_t(store.used) + 1;
        row.object_name_capacity = capacity;
        store.used += needed;
        text = copy;
    }
    text[-1] = static_cast<char>(private_name);
    return *text ? text : row.unitname;
}

/// Finds the adjustment by its token in the unit definition.
const KingdomsAdjust&
adjustment(const PieceScene& scene, const KingdomsUnit& unit, const KingdomsUnitDef& row) {
    if (row.show_range == unit.def + offsetof(KingdomsUnitDef, adjust_joy))
        return row.adjust_joy;
    if (row.show_range == unit.def + offsetof(KingdomsUnitDef, adjust_armor))
        return row.adjust_armor;
    if (row.show_range == unit.def + offsetof(KingdomsUnitDef, adjust_attack))
        return row.adjust_attack;
    return scene.other_ranges.at(row.show_range);
}
} // namespace

void render_spawn_unit_effect(PieceScene& scene, KingdomsOrder& order, CellPoint& point) {
    const auto type = static_cast<uint16_t>(order.count);
    if (!type)
        return;
    const auto offset = uint32_t(type) * uint32_t(sizeof(KingdomsUnitDef));
    auto& row = scene.definitions.at(scene.game.unit_defs + offset);
    const CellPoint a{
        wrap_add(order.pos_x, row.extent_min_x),
        wrap_add(order.pos_y, row.extent_min_y),
        wrap_add(order.pos_z, row.extent_min_z)
    };
    // Both visibility probes use the bottom of the model.
    const CellPoint b{
        wrap_add(order.pos_x, row.extent_max_x), a.y, wrap_add(order.pos_z, row.extent_max_z)
    };
    const auto visible =
        require_hook(scene.outline.visible, "console_test_point_in_view", not_implemented);
    if (!visible(scene.outline.context, a) && !visible(scene.outline.context, b))
        return;
    if (!order.target) {
        const auto& hooks = scene.hooks;
        if (!order.link_pad) {
            if (!row.model) {
                require_hook(hooks.prepare, "prepare model load", not_implemented)(hooks.context);
                const char* name = row.unitname;
                if (!hooks.object_name)
                    name = model_name(row, scene.names);
                else if (row.object_name && *hooks.object_name(hooks.context, row))
                    name = hooks.object_name(hooks.context, row);
                row.model =
                    require_hook(hooks.load, "load model", not_implemented)(hooks.context, name);
                row.extent_or_model =
                    require_hook(hooks.extent, "render_max_piece_extent", not_implemented)(
                        hooks.context, row.model
                    );
            }
            order.link_pad =
                require_hook(hooks.allocate, "render_alloc_model_object_state", not_implemented)(
                    hooks.context, row.model, row.side + uint32_t(offsetof(KingdomsSide, palette))
                );
            auto& model = scene.models.at(order.link_pad);
            model.preview = 1;
            model.no_shadow = 1;
        }
        constexpr uint32_t preview_flag = 0x02000000;
        constexpr uint16_t half_turn = 0x8000;
        auto& unit = scene.preview;
        unit = {};
        unit.type_index = type;
        unit.flags = preview_flag;
        unit.def = scene.game.unit_defs + offset;
        unit.heading = uint16_t(scene.definitions.at(unit.def).orientation + half_turn);
        unit.script_machine = order.link_pad;
        scene.models.at(order.link_pad).unit = scene.preview_ref;
        unit.pos_x = order.pos_x;
        unit.pos_y = order.pos_y;
        unit.pos_z = order.pos_z;
        require_hook(hooks.paint, "draw preview unit", not_implemented)(hooks.context, unit);
    }
    point = {order.pos_x, order.pos_y, order.pos_z};
}

void render_draw_sprite_ring(
    PieceScene& scene, const KingdomsUnit& unit, const OrderFrame& frame, const CellPoint& centre
) {
    const auto& row = scene.definitions.at(unit.def);
    const auto& range = adjustment(scene, unit, row);
    auto& model = scene.models.at(unit.script_machine);
    if (!model.ring.sequence) {
        if (&range == &row.adjust_joy)
            start(model.ring, scene.game.fx_radiance02, scene.pictures);
        else if (&range == &row.adjust_armor)
            start(model.ring, scene.game.fx_radiance03, scene.pictures);
        else if (&range == &row.adjust_attack)
            start(model.ring, scene.game.fx_radiance04, scene.pictures);
    }
    const auto radius = model.ring_radius;
    const int32_t size = range.radius;
    const double edge = range.edge_effectiveness;
    constexpr double opaque = 255.0;
    const double fraction = double(radius) / size;
    const double fading = (1.0 - fraction) * (1.0 - edge);
    const auto alpha = math::truncate_low32((fading + edge) * opaque);
    constexpr int32_t spacing = 16, minimum = 8, maximum = 48, turn = 65536;
    const auto count = std::clamp(size / spacing, minimum, maximum);
    const auto step = turn / count;
    const auto distance = static_cast<int32_t>(uint32_t(radius) << fraction_bits);
    const auto& draw = scene.draw;
    uint16_t angle = 0;
    for (int32_t i = 0; i < count; ++i, angle = uint16_t(angle + step)) {
        const CellPoint position{
            wrap_add(centre.x, math::sine_scaled(angle, distance)),
            centre.y,
            wrap_add(centre.z, math::cosine_scaled(angle, distance))
        };
        int32_t height = centre.y >> fraction_bits;
        if (height <= sim::map::map_ground_height(scene.game, scene.plots, position))
            height = static_cast<int16_t>(
                sim::map::map_ground_height(scene.game, scene.plots, position)
            );
        const auto x = wrap_sub(position.x >> fraction_bits, frame.x);
        const auto y = wrap_sub((position.z >> fraction_bits) - (height >> 1), frame.z);
        if (!oa::base::geometry::rect_contains_point(&scene.clip, x, y))
            continue;
        const core::DrawingLock lock(
            draw.device,
            not_implemented,
            "draw holder",
            "acquire draw backend",
            "release draw backend"
        );
        const auto backend = lock.device;
        constexpr int32_t source_factor = 8, destination_factor = 9;
        require_hook(draw.source, "source blend", not_implemented)(
            draw.context, backend, source_factor
        );
        require_hook(draw.destination, "destination blend", not_implemented)(
            draw.context, backend, destination_factor
        );
        const auto cursor = scene.models.at(unit.script_machine).ring;
        const auto active = packed::load(cursor, picture(cursor.sequence, scene.pictures));
        if (scene.pictures.place)
            scene.pictures.place(
                scene.pictures.context,
                {position.x, static_cast<int32_t>(uint32_t(height) << fraction_bits), position.z}
            );
        require_hook(scene.pictures.draw, "ui_hud_draw_scene_node", not_implemented)(
            scene.pictures.context, animation::current_frame(active), x, y, 0, 1, uint32_t(alpha)
        );
    }
}

void render_draw_effect_pieces(
    PieceScene& scene,
    const KingdomsUnit& unit,
    uint32_t mask,
    const OrderFrame& frame,
    uint32_t style,
    int32_t extra
) {
    constexpr uint32_t preview = 1, outline = 32, path = 2, target = 4, weapon = 8, ranges = 16;
    const auto& hooks = scene.hooks;
    bool drawn = false;
    CellPoint saved{unit.pos_x, unit.pos_y, unit.pos_z};
    auto point = saved;
    for (auto slot = unit.node_list; slot;) {
        auto& order = scene.orders.at(slot);
        const auto enabled = [&](uint32_t bit) {
            return (require_hook(hooks.flags, "sim_named_record_at", not_implemented)(
                        hooks.context, order.kind
                    ) &
                    mask & bit) != 0;
        };
        if (enabled(preview)) {
            point = saved;
            render_spawn_unit_effect(scene, order, point);
        }
        if (enabled(outline)) {
            point = saved;
            view::render_draw_clipped_beam(
                frame, order, point, scene.width, scene.height, scene.outline
            );
        }
        if (enabled(path)) {
            point = saved;
            require_hook(hooks.path, "render_draw_cursor_path", not_implemented)(
                hooks.context, frame, order, point, style
            );
        }
        if (enabled(target)) {
            point = saved;
            require_hook(hooks.target, "render_draw_target_ring", not_implemented)(
                hooks.context, frame, order, point, style
            );
        }
        if (enabled(weapon)) {
            point = saved;
            require_hook(hooks.weapon, "render_draw_weapon_overlay", not_implemented)(
                hooks.context, frame, order, point, style
            );
        }
        if (enabled(ranges) && !drawn) {
            require_hook(hooks.circles, "render_draw_range_rings", not_implemented)(
                hooks.context, frame, order
            );
            drawn = true;
        }
        slot = order.next;
        saved = point;
    }
    if (extra) {
        const auto& row = scene.definitions.at(unit.def);
        if (row.show_range && adjustment(scene, unit, row).radius)
            render_draw_sprite_ring(scene, unit, frame, {unit.pos_x, unit.pos_y, unit.pos_z});
        if (scene.show_ranges && scene.display_details && scene.display_ranges)
            require_hook(hooks.labels, "sim_load_unit_ranges", not_implemented)(
                hooks.context, frame, unit
            );
    }
}

} // namespace oa::kingdoms::present::effects

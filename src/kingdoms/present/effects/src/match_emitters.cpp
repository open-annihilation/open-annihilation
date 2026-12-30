// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/effects/match_emitters.hpp"

#include <cstdio>
#include <cstdlib>

#include "oa/sim/particle_steps.hpp"
#include "oa/kingdoms/present/effects.hpp"
#include "oa/base/rand15.hpp"

namespace oa::kingdoms::present::effects {
namespace {

constexpr unsigned high_byte_shift = 24;

/// Stops at the capacity of the named match storage.
[[noreturn]] void exhausted(const char* name) {
    std::fprintf(stderr, "full particle store: %s\n", name);
    std::abort();
}

/// Takes the first available node and links it to itself in both directions.
template <class Particle>
oa_ref32 take_sentinel(ParticleStore<Particle>& store, const char* name) {
    if (!store.free_head && !store.refill())
        exhausted(name);
    const auto slot = store.free_head;
    if (!slot || slot > store.nodes.size())
        exhausted(name);
    auto& node = store.nodes[slot - 1];
    store.free_head = node.next;
    node.next = slot;
    node.previous = slot;
    return slot;
}

} // namespace

void create_smoke_and_spray_emitters(
    SprayState& state,
    MatchEmitters& records,
    const KingdomsGame& game,
    const AssetStore& store,
    data::defs_effects::AnimationCache& animations,
    uint32_t initial
) {
    if (auto* splash = records.splash) {
        splash->list.sentinel = take_sentinel(records.spots, "splashes");
        splash->list.count = 0;
        splash->list.cap = splash_capacity;
        splash->tag = static_cast<uint8_t>(initial >> high_byte_shift);
        if (records.vertices.size() < splash_capacity)
            exhausted("splash vertices");
        splash->vertex_begin = 1;
        splash->vertex_end = splash->vertex_begin;
        splash->vertex_limit =
            splash->vertex_begin +
            splash_capacity * static_cast<uint32_t>(sizeof(sim::map::TerrainVertex));
        splash->list.calls = static_cast<oa_ref32>(ParticleOperations::splash);
        state.splash = static_cast<oa_ref32>(MatchEmitter::splash);
    } else {
        state.splash = 0;
    }
    if (auto* smoke = records.smoke) {
        smoke->sentinel = take_sentinel(records.puffs, "smoke");
        smoke->count = 0;
        smoke->cap = smoke_capacity;
        smoke->calls = static_cast<oa_ref32>(ParticleOperations::smoke);
        state.smoke = static_cast<oa_ref32>(MatchEmitter::smoke);
    } else {
        state.smoke = 0;
    }
    data::defs_effects::tdf_load_damage_flames(store, animations, game.fx_pcx, state.flames);
}

bool render_cull_dead_effects(
    MatchEmitters& emitters, const KingdomsGame& game, void* context, int32_t (*draw)(void*)
) {
    namespace steps = oa::sim::effect_particles::steps;
    if (!emitters.smoke)
        not_implemented("smoke chain");
    auto& list = *emitters.smoke;
    auto& store = emitters.puffs;
    auto node = [&](oa_ref32 link) -> ParticleNode<SmokePuff>& {
        if (!link || link > store.nodes.size())
            not_implemented("smoke node");
        return store.nodes[link - 1];
    };
    const auto scale = [&](int32_t n) {
        if (!draw)
            not_implemented("smoke draw");
        constexpr int32_t range = oa::base::rand15::kRand15Max + 1;
        return static_cast<int32_t>(static_cast<int64_t>(draw(context)) * n / range);
    };
    constexpr int32_t rise = 4;
    steps::walk(
        node(list.sentinel).next,
        list.sentinel,
        [&](oa_ref32 link) { return node(link).next; },
        [&](oa_ref32 link) {
            auto& puff = node(link).particle;
            const bool advances = puff.countdown == 1;
            puff.countdown = steps::drift_puff(
                puff,
                puff.countdown,
                puff.period,
                game.wind_x,
                game.gravity,
                game.wind_y,
                rise,
                scale
            );
            return advances && puff.frame == puff.limit;
        },
        [&](oa_ref32, oa_ref32 link, oa_ref32 next) {
            auto& current = node(link);
            node(current.previous).next = next;
            node(next).previous = current.previous;
            current.next = store.free_head;
            store.free_head = link;
            --list.count;
        }
    );
    return list.count != 0;
}

} // namespace oa::kingdoms::present::effects

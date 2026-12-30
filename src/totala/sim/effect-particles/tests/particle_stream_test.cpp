// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/effect_particles.hpp"
#include "oa/test/check.hpp"
#include <memory>

namespace {
using namespace oa::sim::effect_particles;
using oa::FixedVec3;

// Hash fields in draw order, including the motion used between ticks. Never hash a pointer.
struct Stream {
    oa::formats::gaf::Sequence white{}, black{}, fire{};
    uint32_t seed{1234};
    uint32_t draws{};
    uint64_t digest{14695981039346656037ULL};

    void add(uint32_t word) { digest = (digest ^ word) * 1099511628211ULL; }

    void point(FixedVec3 p) {
        add(p.x);
        add(p.y);
        add(p.z);
    }

    static int32_t random(void* context) {
        auto& stream = *static_cast<Stream*>(context);
        ++stream.draws;
        stream.seed = stream.seed * 214013U + 2531011U;
        return (stream.seed >> 16) & 32767;
    }

    static void visit(void* context, const ParticleDraw& item) {
        auto& stream = *static_cast<Stream*>(context);
        stream.add(static_cast<uint32_t>(item.kind));
        stream.add(item.sight_gated);
        stream.point(item.position);
        stream.point(item.motion);
        stream.add(item.color);
        stream.add(item.frame);
        stream.add(
            item.sequence == &stream.white   ? 1
            : item.sequence == &stream.black ? 2
            : item.sequence == &stream.fire  ? 3
                                             : 0
        );
    }
};

void refused_segments() {
    Stream stream{};
    auto world = std::make_unique<EffectWorld>();
    auto& w = *world;
    w.pool_capacity = 1;
    stream.fire.frames.resize(9);
    w.fx[static_cast<uint32_t>(Fx::flamestream)] = &stream.fire;
    const EffectHost host{&stream, Stream::random, nullptr};
    const FixedVec3 from{1, 2, 3}, to{4, 5, 6};
    for (int32_t travel : {0, 65536}) {
        spawn_flame(w, {}, host, from, to, 3, travel, 0);
        OA_CHECK(w.pooled_emitters == 0 && w.layers[0].count == 0 && w.flame.live == 0);
    }
    spawn_wake_lit(w, {}, host, from, from, 3, 0);
    OA_CHECK(w.pooled_emitters == 0 && w.layers[0].count == 0 && w.wake.live == 0);
    OA_CHECK(stream.draws == 0);
    spawn_wake_unlit(w, {}, host, from, to, 3, 0);
    OA_CHECK(w.pooled_emitters == 1 && w.layers[0].count == 1 && w.wake.live == 1);
    OA_CHECK(stream.draws == 3);
}

void queue_boundaries() {
    auto world = std::make_unique<EffectWorld>();
    auto& w = *world;
    Emitter e{};
    e.kind = EmitterKind::smoke;
    e.deadline = 44;
    w.pooled_emitters = 1;
    queue_emitter(w, 10, e);
    OA_CHECK(w.pooled_emitters == 0);
    w.pooled_emitters = 1;
    queue_emitter(w, 9, e);
    OA_CHECK(w.layers[9].count == 1 && layer_emitter(w, 9, 0).deadline == 44);
    w.layer_slots = 0;
    ++w.pooled_emitters;
    queue_emitter(w, 1, e);
    OA_CHECK(w.pooled_emitters == 1 && w.layers[1].count == 0);
}

void one_tick_flame() {
    auto world = std::make_unique<EffectWorld>();
    oa::formats::gaf::Sequence fire{};
    fire.frames.resize(9);
    world->fx[static_cast<uint32_t>(Fx::flamestream)] = &fire;
    const FixedVec3 from{45361, -83492, 317}, to{7043841, 2017657, 930010};
    spawn_flame(*world, {}, {}, from, to, 1, 1, 0);
    const auto& delta = layer_emitter(*world, 0, 0).delta;
    OA_CHECK(delta.x == 6998480 && delta.y == 2101149 && delta.z == 929693);
}

void mixed_stream() {
    Stream stream{};
    auto world = std::make_unique<EffectWorld>();
    auto& w = *world;
    stream.white.frames.resize(12);
    stream.black.frames.resize(16);
    stream.fire.frames.resize(9);
    w.fx[static_cast<uint32_t>(Fx::smoke_1)] = &stream.white;
    w.fx[static_cast<uint32_t>(Fx::smoke_2)] = &stream.black;
    w.fx[static_cast<uint32_t>(Fx::flamestream)] = &stream.fire;
    oa::Game game{};
    game.tick = 93;
    game.gravity = 112;
    game.wind_vector = {-11, 0, 27};
    game.sea_level = 15;
    const EffectHost host{&stream, Stream::random, [](void*, const FixedVec3&) { return 14; }};
    const FixedVec3 a{45361, -83492, 317};
    const FixedVec3 b{7043841, 2017657, 930010};
    const Box box{b, {8324113, 3100701, 2410367}};
    spawn_flame(w, game, host, a, b, 2, 21, 0);
    spawn_teleport_trail(w, game, host, b, a, 33, 0);
    spawn_nano_inward(w, game, host, box, a, 6);
    spawn_nano_outward(w, game, host, a, box, 6);
    spawn_wake_lit(w, game, host, a, b, 2, 2);
    spawn_wake_unlit(w, game, host, b, a, 3, 2);
    spawn_smoke_column(w, game, host, b, 3, 15, 9);
    spawn_white_smoke(w, game, host, a, 9);
    spawn_black_smoke(w, game, host, b, 9);
    spawn_start_smoke(w, game, host, b, 9);
    spawn_feature_smoke(w, game, host, a, 4);
    spawn_spark(w, game, host, b, 7);
    draw_layer(w, 0, nullptr, nullptr);
    draw_layer(w, 10, &stream, Stream::visit);
    for (int i = 0; i < 200; ++i) {
        for (uint16_t layer = 0; layer < 10; ++layer) {
            stream.add(w.layers[layer].count);
            for (uint32_t j = 0; j < w.layers[layer].count; ++j) {
                const auto& e = layer_emitter(w, layer, j);
                stream.add(e.deadline);
                stream.add(e.next_spawn);
                stream.add(e.particles.count);
                stream.add(e.interval);
                stream.point(e.origin);
                stream.point(e.target);
                stream.point(e.delta);
                stream.point(e.origin_extent);
                stream.point(e.target_extent);
                stream.add(e.hold);
                stream.add(e.frame_cap);
                stream.add(e.variant);
            }
            draw_layer(w, layer, &stream, Stream::visit);
        }
        stream.add(w.pooled_emitters);
        stream.add(w.trail.live);
        stream.add(w.nano.live);
        stream.add(w.flame.live);
        stream.add(w.wake.live);
        stream.add(w.smoke.live);
        stream.add(stream.draws);
        ++game.tick;
        tick_particles(w, game, host);
    }
    OA_CHECK(stream.draws == 458);
    OA_CHECK(stream.digest == 0x19b2e35d1d1a61cfULL);
}
} // namespace

int main() {
    refused_segments();
    queue_boundaries();
    one_tick_flame();
    mixed_stream();
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Particle motion, sprite selection, fade timing and bounded emitter rings.
#include "oa/kingdoms/present/effects.hpp"

#include "oa/base/rand15.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

namespace {
namespace fx = oa::kingdoms::present::effects;
namespace map = oa::kingdoms::sim::map;
using namespace oa::kingdoms;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/effects/tests/cases/flames_and_spray_test.txt"
};

enum DamageStartBuffer : int8_t {
    damage_start_particle,
    damage_start_origin,
    damage_start_animation
};

struct DamageStartCase {
    oa::test::Ref particle_ref{};
    oa::test::Ref origin_ref{};
    oa::test::Ref animation_ref{};
    int32_t origin_point[3]{};
    uint16_t animation_count{};
    uint16_t animation_repeat{};
    uint16_t animation_first_ticks{};
    uint16_t animation_second_ticks{};
    uint32_t animation_token{};
    oa::test::Ref result{};
    /// Index into damage_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& damage_start_cases = reference_file.cases<DamageStartCase, 2>("damage_start");
inline const auto& damage_start_changes = reference_file.changes<50>("damage_start");

enum DamageTickBuffer : int8_t { damage_tick_particle, damage_tick_animation };

struct DamageTickCase {
    const char* name{};
    oa::test::Ref particle_ref{};
    uint16_t particle_frame{};
    uint16_t particle_remaining{};
    uint8_t particle_repeat{};
    uint32_t particle_token{};
    int32_t particle_life{};
    uint16_t animation_count{};
    uint16_t animation_repeat{};
    uint16_t animation_first_ticks{};
    uint16_t animation_second_ticks{};
    uint8_t result{};
    /// Index into damage_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& damage_tick_cases = reference_file.cases<DamageTickCase, 7>("damage_tick");
inline const auto& damage_tick_changes = reference_file.changes<20>("damage_tick");

enum FlameStartBuffer : int8_t { flame_start_particle, flame_start_origin, flame_start_speed };

struct FlameStartCase {
    oa::test::Ref particle_ref{};
    oa::test::Ref origin_ref{};
    oa::test::Ref speed_ref{};
    int32_t life{};
    int32_t kind{};
    int32_t origin_point[3]{};
    int32_t speed_point[3]{};
    oa::test::Ref result{};
    /// Index into flame_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& flame_start_cases = reference_file.cases<FlameStartCase, 1>("flame_start");
inline const auto& flame_start_changes = reference_file.changes<36>("flame_start");

enum FlameTickBuffer : int8_t { flame_tick_particle };

struct FlameTickCase {
    const char* name{};
    oa::test::Ref particle_ref{};
    int32_t particle_point[3]{};
    int32_t particle_speed[3]{};
    int32_t particle_life{};
    uint8_t result{};
    /// Index into flame_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& flame_tick_cases = reference_file.cases<FlameTickCase, 4>("flame_tick");
inline const auto& flame_tick_changes = reference_file.changes<34>("flame_tick");

enum SplashStartBuffer : int8_t { splash_start_particle, splash_start_origin };

struct SplashStartCase {
    oa::test::Ref particle_ref{};
    oa::test::Ref origin_ref{};
    uint32_t sequence{};
    int32_t origin_point[3]{};
    oa::test::Ref result{};
    /// Index into splash_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& splash_start_cases = reference_file.cases<SplashStartCase, 1>("splash_start");
inline const auto& splash_start_changes = reference_file.changes<16>("splash_start");

enum SprayStartBuffer : int8_t { spray_start_particle, spray_start_origin, spray_start_speed };

struct SprayStartCase {
    oa::test::Ref particle_ref{};
    oa::test::Ref origin_ref{};
    oa::test::Ref speed_ref{};
    uint32_t sequence{};
    int32_t origin_point[3]{};
    int32_t speed_point[3]{};
    oa::test::Ref result{};
    /// Index into spray_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& spray_start_cases = reference_file.cases<SprayStartCase, 1>("spray_start");
inline const auto& spray_start_changes = reference_file.changes<32>("spray_start");

enum WakeStartBuffer : int8_t { wake_start_particle, wake_start_origin, wake_start_speed };

struct WakeStartCase {
    oa::test::Ref particle_ref{};
    oa::test::Ref origin_ref{};
    oa::test::Ref speed_ref{};
    int32_t stage{};
    int32_t period{};
    int32_t origin_point[3]{};
    int32_t speed_point[3]{};
    oa::test::Ref result{};
    /// Index into wake_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& wake_start_cases = reference_file.cases<WakeStartCase, 6>("wake_start");
inline const auto& wake_start_changes = reference_file.changes<264>("wake_start");

enum CircleStartBuffer : int8_t { circle_start_particle, circle_start_origin, circle_start_speed };

struct CircleStartCase {
    oa::test::Ref particle_ref{};
    oa::test::Ref origin_ref{};
    oa::test::Ref speed_ref{};
    int32_t life{};
    uint32_t sequence{};
    int32_t origin_point[3]{};
    int32_t speed_point[3]{};
    oa::test::Ref result{};
    /// Index into circle_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& circle_start_cases = reference_file.cases<CircleStartCase, 2>("circle_start");
inline const auto& circle_start_changes = reference_file.changes<72>("circle_start");

enum CircleEmitBuffer : int8_t {
    circle_emit_emitter,
    circle_emit_nodes,
    circle_emit_origin,
    circle_emit_stream,
    circle_emit_pictures
};

struct CircleEmitCase {
    oa::test::Ref emitter_ref{};
    uint32_t request{};
    oa::test::Ref origin_ref{};
    int32_t life{};
    int32_t speed{};
    oa::test::Ref pictures_ref{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    oa::test::Ref pictures_first{};
    oa::test::Ref pictures_last{};
    uint32_t pictures_values[3]{};
    oa::test::Ref free_head{};
    /// Index into circle_emit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into circle_emit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CircleEmitCalled : uint8_t { circle_emit_calls_stream };

inline const auto& circle_emit_cases = reference_file.cases<CircleEmitCase, 8>("circle_emit");
inline const auto& circle_emit_changes = reference_file.changes<257>("circle_emit");
inline const auto& circle_emit_calls = reference_file.calls<CircleEmitCalled, 1, 11>("circle_emit");

/// Seeds all bytes, including the screen position a later draw will set.
template <class Record>
Record marked_particle() {
    std::array<uint8_t, sizeof(Record)> bytes{};
    bytes.fill(0xa5);
    return std::bit_cast<Record>(bytes);
}

/// Applies the recorded writes to the pre-tick state, keeping all untouched bytes.
template <class Record, class Case, class Change>
Record expected_particle(const Record& before, const Case& sample, const Change* changes) {
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(Record)>>(before);
    for (uint32_t i = 0; i < sample.change_count; ++i) {
        const auto& change = changes[sample.first_change + i];
        OA_CHECK(change.buffer == sample.particle_ref.buffer);
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = change.value;
    }
    return std::bit_cast<Record>(bytes);
}

/// Checks that initialization returns the destination and preserves every untouched field.
template <class Record, class Case>
void check_particle_start(
    const Case& sample, const Record& particle, const Record& result, const Record& expected
) {
    OA_CHECK(sample.result.buffer == sample.particle_ref.buffer);
    OA_CHECK(sample.result.offset == sample.particle_ref.offset);
    OA_CHECK(&result == &particle);
    OA_CHECK(std::memcmp(&particle, &expected, sizeof(Record)) == 0);
}

/// Reads a three-axis position or speed in fixed-point units.
map::CellPoint particle_point(const int32_t (&values)[3]) {
    return {values[0], values[1], values[2]};
}

/// Loads two frames with different durations in the second sequence slot.
template <class Case>
std::array<oa::formats::gaf::Sequence, 2> damage_sequences(const Case& sample) {
    std::array<oa::formats::gaf::Sequence, 2> sequences{};
    auto& sequence = sequences[1];
    sequence.repeat_flags = sample.animation_repeat;
    sequence.frames.resize(sample.animation_count);
    sequence.frames[0].duration = sample.animation_first_ticks;
    sequence.frames[1].duration = sample.animation_second_ticks;
    return sequences;
}

/// Checks the full record for each initial state and each life and animation step.
void check_particle_records() {
    OA_CHECK(std::size(map::spray_phase_value) == 6);
    for (const auto& sample : circle_start_cases) {
        auto particle = marked_particle<fx::CircleParticle>();
        const auto expected = expected_particle(particle, sample, circle_start_changes);
        const auto& result = fx::render_start_circle(
            particle,
            particle_point(sample.origin_point),
            particle_point(sample.speed_point),
            sample.life,
            sample.sequence
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : flame_start_cases) {
        auto particle = marked_particle<fx::FlameParticle>();
        const auto expected = expected_particle(particle, sample, flame_start_changes);
        const auto& result = fx::render_fill_particle_record(
            particle,
            particle_point(sample.origin_point),
            particle_point(sample.speed_point),
            sample.life,
            sample.kind
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : flame_tick_cases) {
        auto particle = marked_particle<fx::FlameParticle>();
        particle.position = particle_point(sample.particle_point);
        particle.velocity = particle_point(sample.particle_speed);
        particle.life = sample.particle_life;
        const auto expected = expected_particle(particle, sample, flame_tick_changes);
        const auto actual = fx::render_step_particle_life(particle);
        OA_CHECK(static_cast<int>(actual) == sample.result);
        OA_CHECK(std::memcmp(&particle, &expected, sizeof(particle)) == 0);
    }

    for (const auto& sample : wake_start_cases) {
        auto particle = marked_particle<map::WaterDroplet>();
        const auto expected = expected_particle(particle, sample, wake_start_changes);
        const auto& result = fx::render_init_effect_node(
            particle,
            particle_point(sample.origin_point),
            particle_point(sample.speed_point),
            sample.stage,
            sample.period
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : spray_start_cases) {
        auto particle = marked_particle<fx::SprayParticle>();
        const auto expected = expected_particle(particle, sample, spray_start_changes);
        const auto& result = fx::render_store_two_vectors(
            particle,
            particle_point(sample.origin_point),
            particle_point(sample.speed_point),
            sample.sequence
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : splash_start_cases) {
        auto particle = marked_particle<fx::SplashParticle>();
        const auto expected = expected_particle(particle, sample, splash_start_changes);
        const auto& result = fx::render_init_splash_particle(
            particle, particle_point(sample.origin_point), sample.sequence
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : damage_start_cases) {
        const auto sequences = damage_sequences(sample);
        auto particle = marked_particle<fx::DamageFlame>();
        auto expected = expected_particle(particle, sample, damage_start_changes);
        OA_CHECK(expected.cursor.sequence == sample.animation_token);
        expected.cursor.sequence = 2;
        const auto& result = fx::render_init_spray_particle(
            particle, particle_point(sample.origin_point), 2, sequences
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : damage_tick_cases) {
        const auto sequences = damage_sequences(sample);
        auto particle = marked_particle<fx::DamageFlame>();
        particle.life = sample.particle_life;
        particle.cursor.frame = sample.particle_frame;
        particle.cursor.remaining = sample.particle_remaining;
        particle.cursor.repeat = sample.particle_repeat;
        particle.cursor.sequence = sample.particle_token;
        auto expected = expected_particle(particle, sample, damage_tick_changes);
        // Map the recorded sequence to the one-based slot, preserving a cleared cursor.
        if (expected.cursor.sequence != 0) {
            OA_CHECK(expected.cursor.sequence == sample.particle_token);
            expected.cursor.sequence = 2;
        }
        if (particle.cursor.sequence != 0)
            particle.cursor.sequence = 2;
        const auto actual = fx::render_step_particle_transform(particle, sequences);
        OA_CHECK(static_cast<int>(actual) == sample.result);
        OA_CHECK(std::memcmp(&particle, &expected, sizeof(particle)) == 0);
    }
}

// clang-format off
enum FlameDrawBuffer : int8_t { flame_draw_item, flame_draw_game, flame_draw_first, flame_draw_other, flame_draw_last };

struct FlameDrawCase {
    const char* name{};
    oa::test::Ref particle{};
    int32_t item_position[3]{};
    int32_t item_life{};
    int32_t item_initial{};
    int32_t item_kind{};
    int32_t game_x{};
    int32_t game_y{};
    oa::test::Ref game_primary{};
    oa::test::Ref game_second{};
    oa::test::Ref game_third{};
    int32_t game_view[4]{};
    uint16_t first_count{};
    uint32_t first_frame0{};
    uint32_t first_frame1{};
    uint32_t first_frame2{};
    uint32_t first_frame3{};
    uint32_t first_frame4{};
    uint32_t first_frame5{};
    uint16_t other_count{};
    uint32_t other_frame0{};
    uint32_t other_frame1{};
    uint32_t other_frame2{};
    uint32_t other_frame3{};
    uint32_t other_frame4{};
    uint32_t other_frame5{};
    uint16_t last_count{};
    uint32_t last_frame0{};
    uint32_t last_frame1{};
    uint32_t last_frame2{};
    uint32_t last_frame3{};
    uint32_t last_frame4{};
    uint32_t last_frame5{};
    oa::test::Ref match{};
    /// Index into flame_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlameDrawCalled : uint8_t { flame_draw_calls_inside, flame_draw_calls_draw };

inline const auto& flame_draw_cases = reference_file.cases<FlameDrawCase, 9>("flame_draw");
inline const auto& flame_draw_calls = reference_file.calls<FlameDrawCalled, 6, 17>("flame_draw");

enum SmokeDrawBuffer : int8_t { smoke_draw_item, smoke_draw_game, smoke_draw_first, smoke_draw_other, smoke_draw_last };

struct SmokeDrawCase {
    const char* name{};
    oa::test::Ref particle{};
    uint8_t item_kind{};
    int32_t item_position[3]{};
    int32_t item_frame{};
    uint8_t item_steam{};
    int32_t game_x{};
    int32_t game_y{};
    oa::test::Ref game_primary{};
    oa::test::Ref game_second{};
    oa::test::Ref game_third{};
    int32_t game_view[4]{};
    uint16_t first_count{};
    uint32_t first_frame0{};
    uint32_t first_frame1{};
    uint32_t first_frame2{};
    uint32_t first_frame3{};
    uint32_t first_frame4{};
    uint32_t first_frame5{};
    uint16_t other_count{};
    uint32_t other_frame0{};
    uint32_t other_frame1{};
    uint32_t other_frame2{};
    uint32_t other_frame3{};
    uint32_t other_frame4{};
    uint32_t other_frame5{};
    uint16_t last_count{};
    uint32_t last_frame0{};
    uint32_t last_frame1{};
    uint32_t last_frame2{};
    uint32_t last_frame3{};
    uint32_t last_frame4{};
    uint32_t last_frame5{};
    oa::test::Ref match{};
    /// Index into smoke_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SmokeDrawCalled : uint8_t { smoke_draw_calls_inside, smoke_draw_calls_draw };

inline const auto& smoke_draw_cases = reference_file.cases<SmokeDrawCase, 7>("smoke_draw");
inline const auto& smoke_draw_calls = reference_file.calls<SmokeDrawCalled, 6, 13>("smoke_draw");

enum FallingDropBuffer : int8_t { falling_drop_item, falling_drop_game, falling_drop_plots, falling_drop_pool };

struct FallingDropCase {
    const char* name{};
    oa::test::Ref particle{};
    uint32_t item_sequence{};
    int32_t item_position[3]{};
    int32_t item_velocity[3]{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_gravity{};
    uint8_t game_sea{};
    oa::test::Ref game_terrain{};
    uint8_t plots_corner0{};
    uint8_t plots_corner1{};
    uint8_t plots_corner2{};
    uint8_t plots_corner3{};
    oa::test::Ref match{};
    oa::test::Ref emitter{};
    uint8_t result{};
    /// Index into falling_drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into falling_drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FallingDropCalled : uint8_t { falling_drop_calls_splash };

inline const auto& falling_drop_cases = reference_file.cases<FallingDropCase, 7>("falling_drop");
inline const auto& falling_drop_changes = reference_file.changes<70>("falling_drop");
inline const auto& falling_drop_calls = reference_file.calls<FallingDropCalled, 4, 2>("falling_drop");

// clang-format on

/// Records the projected point, frame lookup and scene draw in that order.
namespace view = oa::kingdoms::present::view;

struct ParticleDrawProbe {
    oa::formats::gaf::Sequence pictures[3]{};
    oa_ref32 references[3]{};
    uint32_t lookups{};
    uint32_t draws{};
    const oa::formats::gaf::Frame* frame{};
    uint32_t arguments[5]{};
};

const oa::formats::gaf::Sequence& resolve_picture(void* context, oa_ref32 sequence) {
    auto& probe = *static_cast<ParticleDrawProbe*>(context);
    OA_CHECK(probe.lookups == 0 && probe.draws == 0);
    ++probe.lookups;
    for (unsigned i = 0; i < 3; ++i)
        if (probe.references[i] == sequence)
            return probe.pictures[i];
    OA_CHECK(false);
    return probe.pictures[0];
}

void check_scene_frame(
    void* context,
    const oa::formats::gaf::Frame* frame,
    int32_t x,
    int32_t y,
    uint8_t blend,
    int32_t mode,
    uint32_t alpha
) {
    auto& probe = *static_cast<ParticleDrawProbe*>(context);
    OA_CHECK(probe.lookups == 1 && probe.draws == 0);
    ++probe.draws;
    probe.frame = frame;
    probe.arguments[0] = static_cast<uint32_t>(x);
    probe.arguments[1] = static_cast<uint32_t>(y);
    probe.arguments[2] = blend;
    probe.arguments[3] = static_cast<uint32_t>(mode);
    probe.arguments[4] = alpha;
}

template <class Case, class Call, class Called>
void check_particle_picture(
    KingdomsGame& game, const Case& c, const Call* calls, Called inside, Called draw
) {
    game.view_x = c.game_x;
    game.view_y = c.game_y;
    const oa::Rect32 clip{c.game_view[0], c.game_view[1], c.game_view[2], c.game_view[3]};
    ParticleDrawProbe probe{};
    probe.references[0] = static_cast<oa_ref32>(c.game_primary.buffer);
    probe.references[1] = static_cast<oa_ref32>(c.game_second.buffer);
    probe.references[2] = static_cast<oa_ref32>(c.game_third.buffer);
    probe.pictures[0].frames.resize(c.first_count);
    probe.pictures[1].frames.resize(c.other_count);
    probe.pictures[2].frames.resize(c.last_count);
    const uint32_t frames[][6] = {
        {c.first_frame0,
         c.first_frame1,
         c.first_frame2,
         c.first_frame3,
         c.first_frame4,
         c.first_frame5},
        {c.other_frame0,
         c.other_frame1,
         c.other_frame2,
         c.other_frame3,
         c.other_frame4,
         c.other_frame5},
        {c.last_frame0, c.last_frame1, c.last_frame2, c.last_frame3, c.last_frame4, c.last_frame5}
    };
    const view::SpriteHooks hooks{&probe, resolve_picture, check_scene_frame};
    const auto position = particle_point(c.item_position);
    if constexpr (requires { c.item_steam; }) {
        game.fx_bigsmoke = probe.references[0];
        game.fx_smoke = probe.references[1];
        game.fx_steam = probe.references[2];
        const fx::SmokePuff puff{c.item_kind, position, 0, 0, 0, c.item_frame, c.item_steam};
        fx::render_draw_smoke_sprite(game, clip, puff, hooks);
    } else {
        game.fx_flame = probe.references[0];
        game.fx_blue_fire = probe.references[1];
        game.fx_diesel_flame = probe.references[2];
        const fx::FlameParticle flame{position, {}, c.item_life, c.item_initial, c.item_kind};
        fx::render_draw_flame_sprite(game, clip, flame, hooks);
    }
    OA_CHECK(probe.draws == c.call_count - 1 && probe.lookups == probe.draws);
    const auto& check = calls[c.first_call];
    OA_CHECK(check.called == inside && check.argument_count == 3);
    OA_CHECK(check.arguments[0].buffer == c.match.buffer);
    view::ParticlePoint point{};
    point.position = position;
    const auto actual = view::render_point_batch_visible(game, clip, point);
    OA_CHECK(static_cast<int>(actual) == check.result.offset);
    OA_CHECK(static_cast<uint32_t>(point.screen.x) == check.arguments[1].offset);
    OA_CHECK(static_cast<uint32_t>(point.screen.y) == check.arguments[2].offset);
    if (c.call_count == 2) {
        const auto& picture = calls[c.first_call + 1];
        OA_CHECK(picture.called == draw && picture.argument_count == 6);
        const oa::formats::gaf::Frame* expected = nullptr;
        for (unsigned i = 0; i < 3; ++i)
            for (std::size_t j = 0; j < probe.pictures[i].frames.size(); ++j)
                if (frames[i][j] == picture.arguments[0].offset)
                    expected = &probe.pictures[i].frames[j];
        OA_CHECK(expected && probe.frame == expected);
        for (unsigned i = 0; i < 5; ++i)
            OA_CHECK(probe.arguments[i] == picture.arguments[i + 1].offset);
    }
}

void check_falling_drop(KingdomsGame& game, const FallingDropCase& c) {
    game.map_tiles_x = c.game_width;
    game.map_tiles_y = c.game_height;
    game.gravity = c.game_gravity;
    game.sea_level = c.game_sea;
    map::MapPlot plots[4]{};
    plots[0].height = c.plots_corner0;
    plots[1].height = c.plots_corner1;
    plots[2].height = c.plots_corner2;
    plots[3].height = c.plots_corner3;
    fx::ParticleNode<fx::SplashParticle> nodes[3]{};
    fx::ParticleStore<fx::SplashParticle> store{nodes};
    fx::ParticleChain list{};
    list.cap = 2;
    nodes[0].next = 1;
    nodes[0].previous = 1;
    fx::SprayParticle drop{
        0,
        0,
        0,
        c.item_sequence,
        {c.item_position[0], c.item_position[1], c.item_position[2]},
        {c.item_velocity[0], c.item_velocity[1], c.item_velocity[2]}
    };
    auto expected = drop;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = falling_drop_changes[c.first_change + i];
        OA_CHECK(change.buffer == falling_drop_item);
        reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
    }
    const auto actual = fx::render_step_falling_particle(game, plots, drop, list, store);
    OA_CHECK(static_cast<int>(actual) == c.result);
    OA_CHECK(std::memcmp(&drop, &expected, sizeof drop) == 0);
    OA_CHECK(list.count == c.call_count);
    if (c.call_count != 0) {
        const auto& call = falling_drop_calls[c.first_call];
        OA_CHECK(call.called == falling_drop_calls_splash && call.argument_count == 4);
        OA_CHECK(call.arguments[0].buffer == c.emitter.buffer);
        OA_CHECK(call.arguments[1].offset == list.count);
        OA_CHECK(call.arguments[2].buffer == c.particle.buffer);
        OA_CHECK(
            call.arguments[2].offset == static_cast<int64_t>(offsetof(fx::SprayParticle, position))
        );
        const auto index = nodes[0].next - 1;
        OA_CHECK(index > 0 && index < 3);
        if (index > 0 && index < 3) {
            const auto& splash = nodes[index].particle;
            OA_CHECK(splash.colour == call.arguments[3].offset);
            OA_CHECK(splash.position.x == expected.position.x);
            OA_CHECK(splash.position.y == expected.position.y);
            OA_CHECK(splash.position.z == expected.position.z);
        }
    }
}

void check_draw_and_fall() {
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& c : flame_draw_cases)
        check_particle_picture(
            *game, c, flame_draw_calls, flame_draw_calls_inside, flame_draw_calls_draw
        );
    for (const auto& c : smoke_draw_cases)
        check_particle_picture(
            *game, c, smoke_draw_calls, smoke_draw_calls_inside, smoke_draw_calls_draw
        );
    for (const auto& c : falling_drop_cases)
        check_falling_drop(*game, c);
}

enum SpliceBuffer : int8_t { splice_emitter, splice_nodes, splice_origin, splice_speed };

struct SpliceCase {
    oa::test::Ref emitter_ref{};
    uint32_t request{};
    oa::test::Ref origin_ref{};
    oa::test::Ref speed_ref{};
    int32_t ticks{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    int32_t emitter_kind{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    int32_t speed_point[3]{};
    oa::test::Ref free_head{};
    /// Index into splice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& splice_cases = reference_file.cases<SpliceCase, 5>("splice");
inline const auto& splice_changes = reference_file.changes<129>("splice");

enum HeadingBuffer : int8_t {
    heading_emitter,
    heading_nodes,
    heading_origin,
    heading_stream,
    heading_colours
};

struct HeadingCase {
    oa::test::Ref emitter_ref{};
    uint32_t request{};
    oa::test::Ref origin_ref{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t emitter_size{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    uint32_t colours_values[3]{};
    oa::test::Ref free_head{};
    /// Index into heading_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into heading_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HeadingCalled : uint8_t { heading_calls_stream };

inline const auto& heading_cases = reference_file.cases<HeadingCase, 6>("heading");
inline const auto& heading_changes = reference_file.changes<225>("heading");
inline const auto& heading_calls = reference_file.calls<HeadingCalled, 1, 32>("heading");

enum ScaledBuffer : int8_t {
    scaled_emitter,
    scaled_nodes,
    scaled_origin,
    scaled_stream,
    scaled_colours,
    scaled_speed
};

struct ScaledCase {
    oa::test::Ref emitter_ref{};
    uint32_t request{};
    oa::test::Ref origin_ref{};
    oa::test::Ref speed_ref{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t emitter_size{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    uint32_t colours_values[3]{};
    int32_t speed_point[3]{};
    oa::test::Ref free_head{};
    /// Index into scaled_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scaled_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScaledCalled : uint8_t { scaled_calls_stream };

inline const auto& scaled_cases = reference_file.cases<ScaledCase, 6>("scaled");
inline const auto& scaled_changes = reference_file.changes<252>("scaled");
inline const auto& scaled_calls = reference_file.calls<ScaledCalled, 1, 40>("scaled");

enum SplashBuffer : int8_t { splash_emitter, splash_nodes, splash_origin };

struct SplashCase {
    oa::test::Ref emitter_ref{};
    uint32_t request{};
    oa::test::Ref origin_ref{};
    uint32_t colour{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    oa::test::Ref free_head{};
    /// Index into splash_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& splash_cases = reference_file.cases<SplashCase, 6>("splash");
inline const auto& splash_changes = reference_file.changes<174>("splash");

enum VariantBuffer : int8_t {
    variant_emitter,
    variant_nodes,
    variant_origin,
    variant_stream,
    variant_pools,
    variant_anims
};

struct VariantCase {
    oa::test::Ref emitter_ref{};
    uint32_t request{};
    oa::test::Ref origin_ref{};
    uint32_t variant{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    uint32_t pools_tokens[6]{};
    uint16_t anims_meta0[2]{};
    uint16_t anims_meta1[2]{};
    uint16_t anims_meta2[2]{};
    uint16_t anims_ticks0{};
    uint16_t anims_ticks1{};
    uint16_t anims_ticks2{};
    oa::test::Ref free_head{};
    uint32_t size0{};
    oa::test::Ref pool0{};
    uint32_t size1{};
    oa::test::Ref pool1{};
    uint32_t size2{};
    oa::test::Ref pool2{};
    /// Index into variant_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into variant_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum VariantCalled : uint8_t { variant_calls_stream };

inline const auto& variant_cases = reference_file.cases<VariantCase, 6>("variant");
inline const auto& variant_changes = reference_file.changes<169>("variant");
inline const auto& variant_calls = reference_file.calls<VariantCalled, 1, 8>("variant");

enum MakeSprayBuffer : int8_t {
    make_spray_emitter,
    make_spray_nodes,
    make_spray_colours,
    make_spray_vertices,
    make_spray_copy
};

struct MakeSprayCase {
    oa::test::Ref emitter_ref{};
    uint32_t cap{};
    oa::test::Ref colours_ref{};
    uint32_t size{};
    uint32_t colours_values[3]{};
    uint32_t vertices_tokens[3]{};
    oa::test::Ref free_head{};
    oa::test::Ref result{};
    /// Index into make_spray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_spray_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MakeSprayCalled : uint8_t { make_spray_calls_allocate, make_spray_calls_release };

inline const auto& make_spray_cases = reference_file.cases<MakeSprayCase, 2>("make_spray");
inline const auto& make_spray_changes = reference_file.changes<52>("make_spray");
inline const auto& make_spray_calls = reference_file.calls<MakeSprayCalled, 1, 4>("make_spray");

enum ReleaseSprayBuffer : int8_t {
    release_spray_emitter,
    release_spray_nodes,
    release_spray_vertices,
    release_spray_colours
};

struct ReleaseSprayCase {
    oa::test::Ref emitter_ref{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t emitter_buffers[4]{};
    uint32_t emitter_size{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    uint32_t colours_values[3]{};
    oa::test::Ref free_head{};
    /// Index into release_spray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_spray_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseSprayCalled : uint8_t { release_spray_calls_release };

inline const auto& release_spray_cases = reference_file.cases<ReleaseSprayCase, 3>("release_spray");
inline const auto& release_spray_changes = reference_file.changes<54>("release_spray");
inline const auto& release_spray_calls =
    reference_file.calls<ReleaseSprayCalled, 1, 6>("release_spray");

// clang-format off
enum WakeSpawnBuffer : int8_t { wake_spawn_emitter, wake_spawn_nodes, wake_spawn_origin, wake_spawn_stream, wake_spawn_target };

struct WakeSpawnCase {
    const char* name{};
    oa::test::Ref emitter_ref{};
    uint32_t count{};
    oa::test::Ref origin_ref{};
    oa::test::Ref target_ref{};
    int32_t period{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    int32_t target_point[3]{};
    oa::test::Ref free_head{};
    /// Index into wake_spawn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wake_spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WakeSpawnCalled : uint8_t { wake_spawn_calls_stream };

inline const auto& wake_spawn_cases = reference_file.cases<WakeSpawnCase, 8>("wake_spawn");
inline const auto& wake_spawn_changes = reference_file.changes<212>("wake_spawn");
inline const auto& wake_spawn_calls = reference_file.calls<WakeSpawnCalled, 1, 21>("wake_spawn");

// clang-format on

/// Applies the recorded byte writes to an initially identical record.
template <class T>
void write_byte(T& value, uint32_t offset, uint8_t byte) {
    OA_CHECK(offset < sizeof(T));
    if (offset < sizeof(T))
        reinterpret_cast<unsigned char*>(&value)[offset] = byte;
}

/// Converts a link in a case's node block to a one-based slot.
template <class Node>
oa_ref32 node_slot(uint32_t base, uint32_t value) {
    if (!value)
        return 0;
    OA_CHECK(value >= base && (value - base) % sizeof(Node) == 0);
    return 1 + (value - base) / static_cast<uint32_t>(sizeof(Node));
}

/// Builds the complete live and free chains, including the sentinel.
template <class Particle, class Node = fx::ParticleNode<Particle>, class Case>
auto initial_nodes(const Case& c) {
    std::array<Node, 4> nodes{};
    const uint32_t* links[] = {c.nodes_links0, c.nodes_links1, c.nodes_links2, c.nodes_links3};
    for (unsigned i = 0; i < 4; ++i) {
        nodes[i].next = links[i][0];
        if constexpr (requires { nodes[i].prev; })
            nodes[i].prev = links[i][1];
        else
            nodes[i].previous = links[i][1];
    }
    return nodes;
}

template <class Nodes>
void resolve_links(Nodes& nodes, uint32_t base) {
    for (auto& item : nodes) {
        item.next = node_slot<typename Nodes::value_type>(base, item.next);
        if constexpr (requires { item.prev; })
            item.prev = node_slot<typename Nodes::value_type>(base, item.prev);
        else
            item.previous = node_slot<typename Nodes::value_type>(base, item.previous);
    }
}

/// Checks a whole batch including the surviving old nodes and the next random state.
template <
    class Particle,
    class Node = fx::ParticleNode<Particle>,
    class Case,
    class Change,
    class Spawn>
void check_batch(const Case& c, const Change* changes, Spawn spawn) {
    auto expected = initial_nodes<Particle, Node>(c);
    auto nodes = expected;
    resolve_links(nodes, c.emitter_base);
    fx::ParticleChain list{};
    list.cap = c.emitter_cap;
    list.count = c.emitter_live;
    fx::ParticleStore<Particle, Node> store{nodes};
    if (c.free_head.buffer >= 0)
        store.free_head = node_slot<Node>(
            c.emitter_base, c.emitter_base + static_cast<uint32_t>(c.free_head.offset)
        );

    auto expected_list = list;
    uint32_t seed{};
    if constexpr (requires { c.stream_seed; })
        seed = c.stream_seed;
    uint32_t stream[6]{0, 0, 0, 0, 0, seed};
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = changes[c.first_change + i];
        if (change.buffer == c.emitter_ref.buffer)
            write_byte(expected_list, change.offset, change.value);
        else if (change.buffer == 1)
            write_byte(expected, change.offset, change.value);
        else {
            OA_CHECK(change.buffer == 3);
            write_byte(stream, change.offset, change.value);
        }
    }
    resolve_links(expected, c.emitter_base);
    if constexpr (requires { c.pools_tokens; }) {
        for (auto& item : expected) {
            auto& cursor = item.particle.cursor;
            if (cursor.sequence != 0) {
                const auto slot = (cursor.sequence - c.pools_tokens[2]) / 48;
                OA_CHECK(slot < 3);
                cursor.sequence = slot + 1;
            }
        }
    }
    spawn(list, store, seed, particle_point(c.origin_point));
    OA_CHECK(std::memcmp(&list, &expected_list, sizeof(list)) == 0);
    OA_CHECK(std::memcmp(&nodes, &expected, sizeof(nodes)) == 0);
    OA_CHECK(seed == stream[5]);
}

/// Checks that the exact number of draws reached the recorded stream state.
template <class Case, class Call>
void check_stream(const Case& c, const Call* calls, int stream, uint32_t seed) {
    uint32_t state = c.stream_seed;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = calls[c.first_call + i];
        OA_CHECK(call.argument_count == 0 && call.result.buffer == stream);
        (void)oa::base::rand15::rand15_step(&state);
    }
    OA_CHECK(seed == state);
}

template <class Case, class Change, class Call>
void check_spray_batch(const Case& c, const Change* changes, const Call* calls, int stream) {
    check_batch<fx::SprayParticle>(
        c, changes, [&](auto& list, auto& store, uint32_t& seed, map::CellPoint point) {
            uint32_t colours[3]{};
            fx::ParticleVertex vertices[3]{};
            fx::SprayStore spray{store, vertices, colours};
            fx::SprayEmitter emitter{};
            if (c.emitter_live == 0) {
                emitter.construct(
                    spray, list.cap, std::span(c.colours_values).first(c.emitter_size)
                );
            } else {
                std::copy_n(c.colours_values, c.emitter_size, colours);
                emitter.colour_count = c.emitter_size;
                emitter.palette = 1;
                emitter.list = list;
            }
            if constexpr (requires { c.speed_point; })
                fx::render_emit_scaled_heading(
                    emitter, spray, seed, c.request, point, particle_point(c.speed_point)
                );
            else
                fx::render_emit_on_random_heading(emitter, spray, seed, c.request, point);
            list = emitter.list;
            check_stream(c, calls, stream, seed);
        }
    );
}

enum SmokeSpawnBuffer : int8_t {
    smoke_spawn_emitter,
    smoke_spawn_nodes,
    smoke_spawn_origin,
    smoke_spawn_stream,
    smoke_spawn_game,
    smoke_spawn_frames
};

struct SmokeSpawnCase {
    const char* name{};
    oa::test::Ref emitter_ref{};
    uint32_t count{};
    oa::test::Ref origin_ref{};
    int32_t period{};
    uint8_t kind{};
    uint8_t steam{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    oa::test::Ref game_large{};
    oa::test::Ref game_normal{};
    oa::test::Ref game_steam{};
    uint16_t frames_large{};
    uint16_t frames_normal{};
    uint16_t frames_steam{};
    oa::test::Ref match{};
    oa::test::Ref free_head{};
    /// Index into smoke_spawn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into smoke_spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SmokeSpawnCalled : uint8_t { smoke_spawn_calls_stream };

inline const auto& smoke_spawn_cases = reference_file.cases<SmokeSpawnCase, 10>("smoke_spawn");
inline const auto& smoke_spawn_changes = reference_file.changes<359>("smoke_spawn");
inline const auto& smoke_spawn_calls = reference_file.calls<SmokeSpawnCalled, 1, 17>("smoke_spawn");

/// Model heads occupy the low slots, including when a second block is attached.
void check_build_particle_blocks() {
    constexpr oa_ref32 heads = 11;
    constexpr size_t block = 8192 / sizeof(fx::EnergyNode);
    std::array<fx::EnergyNode, 2 * block> nodes{};
    fx::ParticleStore<fx::EnergyParticle, fx::EnergyNode> pool{nodes};
    OA_CHECK(pool.refill(heads));
    OA_CHECK(pool.used == block);
    OA_CHECK(pool.free_head == heads + block);
    OA_CHECK(nodes.front().next == 0);
    nodes.back().previous = heads;
    pool.free_head = 0;
    OA_CHECK(pool.refill(heads));
    OA_CHECK(pool.used == nodes.size());
    OA_CHECK(pool.free_head == heads + nodes.size());
    OA_CHECK(nodes[block].next == 0);
    OA_CHECK(nodes[block - 1].next == heads + block - 1);
    OA_CHECK(nodes.back().previous == heads);
    OA_CHECK(nodes.back().next == heads + nodes.size() - 1);
    OA_CHECK(!pool.refill(heads));
}

void check_batches() {
    for (const auto& c : circle_emit_cases) {
        check_batch<fx::CircleParticle>(
            c,
            circle_emit_changes,
            [&](auto& list, auto& store, uint32_t& seed, map::CellPoint point) {
                const auto bytes = c.pictures_last.offset - c.pictures_first.offset;
                const auto count = static_cast<size_t>(bytes) / sizeof(oa_ref32);
                fx::render_emit_circle(
                    list,
                    store,
                    seed,
                    c.request,
                    point,
                    c.life,
                    c.speed,
                    std::span(c.pictures_values).first(count)
                );
                check_stream(c, circle_emit_calls, circle_emit_stream, seed);
            }
        );
    }

    for (const auto& c : smoke_spawn_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->fx_bigsmoke = 1;
        game->fx_smoke = 2;
        game->fx_steam = 3;
        std::array<oa::formats::gaf::Sequence, 3> pictures{};
        pictures[0].frames.resize(c.frames_large);
        pictures[1].frames.resize(c.frames_normal);
        pictures[2].frames.resize(c.frames_steam);
        check_batch<fx::SmokePuff>(
            c, smoke_spawn_changes, [&](auto& list, auto& store, uint32_t& seed, auto point) {
                fx::render_spawn_smoke(
                    list, store, *game, pictures, seed, c.count, point, c.period, c.kind, c.steam
                );
                check_stream(c, smoke_spawn_calls, smoke_spawn_stream, seed);
            }
        );
    }
    for (const auto& c : wake_spawn_cases) {
        check_batch<map::WaterDroplet, map::SprayNode>(
            c,
            wake_spawn_changes,
            [&](auto& list, auto& store, uint32_t& seed, map::CellPoint point) {
                fx::render_spawn_nodes_along_segment(
                    list, store, seed, c.count, point, particle_point(c.target_point), c.period
                );
                check_stream(c, wake_spawn_calls, wake_spawn_stream, seed);
            }
        );
    }
    for (const auto& c : splice_cases) {
        check_batch<fx::FlameParticle>(
            c, splice_changes, [&](auto& list, auto& store, uint32_t&, map::CellPoint point) {
                fx::FlameEmitter emitter{list, c.emitter_kind};
                fx::render_splice_particle_records(
                    emitter, store, c.request, point, particle_point(c.speed_point), c.ticks
                );
                list = emitter.list;
            }
        );
    }
    for (const auto& c : splash_cases) {
        check_batch<fx::SplashParticle>(
            c, splash_changes, [&](auto& list, auto& store, uint32_t&, map::CellPoint point) {
                fx::render_drop_oldest_particles(list, store, c.request, point, c.colour);
            }
        );
    }
    for (const auto& c : heading_cases)
        check_spray_batch(c, heading_changes, heading_calls, heading_stream);
    for (const auto& c : scaled_cases)
        check_spray_batch(c, scaled_changes, scaled_calls, scaled_stream);
    for (const auto& c : variant_cases) {
        check_batch<fx::DamageFlame>(
            c, variant_changes, [&](auto& list, auto& store, uint32_t& seed, map::CellPoint point) {
                std::array<oa::formats::gaf::Sequence, 3> sequences{};
                const uint16_t* meta[] = {c.anims_meta0, c.anims_meta1, c.anims_meta2};
                const uint16_t ticks[] = {c.anims_ticks0, c.anims_ticks1, c.anims_ticks2};
                for (unsigned i = 0; i < 3; ++i) {
                    sequences[i].repeat_flags = meta[i][1];
                    sequences[i].frames.resize(meta[i][0]);
                    sequences[i].frames[0].duration = ticks[i];
                }
                KingdomsDamageFlame entries[6]{};
                for (unsigned i = 0; i < 6; ++i)
                    entries[i].sequence = 1 + (c.pools_tokens[i] - c.pools_tokens[2]) / 48;
                fx::DamageFlamePools pools{};
                pools.entries = entries;
                pools.sequences = sequences;
                pools.pools[0] = {
                    static_cast<int32_t>(c.size0), 1 + static_cast<uint32_t>(c.pool0.offset) / 4
                };
                pools.pools[1] = {
                    static_cast<int32_t>(c.size1), 1 + static_cast<uint32_t>(c.pool1.offset) / 4
                };
                pools.pools[2] = {
                    static_cast<int32_t>(c.size2), 1 + static_cast<uint32_t>(c.pool2.offset) / 4
                };
                fx::render_spawn_spray_variants(
                    list, store, seed, c.request, point, c.variant, pools
                );
                check_stream(c, variant_calls, variant_stream, seed);
            }
        );
    }
}

void check_emitter_lifetime() {
    for (const auto& c : make_spray_cases) {
        fx::SprayEmitter expected{};
        expected.list.sentinel = 0;
        fx::ParticleNode<fx::SprayParticle> sentinel{};
        uint32_t copied[3]{};
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = make_spray_changes[c.first_change + i];
            if (change.buffer == make_spray_emitter)
                write_byte(expected, change.offset, change.value);
            else if (change.buffer == make_spray_nodes)
                write_byte(sentinel, change.offset, change.value);
            else {
                OA_CHECK(change.buffer == make_spray_copy);
                write_byte(copied, change.offset, change.value);
            }
        }
        fx::ParticleNode<fx::SprayParticle> nodes[4]{};
        fx::ParticleVertex vertices[3]{};
        uint32_t colours[3]{};
        fx::SprayStore store{{nodes}, vertices, colours};
        fx::SprayEmitter emitter{};
        emitter.list.sentinel = 0;
        emitter.list.count = 1;
        emitter.cap_high = 255;
        store.drops.free_head = 1;
        auto& result = emitter.construct(store, c.cap, std::span(c.colours_values).first(c.size));
        OA_CHECK(&result == &emitter && c.result.buffer == c.emitter_ref.buffer);
        OA_CHECK(store.drops.free_head == 0);
        OA_CHECK(expected.list.calls != 0);
        OA_CHECK(emitter.list.sentinel == 1 && expected.list.sentinel == c.vertices_tokens[0]);
        OA_CHECK(nodes[0].next == 1 && sentinel.next == c.vertices_tokens[0]);
        OA_CHECK(nodes[0].previous == 1 && sentinel.previous == c.vertices_tokens[0]);
        OA_CHECK(
            emitter.list.count == expected.list.count && emitter.list.cap == expected.list.cap
        );
        OA_CHECK(emitter.cap_high == expected.cap_high);
        OA_CHECK(emitter.vertex_begin == (expected.vertex_begin ? 1u : 0u));
        OA_CHECK(emitter.vertex_end == emitter.vertex_begin);
        OA_CHECK(expected.vertex_end == expected.vertex_begin);
        OA_CHECK(
            emitter.vertex_limit - emitter.vertex_begin ==
            expected.vertex_limit - expected.vertex_begin
        );
        OA_CHECK(emitter.palette == 1 && expected.palette == c.vertices_tokens[2]);
        OA_CHECK(emitter.colour_count == expected.colour_count);
        OA_CHECK(std::memcmp(colours, copied, sizeof colours) == 0);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = make_spray_calls[c.first_call + i];
            if (call.called == make_spray_calls_release)
                OA_CHECK(call.arguments[0].offset == 0);
            else if (call.result.buffer == make_spray_vertices)
                OA_CHECK(call.arguments[0].offset == emitter.vertex_limit - emitter.vertex_begin);
            else {
                OA_CHECK(call.result.buffer == make_spray_copy);
                OA_CHECK(call.arguments[0].offset == emitter.colour_count * 4);
            }
        }
    }

    for (const auto& c : release_spray_cases) {
        auto expected_nodes = initial_nodes<fx::SprayParticle>(c);
        auto nodes = expected_nodes;
        resolve_links(nodes, c.emitter_base);
        fx::ParticleVertex vertices[3]{};
        uint32_t colours[3]{};
        fx::SprayStore store{{nodes}, vertices, colours};
        fx::SprayEmitter emitter{};
        emitter.list.cap = c.emitter_cap;
        emitter.list.count = c.emitter_live;
        emitter.vertex_begin = 1;
        emitter.vertex_end = 33;
        emitter.vertex_limit = 97;
        emitter.colour_count = c.emitter_size;
        emitter.palette = 1;
        auto expected = emitter;
        expected.list.sentinel = c.emitter_base;
        expected.vertex_begin = c.emitter_buffers[0];
        expected.vertex_end = c.emitter_buffers[1];
        expected.vertex_limit = c.emitter_buffers[2];
        expected.palette = c.emitter_buffers[3];
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = release_spray_changes[c.first_change + i];
            if (change.buffer == release_spray_emitter)
                write_byte(expected, change.offset, change.value);
            else {
                OA_CHECK(change.buffer == release_spray_nodes);
                write_byte(expected_nodes, change.offset, change.value);
            }
        }
        resolve_links(expected_nodes, c.emitter_base);
        emitter.destroy(store);
        OA_CHECK(store.drops.free_head == 1);
        OA_CHECK(std::memcmp(&nodes, &expected_nodes, sizeof(nodes)) == 0);
        OA_CHECK(emitter.list.sentinel == expected.list.sentinel);
        OA_CHECK(emitter.list.count == expected.list.count);
        OA_CHECK(emitter.vertex_begin == expected.vertex_begin);
        OA_CHECK(emitter.vertex_end == expected.vertex_end);
        OA_CHECK(emitter.vertex_limit == expected.vertex_limit);
        OA_CHECK(emitter.colour_count == expected.colour_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = release_spray_calls[c.first_call + i];
            OA_CHECK(call.called == release_spray_calls_release);
            if (call.arguments[0].buffer == release_spray_colours)
                OA_CHECK(store.colours.empty());
            else {
                OA_CHECK(call.arguments[0].buffer == release_spray_vertices);
                OA_CHECK(store.vertices.empty());
            }
        }
    }
}

void check_missing_storage_and_calls() {
    fx::ParticleNode<fx::SprayParticle> nodes[2]{};
    fx::ParticleVertex vertices[1]{};
    uint32_t palette[2]{};
    const uint32_t colours[] = {1, 2};
    fx::SprayEmitter emitter{};
    fx::SprayStore store{{nodes}, vertices, palette};
    oa::test::expect_abort_with("spray emitter store", [&] {
        store.drops.nodes = store.drops.nodes.first(1);
        emitter.construct(store, 1, colours);
    });
    oa::test::expect_abort_with("spray emitter store", [&] {
        store.vertices = {};
        emitter.construct(store, 1, colours);
    });
    oa::test::expect_abort_with("spray emitter store", [&] {
        store.colours = store.colours.first(1);
        emitter.construct(store, 1, colours);
    });
    emitter.construct(store, 1, colours);
    oa::test::expect_abort_with("spray colours", [&] {
        uint32_t seed{};
        store.colours = store.colours.first(1);
        fx::render_emit_on_random_heading(emitter, store, seed, 1, {});
    });
    oa::test::expect_abort_with("particle list", [&] {
        uint32_t seed{};
        store.drops.nodes = store.drops.nodes.first(1);
        fx::render_emit_on_random_heading(emitter, store, seed, 1, {});
    });
    oa::test::expect_abort_with("splash particle list", [] {
        fx::ParticleChain list{};
        fx::ParticleStore<fx::SplashParticle> spots{};
        fx::render_drop_oldest_particles(list, spots, 1, {}, 0);
    });
    oa::test::expect_abort_with("circle pictures", [] {
        fx::ParticleChain list{};
        list.cap = 1;
        fx::ParticleStore<fx::CircleParticle> circles{};
        uint32_t seed{};
        fx::render_emit_circle(list, circles, seed, 1, {}, 15, 65536, {});
    });
    oa::test::expect_abort_with("damage flame sequence", [] {
        fx::DamageFlame flame{};
        fx::render_init_spray_particle(flame, {}, 1, {});
    });
    auto game = std::make_unique<KingdomsGame>();
    view::SpriteHooks hooks{};
    fx::SmokePuff puff{};
    const auto draw = [&] { fx::render_draw_smoke_sprite(*game, {}, puff, hooks); };
    oa::test::expect_abort_with("sequence", draw);
    oa::formats::gaf::Sequence picture{};
    picture.frames.resize(1);
    hooks.context = &picture;
    hooks.sequence = [](void* context, oa_ref32) -> const oa::formats::gaf::Sequence& {
        return *static_cast<const oa::formats::gaf::Sequence*>(context);
    };
    oa::test::expect_abort_with("draw_scene_node", draw);
    puff.frame = 1;
    oa::test::expect_abort_with("particle frame\n", draw);
}

} // namespace

int main() {
    check_particle_records();
    check_draw_and_fall();
    check_build_particle_blocks();
    check_batches();
    check_emitter_lifetime();
    check_missing_storage_and_calls();
    return oa::test::check_exit_status();
}

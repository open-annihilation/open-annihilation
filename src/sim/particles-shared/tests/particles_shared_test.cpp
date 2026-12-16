// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/particles_shared.hpp"
#include "oa/sim/particles_shared/emit_sfx.hpp"
#include "oa/test/check.hpp"
#include <array>
#include <cstring>
#include <span>

namespace {
using namespace oa::sim::particles_shared;

// A small world with integer sprite handles, reordered tags and extra fields
// between the coordinates. Its last layer wraps after two emitters.
struct Point {
    int32_t x{}, y{}, z{};
};

struct Particle {
    uint32_t guard{12345};
    int32_t color{}, expire_tick{}, unread_word{};
    Point delta{}, target{};
    uint32_t sequence{};
    int32_t frame{}, period{}, frame_period{}, step{}, step_period{};
    int32_t low{}, high{}, value{}, value_delta{}, phase{};
    int32_t hold{}, remaining{}, last_frame{};
    Point position{};
};

struct Types {
    using FixedVec3 = Point;
    using Sequence = uint32_t;
    using NanoParticle = Particle;
    using FlameParticle = Particle;
    using SmokeParticle = Particle;
    using TrailParticle = Particle;
    using WakeParticle = Particle;

    enum class Fx { flamestream, smoke_2, smoke_1 };
    enum class EmitterKind { smoke, feature_smoke, wake, flame, nano, teleport_trail };
    enum class DrawKind { pixel, sprite };

    struct ParticleDraw {
        DrawKind kind{};
        uint32_t sequence{};
        int32_t frame{};
        uint8_t color{};
        Point motion{}, position{};
        bool sight_gated{true};
    };

    struct Box {
        Point low{}, high{};
    };

    struct Game {
        Point wind_vector{};
        int32_t gravity{7}, sea_level{10};
        uint32_t tick{90};
    };

    struct EffectHost {
        void* context{};
        int32_t (*lcg_rand)(void*){};
        int32_t (*grid_height)(void*, const Point&){};
    };

    struct Emitter {
        ParticleList particles{};
        int32_t interval{}, variant{}, hold{}, frame_cap{};
        Point target{}, origin_extent{}, target_extent{};
        uint32_t next_spawn{}, deadline{};
        Point origin{}, delta{};
        EmitterKind kind{};
    };

    struct EffectWorld {
        struct Layer {
            uint32_t count{}, head{};
        } layers[2]{};

        uint32_t fx[3]{9, 16, 12};
        uint32_t pool_capacity{3}, pooled_emitters{}, evict_above{1}, layer_slots{2};
        bool emitters_refused{};
        ParticlePool<Particle, 4> smoke{}, nano{}, flame{}, wake{}, trail{};

        struct {
            Emitter slots[4]{};
        } emitter_block{};
    };

    static int32_t frame_count(Sequence sequence) { return static_cast<int32_t>(sequence); }

    static constexpr bool spawn_stationary_on_zero_divisor = true;
    static constexpr int32_t default_smoke_hold = 3, smoke_rise = 6, feature_smoke_rise = 10,
                             smoke_wind_drift = 5, feature_smoke_interval = 4,
                             feature_smoke_duration = 25;
    static constexpr int32_t nano_stream_count = 2, nano_lifetime = 1, nano_step_length = 65536,
                             nano_palette_base = 33, nano_unread_word = 17;
    static constexpr int32_t wake_lifetime_periods = 2, wake_jitter_span = 7, wake_ramp_low = 11,
                             wake_ramp_high = 13;
    static constexpr int32_t spark_jitter_span = 5;
    static constexpr int32_t trail_respawn_ticks = 2;
};

using Effects = System<Types>;

// Reference cases, generated: set ntrkhgmypq, 3 cases. Do not edit by hand.
enum SmokeDeadlineBuffer : int8_t { smoke_deadline_emitter, smoke_deadline_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SmokeDeadlineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SmokeDeadlineCase {
    SmokeDeadlineRef self{};
    uint32_t emitter_deadline{};
    uint32_t game_tick{};
    SmokeDeadlineRef match{};
    uint32_t result{};
};

inline constexpr SmokeDeadlineCase smoke_deadline_cases[] = {
    {{smoke_deadline_emitter, 0}, 90u, 90u, {smoke_deadline_game, 0}, 0u},
    {{smoke_deadline_emitter, 0}, 90u, 91u, {smoke_deadline_game, 0}, 1u},
    {{smoke_deadline_emitter, 0}, 90u, 89u, {smoke_deadline_game, 0}, 0u},
};

// End of reference cases ntrkhgmypq.
// Reference cases, generated: set rrnvjmyhxp, 3 cases. Do not edit by hand.
enum SmokeStartBuffer : int8_t { smoke_start_puff, smoke_start_origin };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SmokeStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SmokeStartCase {
    SmokeStartRef puff_ref{};
    SmokeStartRef origin_ref{};
    int32_t period{};
    int32_t limit{};
    uint8_t kind{};
    uint8_t steam{};
    int32_t origin_point[3]{};
    SmokeStartRef result{};
    /// Index into smoke_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SmokeStartCase smoke_start_cases[] = {
    {{smoke_start_puff, 0},
     {smoke_start_origin, 0},
     8,
     5,
     0u,
     0u,
     {-2147483640, 74565, 2147483633},
     {smoke_start_puff, 0},
     0,
     30},
    {{smoke_start_puff, 0},
     {smoke_start_origin, 0},
     -3,
     12,
     253u,
     136u,
     {-2147483640, 74565, 2147483633},
     {smoke_start_puff, 0},
     30,
     30},
    {{smoke_start_puff, 0},
     {smoke_start_origin, 0},
     0,
     0,
     1u,
     0u,
     {-2147483640, 74565, 2147483633},
     {smoke_start_puff, 0},
     60,
     30},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SmokeStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SmokeStartChange smoke_start_changes[] = {
    {smoke_start_puff, 0, 0x00},  {smoke_start_puff, 1, 0x08},  {smoke_start_puff, 2, 0x00},
    {smoke_start_puff, 3, 0x00},  {smoke_start_puff, 4, 0x80},  {smoke_start_puff, 5, 0x45},
    {smoke_start_puff, 6, 0x23},  {smoke_start_puff, 7, 0x01},  {smoke_start_puff, 8, 0x00},
    {smoke_start_puff, 9, 0xf1},  {smoke_start_puff, 10, 0xff}, {smoke_start_puff, 11, 0xff},
    {smoke_start_puff, 12, 0x7f}, {smoke_start_puff, 13, 0x08}, {smoke_start_puff, 14, 0x00},
    {smoke_start_puff, 15, 0x00}, {smoke_start_puff, 16, 0x00}, {smoke_start_puff, 17, 0x05},
    {smoke_start_puff, 18, 0x00}, {smoke_start_puff, 19, 0x00}, {smoke_start_puff, 20, 0x00},
    {smoke_start_puff, 21, 0x08}, {smoke_start_puff, 22, 0x00}, {smoke_start_puff, 23, 0x00},
    {smoke_start_puff, 24, 0x00}, {smoke_start_puff, 25, 0x00}, {smoke_start_puff, 26, 0x00},
    {smoke_start_puff, 27, 0x00}, {smoke_start_puff, 28, 0x00}, {smoke_start_puff, 29, 0x00},
    {smoke_start_puff, 0, 0xfd},  {smoke_start_puff, 1, 0x08},  {smoke_start_puff, 2, 0x00},
    {smoke_start_puff, 3, 0x00},  {smoke_start_puff, 4, 0x80},  {smoke_start_puff, 5, 0x45},
    {smoke_start_puff, 6, 0x23},  {smoke_start_puff, 7, 0x01},  {smoke_start_puff, 8, 0x00},
    {smoke_start_puff, 9, 0xf1},  {smoke_start_puff, 10, 0xff}, {smoke_start_puff, 11, 0xff},
    {smoke_start_puff, 12, 0x7f}, {smoke_start_puff, 13, 0xfd}, {smoke_start_puff, 14, 0xff},
    {smoke_start_puff, 15, 0xff}, {smoke_start_puff, 16, 0xff}, {smoke_start_puff, 17, 0x0c},
    {smoke_start_puff, 18, 0x00}, {smoke_start_puff, 19, 0x00}, {smoke_start_puff, 20, 0x00},
    {smoke_start_puff, 21, 0xfd}, {smoke_start_puff, 22, 0xff}, {smoke_start_puff, 23, 0xff},
    {smoke_start_puff, 24, 0xff}, {smoke_start_puff, 25, 0x00}, {smoke_start_puff, 26, 0x00},
    {smoke_start_puff, 27, 0x00}, {smoke_start_puff, 28, 0x00}, {smoke_start_puff, 29, 0x88},
    {smoke_start_puff, 0, 0x01},  {smoke_start_puff, 1, 0x08},  {smoke_start_puff, 2, 0x00},
    {smoke_start_puff, 3, 0x00},  {smoke_start_puff, 4, 0x80},  {smoke_start_puff, 5, 0x45},
    {smoke_start_puff, 6, 0x23},  {smoke_start_puff, 7, 0x01},  {smoke_start_puff, 8, 0x00},
    {smoke_start_puff, 9, 0xf1},  {smoke_start_puff, 10, 0xff}, {smoke_start_puff, 11, 0xff},
    {smoke_start_puff, 12, 0x7f}, {smoke_start_puff, 13, 0x00}, {smoke_start_puff, 14, 0x00},
    {smoke_start_puff, 15, 0x00}, {smoke_start_puff, 16, 0x00}, {smoke_start_puff, 17, 0x00},
    {smoke_start_puff, 18, 0x00}, {smoke_start_puff, 19, 0x00}, {smoke_start_puff, 20, 0x00},
    {smoke_start_puff, 21, 0x00}, {smoke_start_puff, 22, 0x00}, {smoke_start_puff, 23, 0x00},
    {smoke_start_puff, 24, 0x00}, {smoke_start_puff, 25, 0x00}, {smoke_start_puff, 26, 0x00},
    {smoke_start_puff, 27, 0x00}, {smoke_start_puff, 28, 0x00}, {smoke_start_puff, 29, 0x00},
};

// End of reference cases rrnvjmyhxp.
// Reference cases, generated: set hynntnvsyj, 9 cases. Do not edit by hand.
enum SmokeWindBuffer : int8_t { smoke_wind_puff, smoke_wind_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SmokeWindRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SmokeWindCase {
    const char* name{};
    SmokeWindRef puff_ref{};
    uint8_t puff_kind{};
    int32_t puff_position[3]{};
    int32_t puff_period{};
    int32_t puff_limit{};
    int32_t puff_delay{};
    int32_t puff_frame{};
    uint8_t puff_steam{};
    int32_t game_gravity{};
    int32_t game_wind_x{};
    int32_t game_wind_z{};
    SmokeWindRef match{};
    uint8_t result{};
    /// Index into smoke_wind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into smoke_wind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SmokeWindCase smoke_wind_cases[] = {
    {"hold",
     {smoke_wind_puff, 0},
     134u,
     {-2147483640, 74565, 2147483633},
     8,
     7,
     2,
     3,
     2u,
     27,
     -7,
     13,
     {smoke_wind_game, 0},
     1u,
     0,
     10,
     0,
     0},
    {"reload",
     {smoke_wind_puff, 0},
     134u,
     {-2147483640, 74565, 2147483633},
     9,
     7,
     1,
     3,
     2u,
     27,
     -7,
     13,
     {smoke_wind_game, 0},
     1u,
     10,
     11,
     0,
     1},
    {"finish",
     {smoke_wind_puff, 0},
     134u,
     {-2147483640, 74565, 2147483633},
     9,
     7,
     1,
     6,
     2u,
     27,
     -7,
     13,
     {smoke_wind_game, 0},
     0u,
     21,
     11,
     1,
     1},
    {"zero limit during hold",
     {smoke_wind_puff, 0},
     134u,
     {-2147483640, 74565, 2147483633},
     8,
     0,
     4,
     0,
     2u,
     27,
     -7,
     13,
     {smoke_wind_game, 0},
     1u,
     32,
     10,
     2,
     0},
    {"zero limit",
     {smoke_wind_puff, 0},
     134u,
     {-2147483640, 74565, 2147483633},
     8,
     0,
     1,
     0,
     2u,
     27,
     -7,
     13,
     {smoke_wind_game, 0},
     1u,
     42,
     11,
     2,
     1},
    {"zero delay",
     {smoke_wind_puff, 0},
     134u,
     {-2147483640, 74565, 2147483633},
     0,
     8,
     0,
     0,
     2u,
     27,
     -7,
     13,
     {smoke_wind_game, 0},
     1u,
     53,
     13,
     3,
     0},
    {"signed half",
     {smoke_wind_puff, 0},
     134u,
     {-2147483640, 74565, 2147483633},
     -9,
     4,
     1,
     1,
     2u,
     27,
     -7,
     13,
     {smoke_wind_game, 0},
     1u,
     66,
     14,
     3,
     1},
    {"wrapped frame",
     {smoke_wind_puff, 0},
     134u,
     {-2147483640, 74565, 2147483633},
     8,
     2,
     1,
     2147483647,
     2u,
     27,
     -7,
     13,
     {smoke_wind_game, 0},
     1u,
     80,
     14,
     4,
     1},
    {"wrapped countdown",
     {smoke_wind_puff, 0},
     134u,
     {-2147483640, 74565, 2147483633},
     8,
     2,
     (-2147483647 - 1),
     0,
     2u,
     27,
     -7,
     13,
     {smoke_wind_game, 0},
     1u,
     94,
     13,
     5,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SmokeWindChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SmokeWindChange smoke_wind_changes[] = {
    {smoke_wind_puff, 1, 0xd0},  {smoke_wind_puff, 2, 0xff},  {smoke_wind_puff, 3, 0xff},
    {smoke_wind_puff, 4, 0x7f},  {smoke_wind_puff, 5, 0xb1},  {smoke_wind_puff, 9, 0x59},
    {smoke_wind_puff, 10, 0x00}, {smoke_wind_puff, 11, 0x00}, {smoke_wind_puff, 12, 0x80},
    {smoke_wind_puff, 21, 0x01}, {smoke_wind_puff, 1, 0xd0},  {smoke_wind_puff, 2, 0xff},
    {smoke_wind_puff, 3, 0xff},  {smoke_wind_puff, 4, 0x7f},  {smoke_wind_puff, 5, 0xb1},
    {smoke_wind_puff, 9, 0x59},  {smoke_wind_puff, 10, 0x00}, {smoke_wind_puff, 11, 0x00},
    {smoke_wind_puff, 12, 0x80}, {smoke_wind_puff, 21, 0x07}, {smoke_wind_puff, 25, 0x04},
    {smoke_wind_puff, 1, 0xd0},  {smoke_wind_puff, 2, 0xff},  {smoke_wind_puff, 3, 0xff},
    {smoke_wind_puff, 4, 0x7f},  {smoke_wind_puff, 5, 0xb1},  {smoke_wind_puff, 9, 0x59},
    {smoke_wind_puff, 10, 0x00}, {smoke_wind_puff, 11, 0x00}, {smoke_wind_puff, 12, 0x80},
    {smoke_wind_puff, 21, 0x04}, {smoke_wind_puff, 25, 0x07}, {smoke_wind_puff, 1, 0xd0},
    {smoke_wind_puff, 2, 0xff},  {smoke_wind_puff, 3, 0xff},  {smoke_wind_puff, 4, 0x7f},
    {smoke_wind_puff, 5, 0xb1},  {smoke_wind_puff, 9, 0x59},  {smoke_wind_puff, 10, 0x00},
    {smoke_wind_puff, 11, 0x00}, {smoke_wind_puff, 12, 0x80}, {smoke_wind_puff, 21, 0x03},
    {smoke_wind_puff, 1, 0xd0},  {smoke_wind_puff, 2, 0xff},  {smoke_wind_puff, 3, 0xff},
    {smoke_wind_puff, 4, 0x7f},  {smoke_wind_puff, 5, 0xb1},  {smoke_wind_puff, 9, 0x59},
    {smoke_wind_puff, 10, 0x00}, {smoke_wind_puff, 11, 0x00}, {smoke_wind_puff, 12, 0x80},
    {smoke_wind_puff, 21, 0x06}, {smoke_wind_puff, 25, 0x01}, {smoke_wind_puff, 1, 0xd0},
    {smoke_wind_puff, 2, 0xff},  {smoke_wind_puff, 3, 0xff},  {smoke_wind_puff, 4, 0x7f},
    {smoke_wind_puff, 5, 0xb1},  {smoke_wind_puff, 9, 0x59},  {smoke_wind_puff, 10, 0x00},
    {smoke_wind_puff, 11, 0x00}, {smoke_wind_puff, 12, 0x80}, {smoke_wind_puff, 21, 0xff},
    {smoke_wind_puff, 22, 0xff}, {smoke_wind_puff, 23, 0xff}, {smoke_wind_puff, 24, 0xff},
    {smoke_wind_puff, 1, 0xd0},  {smoke_wind_puff, 2, 0xff},  {smoke_wind_puff, 3, 0xff},
    {smoke_wind_puff, 4, 0x7f},  {smoke_wind_puff, 5, 0xb1},  {smoke_wind_puff, 9, 0x59},
    {smoke_wind_puff, 10, 0x00}, {smoke_wind_puff, 11, 0x00}, {smoke_wind_puff, 12, 0x80},
    {smoke_wind_puff, 21, 0xfb}, {smoke_wind_puff, 22, 0xff}, {smoke_wind_puff, 23, 0xff},
    {smoke_wind_puff, 24, 0xff}, {smoke_wind_puff, 25, 0x02}, {smoke_wind_puff, 1, 0xd0},
    {smoke_wind_puff, 2, 0xff},  {smoke_wind_puff, 3, 0xff},  {smoke_wind_puff, 4, 0x7f},
    {smoke_wind_puff, 5, 0xb1},  {smoke_wind_puff, 9, 0x59},  {smoke_wind_puff, 10, 0x00},
    {smoke_wind_puff, 11, 0x00}, {smoke_wind_puff, 12, 0x80}, {smoke_wind_puff, 21, 0x07},
    {smoke_wind_puff, 25, 0x00}, {smoke_wind_puff, 26, 0x00}, {smoke_wind_puff, 27, 0x00},
    {smoke_wind_puff, 28, 0x80}, {smoke_wind_puff, 1, 0xd0},  {smoke_wind_puff, 2, 0xff},
    {smoke_wind_puff, 3, 0xff},  {smoke_wind_puff, 4, 0x7f},  {smoke_wind_puff, 5, 0xb1},
    {smoke_wind_puff, 9, 0x59},  {smoke_wind_puff, 10, 0x00}, {smoke_wind_puff, 11, 0x00},
    {smoke_wind_puff, 12, 0x80}, {smoke_wind_puff, 21, 0xff}, {smoke_wind_puff, 22, 0xff},
    {smoke_wind_puff, 23, 0xff}, {smoke_wind_puff, 24, 0x7f},
};

enum SmokeWindCalled : uint8_t { smoke_wind_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SmokeWindCall {
    SmokeWindCalled called{};
    uint8_t argument_count{};
    SmokeWindRef arguments[1]{};
    SmokeWindRef result{};
};

inline constexpr SmokeWindCall smoke_wind_calls[] = {
    {smoke_wind_calls_draw, 0, {}, {-1, 32767}},
    {smoke_wind_calls_draw, 0, {}, {-1, 0}},
    {smoke_wind_calls_draw, 0, {}, {-1, 16384}},
    {smoke_wind_calls_draw, 0, {}, {-1, 13246}},
    {smoke_wind_calls_draw, 0, {}, {-1, 24636}},
};
// End of reference cases hynntnvsyj.

struct PuffTypes : Types {
    static constexpr int32_t smoke_wind_drift = 8;
};

#pragma pack(push, 1)

struct FlaggedPuff {
    uint8_t kind{};

    struct {
        int32_t x{}, y{}, z{};
    } position;

    int32_t period{}, limit{}, countdown{}, frame{};
    uint8_t steam{};
};

#pragma pack(pop)

template <class Puff>
void smoke_puffs() {
    static_assert(sizeof(Puff) == 30);
    using Bytes = std::array<uint8_t, sizeof(Puff)>;
    using Puffs = System<PuffTypes>;
    for (const auto& c : smoke_start_cases) {
        Bytes expected{};
        expected.fill(0xa5);
        auto p = std::bit_cast<Puff>(expected);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = smoke_start_changes[c.first_change + i];
            expected.at(change.offset) = change.value;
        }
        const decltype(p.position) origin{c.origin_point[0], c.origin_point[1], c.origin_point[2]};
        auto& started = Puffs::init_puff(p, origin, c.period, c.limit, c.kind, c.steam);
        OA_CHECK(&started == &p);
        OA_CHECK(std::bit_cast<Bytes>(p) == expected);
    }
    for (const auto& c : smoke_wind_cases) {
        Puff p{
            c.puff_kind,
            {c.puff_position[0], c.puff_position[1], c.puff_position[2]},
            c.puff_period,
            c.puff_limit,
            c.puff_delay,
            c.puff_frame,
            c.puff_steam
        };
        auto expected = std::bit_cast<Bytes>(p);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = smoke_wind_changes[c.first_change + i];
            expected.at(change.offset) = change.value;
        }
        Types::Game game{};
        game.wind_vector = {c.game_wind_x, 0, c.game_wind_z};
        game.gravity = c.game_gravity;

        struct Draw {
            uint32_t count{};
            int32_t value{};
        } draw;

        if (c.call_count != 0)
            draw.value = static_cast<int32_t>(smoke_wind_calls[c.first_call].result.offset);
        const Types::EffectHost host{
            &draw,
            [](void* state) {
                auto& source = *static_cast<Draw*>(state);
                ++source.count;
                return source.value;
            },
            nullptr
        };
        OA_CHECK(static_cast<uint8_t>(Puffs::drift_puff(p, game, host, 4)) == c.result);
        OA_CHECK(draw.count == c.call_count);
        OA_CHECK(std::bit_cast<Bytes>(p) == expected);
    }
}

void smoke_deadlines() {
    for (const auto& c : smoke_deadline_cases) {
        Types::Game game{};
        game.tick = c.game_tick;
        auto e = Effects::make_smoke_emitter(Types::EmitterKind::smoke, game);
        e.deadline = c.emitter_deadline;
        OA_CHECK(static_cast<uint32_t>(Effects::finished(e, game)) == c.result);
    }
}

// Reference cases, generated: set xghyhtnmzz, 3 cases. Do not edit by hand.
enum SteamLimitBuffer : int8_t { steam_limit_puff };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SteamLimitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SteamLimitCase {
    SteamLimitRef self{};
    uint32_t tick{};
    int32_t puff_last{};
    int32_t puff_frame{};
    uint8_t result{};
};

inline constexpr SteamLimitCase steam_limit_cases[] = {
    {{steam_limit_puff, 0}, 95u, 7, 6, 0u},
    {{steam_limit_puff, 0}, 95u, 7, 7, 1u},
    {{steam_limit_puff, 0}, 95u, 7, 8, 1u},
};
// End of reference cases xghyhtnmzz.

void steam_limits() {
    for (const auto& c : steam_limit_cases) {
        Types::Game game{};
        game.tick = c.tick;
        Particle p{};
        Effects::init_puff(p, Point{}, 2, c.puff_last);
        p.frame = c.puff_frame;
        // The delay keeps the frame unchanged so the expiry check sees this frame.
        OA_CHECK(Effects::step_feature_puff(p, game, {}) == (c.result == 0));
    }
}

// Reference cases, generated: set hknvzznhrk, 3 cases. Do not edit by hand.
enum StepNanoBuffer : int8_t { step_nano_particle };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepNanoRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepNanoCase {
    StepNanoRef self{};
    int32_t particle_position[3]{};
    int32_t particle_delta[3]{};
    int32_t particle_color{};
    /// Index into step_nano_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StepNanoCase step_nano_cases[] = {
    {{step_nano_particle, 0}, {2147483647, 0, -100}, {1, -1, 300}, 167, 0, 13},
    {{step_nano_particle, 0}, {10, 20, 30}, {1, 2, -3}, 166, 13, 4},
    {{step_nano_particle, 0}, {-2, -8, 13}, {200, 20, 0}, 183, 17, 9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepNanoChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepNanoChange step_nano_changes[] = {
    {step_nano_particle, 0, 0x00},  {step_nano_particle, 1, 0x00},  {step_nano_particle, 2, 0x00},
    {step_nano_particle, 3, 0x80},  {step_nano_particle, 4, 0xff},  {step_nano_particle, 5, 0xff},
    {step_nano_particle, 6, 0xff},  {step_nano_particle, 7, 0xff},  {step_nano_particle, 8, 0xc8},
    {step_nano_particle, 9, 0x00},  {step_nano_particle, 10, 0x00}, {step_nano_particle, 11, 0x00},
    {step_nano_particle, 40, 0xa1}, {step_nano_particle, 0, 0x0b},  {step_nano_particle, 4, 0x16},
    {step_nano_particle, 8, 0x1b},  {step_nano_particle, 40, 0xa7}, {step_nano_particle, 0, 0xc6},
    {step_nano_particle, 1, 0x00},  {step_nano_particle, 2, 0x00},  {step_nano_particle, 3, 0x00},
    {step_nano_particle, 4, 0x0c},  {step_nano_particle, 5, 0x00},  {step_nano_particle, 6, 0x00},
    {step_nano_particle, 7, 0x00},  {step_nano_particle, 40, 0xb1},
};
// End of reference cases hknvzznhrk.

// The reference cases describe the compact form. Compare every changed
// byte after stepping the wider record, including the colour wrap.
struct Nano {
    Point position{}, target{}, delta{};
    int32_t unread_word{}, color{}, expire_tick{};
};

static_assert(sizeof(Nano) == 48 && offsetof(Nano, delta) == 24 && offsetof(Nano, color) == 40);

void nano_steps() {
    for (const auto& c : step_nano_cases) {
        Particle p{};
        p.position = {c.particle_position[0], c.particle_position[1], c.particle_position[2]};
        p.delta = {c.particle_delta[0], c.particle_delta[1], c.particle_delta[2]};
        p.color = c.particle_color;
        auto compact = [&]() {
            return Nano{p.position, p.target, p.delta, p.unread_word, p.color, p.expire_tick};
        };
        auto expected = std::bit_cast<std::array<uint8_t, sizeof(Nano)>>(compact());
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = step_nano_changes[c.first_change + i];
            expected.at(change.offset) = change.value;
        }
        Effects::step_nano(p);
        const auto actual = compact();
        OA_CHECK(std::memcmp(&actual, expected.data(), sizeof(actual)) == 0);
        OA_CHECK(p.guard == 12345);
    }
}

// Reference cases, generated: set jyzqmpzjyx, 5 cases. Do not edit by hand.
enum EnergyWalkBuffer : int8_t { energy_walk_em, energy_walk_nodes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnergyWalkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EnergyWalkCase {
    EnergyWalkRef em_ref{};
    EnergyWalkRef em_head{};
    uint32_t em_count{};
    EnergyWalkRef nodes_links0[2]{};
    EnergyWalkRef nodes_links1[2]{};
    EnergyWalkRef nodes_links2[2]{};
    EnergyWalkRef nodes_links3[2]{};
    uint32_t free_head{};
    uint8_t result{};
    bool free_head_written{};
    uint32_t free_head_after{};
    /// Index into energy_walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into energy_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EnergyWalkCase energy_walk_cases[] = {
    {{energy_walk_em, 0},
     {energy_walk_nodes, 0},
     0u,
     {{energy_walk_nodes, 0}, {energy_walk_nodes, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     99u,
     0u,
     false,
     0,
     0,
     0,
     0,
     0},
    {{energy_walk_em, 0},
     {energy_walk_nodes, 0},
     3u,
     {{energy_walk_nodes, 48}, {energy_walk_nodes, 144}},
     {{energy_walk_nodes, 96}, {energy_walk_nodes, 0}},
     {{energy_walk_nodes, 144}, {energy_walk_nodes, 48}},
     {{energy_walk_nodes, 0}, {energy_walk_nodes, 96}},
     99u,
     1u,
     false,
     0,
     0,
     0,
     0,
     3},
    {{energy_walk_em, 0},
     {energy_walk_nodes, 0},
     3u,
     {{energy_walk_nodes, 48}, {energy_walk_nodes, 144}},
     {{energy_walk_nodes, 96}, {energy_walk_nodes, 0}},
     {{energy_walk_nodes, 144}, {energy_walk_nodes, 48}},
     {{energy_walk_nodes, 0}, {energy_walk_nodes, 96}},
     99u,
     0u,
     true,
     939528592u,
     0,
     10,
     3,
     3},
    {{energy_walk_em, 0},
     {energy_walk_nodes, 0},
     3u,
     {{energy_walk_nodes, 48}, {energy_walk_nodes, 144}},
     {{energy_walk_nodes, 96}, {energy_walk_nodes, 0}},
     {{energy_walk_nodes, 144}, {energy_walk_nodes, 48}},
     {{energy_walk_nodes, 0}, {energy_walk_nodes, 96}},
     99u,
     1u,
     true,
     939528592u,
     10,
     9,
     6,
     3},
    {{energy_walk_em, 0},
     {energy_walk_nodes, 0},
     3u,
     {{energy_walk_nodes, 48}, {energy_walk_nodes, 144}},
     {{energy_walk_nodes, 96}, {energy_walk_nodes, 0}},
     {{energy_walk_nodes, 144}, {energy_walk_nodes, 48}},
     {{energy_walk_nodes, 0}, {energy_walk_nodes, 96}},
     99u,
     1u,
     true,
     939528544u,
     19,
     6,
     9,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EnergyWalkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EnergyWalkChange energy_walk_changes[] = {
    {energy_walk_em, 12, 0x00},     {energy_walk_nodes, 0, 0x00},   {energy_walk_nodes, 4, 0x00},
    {energy_walk_nodes, 48, 0x63},  {energy_walk_nodes, 49, 0x00},  {energy_walk_nodes, 51, 0x00},
    {energy_walk_nodes, 96, 0x30},  {energy_walk_nodes, 100, 0x00}, {energy_walk_nodes, 144, 0x60},
    {energy_walk_nodes, 148, 0x00}, {energy_walk_em, 12, 0x01},     {energy_walk_nodes, 0, 0x60},
    {energy_walk_nodes, 4, 0x60},   {energy_walk_nodes, 48, 0x63},  {energy_walk_nodes, 49, 0x00},
    {energy_walk_nodes, 51, 0x00},  {energy_walk_nodes, 96, 0x00},  {energy_walk_nodes, 100, 0x00},
    {energy_walk_nodes, 144, 0x30}, {energy_walk_em, 12, 0x02},     {energy_walk_nodes, 48, 0x90},
    {energy_walk_nodes, 96, 0x63},  {energy_walk_nodes, 97, 0x00},  {energy_walk_nodes, 99, 0x00},
    {energy_walk_nodes, 148, 0x30},
};

enum EnergyWalkCalled : uint8_t { energy_walk_calls_step };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EnergyWalkCall {
    EnergyWalkCalled called{};
    uint8_t argument_count{};
    EnergyWalkRef arguments[1]{};
    EnergyWalkRef result{};
};

inline constexpr EnergyWalkCall energy_walk_calls[] = {
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 56}}, {-1, 1}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 104}}, {-1, 1}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 152}}, {-1, 1}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 56}}, {-1, 0}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 104}}, {-1, 0}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 152}}, {-1, 0}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 56}}, {-1, 0}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 104}}, {-1, 1}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 152}}, {-1, 256}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 56}}, {-1, 257}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 104}}, {-1, 256}},
    {energy_walk_calls_step, 1, {{energy_walk_nodes, 152}}, {-1, 1}},
};
// End of reference cases jyzqmpzjyx.

// The two ring walks have the same five cases. The links in the cases are
// 48 bytes apart. Our slots are one-based and have a different stride.
struct RingNode {
    uint32_t next{}, previous{};
    Particle particle{};
};

struct RingStorage {
    std::span<RingNode> nodes{};
    uint32_t free_head{};
};

struct Chain {
    uint32_t sentinel{}, count{};
};

void ring_steps() {
    constexpr uint32_t stride = 48;
    // The all-expired case returns the last node to the free chain last.
    constexpr uint32_t base = energy_walk_cases[2].free_head_after - 3 * stride;
    const auto slot = [](EnergyWalkRef ref) {
        return ref.buffer == energy_walk_nodes ? 1U + static_cast<uint32_t>(ref.offset) / stride
                                               : static_cast<uint32_t>(ref.offset);
    };
    for (const auto& c : energy_walk_cases) {
        std::array<RingNode, 4> nodes{};
        RingStorage store{nodes, c.free_head};
        Chain chain{slot(c.em_head), c.em_count};
        const EnergyWalkRef* links[]{
            c.nodes_links0, c.nodes_links1, c.nodes_links2, c.nodes_links3
        };
        std::array<std::array<uint32_t, 2>, 4> expected{};
        for (uint32_t i = 0; i < nodes.size(); ++i) {
            nodes[i].next = slot(links[i][0]);
            nodes[i].previous = slot(links[i][1]);
            for (uint32_t j = 0; j < 2; ++j)
                if (links[i][j].buffer == energy_walk_nodes)
                    expected[i][j] = base + static_cast<uint32_t>(links[i][j].offset);
        }
        uint32_t count = c.em_count;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = energy_walk_changes[c.first_change + i];
            if (change.buffer == energy_walk_em) {
                OA_CHECK(change.offset == 12);
                count = change.value;
            } else {
                auto& pair = expected.at(change.offset / stride);
                auto bytes = std::bit_cast<std::array<uint8_t, 8>>(pair);
                bytes.at(change.offset % stride) = change.value;
                pair = std::bit_cast<std::array<uint32_t, 2>>(bytes);
            }
        }
        uint32_t calls = 0;
        const bool live = step_particles(store, chain, [&](Particle& p) {
            OA_CHECK(calls < c.call_count);
            if (calls >= c.call_count)
                return int64_t{0};
            const auto& call = energy_walk_calls[c.first_call + calls++];
            OA_CHECK(call.called == energy_walk_calls_step && call.argument_count == 1);
            const auto offset = static_cast<uint32_t>(call.arguments[0].offset);
            OA_CHECK(&p == &nodes.at(offset / stride).particle);
            return call.result.offset;
        });
        OA_CHECK(live == bool(c.result) && calls == c.call_count && chain.count == count);
        OA_CHECK(chain.sentinel == 1);
        auto index = [](uint32_t ref) { return ref < base ? ref : 1U + (ref - base) / stride; };
        OA_CHECK(store.free_head == (c.free_head_written ? index(c.free_head_after) : c.free_head));
        for (uint32_t i = 0; i < nodes.size(); ++i) {
            OA_CHECK(nodes[i].next == index(expected[i][0]));
            OA_CHECK(nodes[i].previous == index(expected[i][1]));
        }
        if (count == 2) {
            // Release the two survivors of the middle removal in their original order.
            const auto& empty = energy_walk_cases[2];
            uint32_t removed = 0;
            OA_CHECK(!step_particles(store, chain, [&](Particle& p) {
                OA_CHECK(&p == &nodes.at(removed == 0 ? 1 : 3).particle);
                return energy_walk_calls[empty.first_call + removed++].result.offset;
            }));
            OA_CHECK(removed == 2 && chain.count == 0 && store.free_head == 4);
            OA_CHECK(nodes[0].next == 1 && nodes[0].previous == 1);
            OA_CHECK(nodes[3].next == 2 && nodes[1].next == 3 && nodes[2].next == 99);
        }
    }
}

void forward_steps() {
    ParticlePool<int, 3> pool{};
    ParticleList list{};
    for (int value : {7, 8, 9})
        push_particle(pool, list, value);
    step_particles(pool, list, [](int value) { return value == 8; });
    OA_CHECK(list.first == 0 && list.last == 2 && pool.next[0] == 2 && pool.free_head == 1);
    push_particle(pool, list, 10);
    OA_CHECK(list.last == 1 && pool.next[2] == 1 && pool.records[1] == 10);
    std::array<int, 3> order{};
    std::size_t seen = 0;
    step_particles(pool, list, [&](int value) {
        order.at(seen++) = value;
        return true;
    });
    const std::array<int, 3> expected{7, 9, 10};
    OA_CHECK(order == expected && list.count == 0 && pool.live == 0);
    OA_CHECK(list.first == 65535 && list.last == 65535);
    OA_CHECK(
        pool.free_head == 1 && pool.next[1] == 2 && pool.next[2] == 0 && pool.next[0] == 65535
    );
}

// Reference cases, generated: set htnjjsxxjj, 2 cases. Do not edit by hand.
enum AimFlameBuffer : int8_t {
    aim_flame_emitter,
    aim_flame_dispatch,
    aim_flame_origin,
    aim_flame_target
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AimFlameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AimFlameCase {
    AimFlameRef emitter_ref{};
    AimFlameRef origin_ref{};
    AimFlameRef target_ref{};
    int32_t period{};
    int32_t duration{};
    AimFlameRef emitter_table{};
    int32_t emitter_delta[3]{};
    int32_t origin_point[3]{};
    int32_t target_point[3]{};
    /// Index into aim_flame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into aim_flame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AimFlameCase aim_flame_cases[] = {
    {{aim_flame_emitter, 0},
     {aim_flame_origin, 0},
     {aim_flame_target, 0},
     3,
     0,
     {aim_flame_dispatch, 0},
     {1, 2, 3},
     {1, 2, 3},
     {4, 5, 6},
     0,
     10,
     0,
     2},
    {{aim_flame_emitter, 0},
     {aim_flame_origin, 0},
     {aim_flame_target, 0},
     3,
     65536,
     {aim_flame_dispatch, 0},
     {1, 2, 3},
     {1, 2, 3},
     {4, 5, 6},
     10,
     10,
     2,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AimFlameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AimFlameChange aim_flame_changes[] = {
    {aim_flame_emitter, 28, 0x03}, {aim_flame_emitter, 32, 0x01}, {aim_flame_emitter, 36, 0x02},
    {aim_flame_emitter, 40, 0x03}, {aim_flame_emitter, 44, 0x04}, {aim_flame_emitter, 48, 0x05},
    {aim_flame_emitter, 52, 0x06}, {aim_flame_emitter, 56, 0x00}, {aim_flame_emitter, 60, 0x00},
    {aim_flame_emitter, 64, 0x00}, {aim_flame_emitter, 28, 0x03}, {aim_flame_emitter, 32, 0x01},
    {aim_flame_emitter, 36, 0x02}, {aim_flame_emitter, 40, 0x03}, {aim_flame_emitter, 44, 0x04},
    {aim_flame_emitter, 48, 0x05}, {aim_flame_emitter, 52, 0x06}, {aim_flame_emitter, 56, 0x00},
    {aim_flame_emitter, 60, 0x00}, {aim_flame_emitter, 64, 0x00},
};

enum AimFlameCalled : uint8_t { aim_flame_calls_deadline, aim_flame_calls_spawn };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AimFlameCall {
    AimFlameCalled called{};
    uint8_t argument_count{};
    AimFlameRef arguments[2]{};
    AimFlameRef result{};
};

inline constexpr AimFlameCall aim_flame_calls[] = {
    {aim_flame_calls_deadline, 2, {{aim_flame_emitter, 0}, {-1, 0}}, {-1, 0}},
    {aim_flame_calls_spawn, 1, {{aim_flame_emitter, 0}}, {-1, 0}},
    {aim_flame_calls_deadline, 2, {{aim_flame_emitter, 0}, {-1, 65536}}, {-1, 0}},
    {aim_flame_calls_spawn, 1, {{aim_flame_emitter, 0}}, {-1, 0}},
};

// End of reference cases htnjjsxxjj.
// Reference cases, generated: set mxtmsgvhxp, 2 cases. Do not edit by hand.
enum AimWakeBuffer : int8_t {
    aim_wake_emitter,
    aim_wake_dispatch,
    aim_wake_origin,
    aim_wake_target
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AimWakeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AimWakeCase {
    AimWakeRef emitter_ref{};
    AimWakeRef origin_ref{};
    AimWakeRef target_ref{};
    int32_t period{};
    int32_t duration{};
    int32_t lit{};
    AimWakeRef emitter_table{};
    int32_t emitter_delta[3]{};
    int32_t origin_point[3]{};
    int32_t target_point[3]{};
    /// Index into aim_wake_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into aim_wake_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AimWakeCase aim_wake_cases[] = {
    {{aim_wake_emitter, 0},
     {aim_wake_origin, 0},
     {aim_wake_target, 0},
     3,
     5,
     0,
     {aim_wake_dispatch, 0},
     {1, 2, 3},
     {1, 2, 3},
     {1, 2, 3},
     0,
     10,
     0,
     2},
    {{aim_wake_emitter, 0},
     {aim_wake_origin, 0},
     {aim_wake_target, 0},
     3,
     5,
     1,
     {aim_wake_dispatch, 0},
     {1, 2, 3},
     {1, 2, 3},
     {10001, 2, 3},
     10,
     13,
     2,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AimWakeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AimWakeChange aim_wake_changes[] = {
    {aim_wake_emitter, 28, 0x03}, {aim_wake_emitter, 32, 0x01}, {aim_wake_emitter, 36, 0x02},
    {aim_wake_emitter, 40, 0x03}, {aim_wake_emitter, 44, 0x01}, {aim_wake_emitter, 48, 0x02},
    {aim_wake_emitter, 52, 0x03}, {aim_wake_emitter, 56, 0x00}, {aim_wake_emitter, 60, 0x00},
    {aim_wake_emitter, 64, 0x00}, {aim_wake_emitter, 28, 0x03}, {aim_wake_emitter, 32, 0x01},
    {aim_wake_emitter, 36, 0x02}, {aim_wake_emitter, 40, 0x03}, {aim_wake_emitter, 44, 0x11},
    {aim_wake_emitter, 45, 0x27}, {aim_wake_emitter, 48, 0x02}, {aim_wake_emitter, 52, 0x03},
    {aim_wake_emitter, 56, 0xff}, {aim_wake_emitter, 57, 0x7f}, {aim_wake_emitter, 60, 0x00},
    {aim_wake_emitter, 64, 0x00}, {aim_wake_emitter, 68, 0x01},
};

enum AimWakeCalled : uint8_t { aim_wake_calls_deadline, aim_wake_calls_spawn };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AimWakeCall {
    AimWakeCalled called{};
    uint8_t argument_count{};
    AimWakeRef arguments[2]{};
    AimWakeRef result{};
};

inline constexpr AimWakeCall aim_wake_calls[] = {
    {aim_wake_calls_deadline, 2, {{aim_wake_emitter, 0}, {-1, 5}}, {-1, 0}},
    {aim_wake_calls_spawn, 1, {{aim_wake_emitter, 0}}, {-1, 0}},
    {aim_wake_calls_deadline, 2, {{aim_wake_emitter, 0}, {-1, 5}}, {-1, 0}},
    {aim_wake_calls_spawn, 1, {{aim_wake_emitter, 0}}, {-1, 0}},
};

// End of reference cases mxtmsgvhxp.
// Reference cases, generated: set mrpymsgqny, 2 cases. Do not edit by hand.
enum WakeShoreBuffer : int8_t { wake_shore_particle, wake_shore_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WakeShoreRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WakeShoreCase {
    WakeShoreRef particle_ref{};
    int32_t tick{};
    int32_t particle_point[3]{};
    int32_t particle_expiry{};
    uint8_t game_sea{};
    WakeShoreRef world{};
    int32_t result{};
    /// Index into wake_shore_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WakeShoreCase wake_shore_cases[] = {
    {{wake_shore_particle, 0}, 90, {1, 2, 3}, 90, 10u, {wake_shore_game, 0}, 0, 0, 1},
    {{wake_shore_particle, 0}, 90, {1, 2, 3}, 90, 10u, {wake_shore_game, 0}, 1, 1, 1},
};

enum WakeShoreCalled : uint8_t { wake_shore_calls_ground };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WakeShoreCall {
    WakeShoreCalled called{};
    uint8_t argument_count{};
    WakeShoreRef arguments[1]{};
    WakeShoreRef result{};
};

inline constexpr WakeShoreCall wake_shore_calls[] = {
    {wake_shore_calls_ground, 1, {{wake_shore_particle, 4}}, {-1, 9}},
    {wake_shore_calls_ground, 1, {{wake_shore_particle, 4}}, {-1, 10}},
};
// End of reference cases mrpymsgqny.

Point segment_point(const int32_t (&p)[3]) {
    return {p[0], p[1], p[2]};
}

// The two segments share the ten words starting at the interval.
// The wake has a further word selecting its colour direction.
template <class Case, class Change, class Call>
void check_segment(
    const Case& c,
    const Change* changes,
    const Call* calls,
    const Types::Emitter& e,
    const Particle& first,
    uint32_t tick
) {
    std::array<int32_t, 11> expected{
        0, 0, 0, 0, 0, 0, 0, c.emitter_delta[0], c.emitter_delta[1], c.emitter_delta[2], 0
    };
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(expected)>>(expected);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        OA_CHECK(change.buffer == c.emitter_ref.buffer);
        bytes.at(change.offset - 28) = change.value;
    }
    expected = std::bit_cast<decltype(expected)>(bytes);
    const std::array<int32_t, 11> actual{
        e.interval,
        e.origin.x,
        e.origin.y,
        e.origin.z,
        e.target.x,
        e.target.y,
        e.target.z,
        e.delta.x,
        e.delta.y,
        e.delta.z,
        e.variant
    };
    OA_CHECK(actual == expected);
    OA_CHECK(
        first.delta.x == expected[7] && first.delta.y == expected[8] && first.delta.z == expected[9]
    );
    OA_CHECK(c.call_count == 2);
    const auto& deadline = calls[c.first_call];
    const auto& spawn = calls[c.first_call + 1];
    OA_CHECK(
        deadline.arguments[0].buffer == c.emitter_ref.buffer &&
        spawn.arguments[0].buffer == c.emitter_ref.buffer
    );
    OA_CHECK(e.deadline == tick + static_cast<uint32_t>(deadline.arguments[1].offset));
    OA_CHECK(e.particles.count == 1 && e.next_spawn == tick + 1);
}

void stationary_segments() {
    Types::Game game{};
    for (const auto& c : aim_flame_cases) {
        Types::EffectWorld w{};
        const auto from = segment_point(c.origin_point);
        const auto to = segment_point(c.target_point);
        Effects::queue_flame(w, game, from, to, c.period, c.duration, 0);
        OA_CHECK(w.pooled_emitters == 1 && w.layers[0].count == 1 && w.flame.live == 1);
        OA_CHECK(aim_flame_calls[c.first_call].called == aim_flame_calls_deadline);
        OA_CHECK(aim_flame_calls[c.first_call + 1].called == aim_flame_calls_spawn);
        check_segment(
            c,
            aim_flame_changes,
            aim_flame_calls,
            Effects::layer_emitter(w, 0, 0),
            w.flame.records[0],
            game.tick
        );
        // A reused emitter can hold velocity from its previous flight.
        Types::Emitter e{};
        e.delta = segment_point(c.emitter_delta);
        OA_CHECK(Effects::init_flame(w, e, game, from, to, c.period, c.duration));
        check_segment(c, aim_flame_changes, aim_flame_calls, e, w.flame.records[1], game.tick);
    }
    for (const auto& c : aim_wake_cases) {
        Types::EffectWorld w{};
        int draws = 0;
        const Types::EffectHost host{
            &draws,
            [](void* state) {
                ++*static_cast<int*>(state);
                return 16384;
            },
            nullptr
        };
        const auto from = segment_point(c.origin_point);
        const auto to = segment_point(c.target_point);
        w.pool_capacity = 1;
        Effects::queue_wake(w, game, host, from, to, c.period, 0, c.lit != 0, c.duration);
        OA_CHECK(
            w.pooled_emitters == 1 && w.layers[0].count == 1 && w.wake.live == 1 && draws == 3
        );
        OA_CHECK(aim_wake_calls[c.first_call].called == aim_wake_calls_deadline);
        OA_CHECK(aim_wake_calls[c.first_call + 1].called == aim_wake_calls_spawn);
        check_segment(
            c,
            aim_wake_changes,
            aim_wake_calls,
            Effects::layer_emitter(w, 0, 0),
            w.wake.records[0],
            game.tick
        );
        Effects::queue_wake(w, game, host, from, to, c.period, 0, c.lit != 0, c.duration);
        OA_CHECK(
            w.pooled_emitters == 1 && w.layers[0].count == 1 && w.wake.live == 1 && draws == 3
        );
    }
}

void shoreline() {
    for (const auto& c : wake_shore_cases) {
        Types::Game game{};
        game.tick = static_cast<uint32_t>(c.tick);
        game.sea_level = c.game_sea;
        Particle p{};
        p.position = segment_point(c.particle_point);
        p.expire_tick = c.particle_expiry;

        struct Query {
            const Particle* particle;
            const WakeShoreCall* call;
            uint32_t count{};
        } query{&p, &wake_shore_calls[c.first_call]};

        const Types::EffectHost host{&query, nullptr, [](void* context, const Point& point) {
                                         auto& q = *static_cast<Query*>(context);
                                         ++q.count;
                                         OA_CHECK(
                                             q.call->called == wake_shore_calls_ground &&
                                             q.call->arguments[0].buffer == wake_shore_particle
                                         );
                                         OA_CHECK(&point == &q.particle->position);
                                         return static_cast<int32_t>(q.call->result.offset);
                                     }};
        OA_CHECK(Effects::wake_expired(p, game, host) == (c.result != 0));
        OA_CHECK(query.count == c.call_count);
    }
}

void alternate_world() {
    Types::EffectWorld w{};
    Types::Game game{};
    game.wind_vector = {2, 0, -3};
    int draws = 0;
    const Types::EffectHost host{
        &draws,
        [](void* state) {
            ++*static_cast<int*>(state);
            return 16384;
        },
        [](void*, const Point&) { return 0; }
    };
    const Point a{1, 2, 3}, b{655361, 2, 3};
    const auto fresh = Effects::make_smoke_emitter(Types::EmitterKind::smoke, game);
    OA_CHECK(fresh.next_spawn == 90 && fresh.particles.count == 0);
    // Even when both ends coincide each attempted particle consumes six draws.
    Types::EffectWorld short_stream{};
    Effects::spawn_nano_outward(short_stream, game, host, a, {a, a}, 0);
    OA_CHECK(short_stream.nano.live == 0 && draws == 12);
    OA_CHECK(Effects::layer_emitter(short_stream, 0, 0).deadline == 91);
    Effects::tick_particles(short_stream, game, host);
    OA_CHECK(short_stream.pooled_emitters == 0 && short_stream.layers[0].count == 0);
    // A midpoint draw centres the spark even with a wider spread.
    Effects::spawn_spark(short_stream, game, host, a, 0);
    const auto& spark = short_stream.flame.records[0].position;
    OA_CHECK(spark.x == a.x && spark.y == a.y && spark.z == a.z);
    draws = 0;
    Effects::queue_nano(w, game, host, {a, a}, {b, b}, 1, 3);
    Effects::spawn_feature_smoke(w, game, host, a, 1);
    OA_CHECK(w.nano.live == 2 && w.smoke.live == 1 && draws == 13);
    OA_CHECK(w.nano.records[1].color == 34 && w.nano.records[1].unread_word == 17);
    OA_CHECK(w.nano.records[1].expire_tick == 100);
    OA_CHECK(w.smoke.records[0].hold == 3 && w.smoke.records[0].sequence == 12);
    OA_CHECK(Effects::layer_emitter(w, 1, 0).deadline == 93);
    OA_CHECK(Effects::layer_emitter(w, 1, 1).deadline == 115);
    ++game.tick;
    Effects::tick_particles(w, game, host);
    OA_CHECK(w.nano.live == 4 && w.nano.records[0].position.x == 65537);
    OA_CHECK(w.nano.records[2].position.x == 1 && w.nano.records[3].guard == 12345);
    ++game.tick;
    Effects::tick_particles(w, game, host);
    OA_CHECK(w.nano.live == 4 && draws == 37);
    Effects::spawn_black_smoke(w, game, host, b, 1);
    OA_CHECK(w.nano.live == 0 && w.smoke.live == 2);
    OA_CHECK(w.pooled_emitters == 2 && w.layers[1].head == 1 && w.layers[1].count == 2);
    OA_CHECK(Effects::layer_emitter(w, 1, 0).kind == Types::EmitterKind::feature_smoke);
    OA_CHECK(Effects::layer_emitter(w, 1, 1).kind == Types::EmitterKind::smoke);
    OA_CHECK(w.smoke.records[1].sequence == 16);
    Types::ParticleDraw items[2]{};
    auto* next = items;
    Effects::draw_layer(w, 1, &next, [](void* context, const Types::ParticleDraw& item) {
        *(*static_cast<Types::ParticleDraw**>(context))++ = item;
    });
    OA_CHECK(next == items + 2);
    OA_CHECK(items[0].kind == Types::DrawKind::sprite && items[1].kind == Types::DrawKind::sprite);
    OA_CHECK(!items[0].sight_gated && items[1].sight_gated);
    OA_CHECK(items[0].position.x == 21 && items[0].position.y == 142 && items[0].position.z == -27);
    OA_CHECK(items[1].position.x == 655361);
    Effects::spawn_white_smoke(w, game, host, b, 0);
    Effects::spawn_white_smoke(w, game, host, b, 0);
    OA_CHECK(w.pooled_emitters == 3 && w.smoke.live == 3 && draws == 39);
    ++game.tick;
    Effects::tick_particles(w, game, host);
    OA_CHECK(w.smoke.records[0].frame == 1 && w.smoke.records[0].remaining == 1);
    OA_CHECK(w.smoke.records[1].position.y == 44);
}

using Position = std::array<int32_t, 3>;

// Reference cases, generated: set pzhvrsvwtz, 9 cases. Do not edit by hand.
enum EmitPieceBuffer : int8_t {
    emit_piece_script,
    emit_piece_owner,
    emit_piece_unit,
    emit_piece_ends,
    emit_piece_world
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EmitPieceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EmitPieceCase {
    EmitPieceRef self{};
    uint32_t piece{};
    int32_t code{};
    EmitPieceRef script_object{};
    EmitPieceRef owner_unit{};
    int32_t owner_origin[3]{};
    EmitPieceRef owner_ends{};
    int32_t unit_position[3]{};
    int32_t ends_start[3]{};
    int32_t ends_end[3]{};
    uint8_t world_sea{};
    EmitPieceRef game{};
    /// Index into emit_piece_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EmitPieceCase emit_piece_cases[] = {
    {{emit_piece_script, 0},
     5u,
     0,
     {emit_piece_owner, 0},
     {emit_piece_unit, 0},
     {7, 8, 9},
     {emit_piece_ends, 0},
     {10, 20, 30},
     {1, 2, 3},
     {4, 5, 6},
     1u,
     {emit_piece_world, 0},
     0,
     3},
    {{emit_piece_script, 0},
     5u,
     1,
     {emit_piece_owner, 0},
     {emit_piece_unit, 0},
     {7, 8, 9},
     {emit_piece_ends, 0},
     {10, 20, 30},
     {1, 2, 3},
     {4, 5, 6},
     1u,
     {emit_piece_world, 0},
     3,
     3},
    {{emit_piece_script, 0},
     5u,
     2,
     {emit_piece_owner, 0},
     {emit_piece_unit, 0},
     {7, 8, 9},
     {emit_piece_ends, 0},
     {10, 20, 30},
     {1, 2, 3},
     {4, 5, 6},
     1u,
     {emit_piece_world, 0},
     6,
     3},
    {{emit_piece_script, 0},
     5u,
     3,
     {emit_piece_owner, 0},
     {emit_piece_unit, 0},
     {7, 8, 9},
     {emit_piece_ends, 0},
     {10, 20, 30},
     {1, 2, 3},
     {4, 5, 6},
     1u,
     {emit_piece_world, 0},
     9,
     3},
    {{emit_piece_script, 0},
     5u,
     4,
     {emit_piece_owner, 0},
     {emit_piece_unit, 0},
     {7, 8, 9},
     {emit_piece_ends, 0},
     {10, 20, 30},
     {1, 2, 3},
     {4, 5, 6},
     1u,
     {emit_piece_world, 0},
     12,
     3},
    {{emit_piece_script, 0},
     5u,
     5,
     {emit_piece_owner, 0},
     {emit_piece_unit, 0},
     {7, 8, 9},
     {emit_piece_ends, 0},
     {10, 20, 30},
     {1, 2, 3},
     {4, 5, 6},
     1u,
     {emit_piece_world, 0},
     15,
     3},
    {{emit_piece_script, 0},
     5u,
     257,
     {emit_piece_owner, 0},
     {emit_piece_unit, 0},
     {7, 8, 9},
     {emit_piece_ends, 0},
     {10, 20, 30},
     {1, 2, 3},
     {4, 5, 6},
     1u,
     {emit_piece_world, 0},
     18,
     3},
    {{emit_piece_script, 0},
     5u,
     258,
     {emit_piece_owner, 0},
     {emit_piece_unit, 0},
     {7, 8, 9},
     {emit_piece_ends, 0},
     {10, 20, 30},
     {1, 2, 3},
     {4, 5, 6},
     1u,
     {emit_piece_world, 0},
     21,
     3},
    {{emit_piece_script, 0},
     5u,
     259,
     {emit_piece_owner, 0},
     {emit_piece_unit, 0},
     {7, 8, 9},
     {emit_piece_ends, 0},
     {10, 20, 30},
     {1, 2, 3},
     {4, 5, 6},
     1u,
     {emit_piece_world, 0},
     24,
     3},
};

enum EmitPieceCalled : uint8_t {
    emit_piece_calls_visible,
    emit_piece_calls_refresh,
    emit_piece_calls_flame,
    emit_piece_calls_wake,
    emit_piece_calls_white,
    emit_piece_calls_black,
    emit_piece_calls_bubbles
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EmitPieceCall {
    EmitPieceCalled called{};
    uint8_t argument_count{};
    EmitPieceRef arguments[5]{};
    EmitPieceRef result{};
};

inline constexpr EmitPieceCall emit_piece_calls[] = {
    {emit_piece_calls_visible, 2, {{emit_piece_world, 9220}, {emit_piece_unit, 0}}, {-1, 1}},
    {emit_piece_calls_refresh, 1, {{emit_piece_unit, 0}}, {-1, 0}},
    {emit_piece_calls_flame, 5, {{-2, 0}, {-2, 0}, {-1, 1}, {-1, 6}, {-1, 7}}, {-1, 0}},
    {emit_piece_calls_visible, 2, {{emit_piece_world, 9220}, {emit_piece_unit, 0}}, {-1, 1}},
    {emit_piece_calls_refresh, 1, {{emit_piece_unit, 0}}, {-1, 0}},
    {emit_piece_calls_flame, 5, {{-2, 0}, {-2, 0}, {-1, 1}, {-1, 7}, {-1, 7}}, {-1, 0}},
    {emit_piece_calls_visible, 2, {{emit_piece_world, 9220}, {emit_piece_unit, 0}}, {-1, 1}},
    {emit_piece_calls_refresh, 1, {{emit_piece_unit, 0}}, {-1, 0}},
    {emit_piece_calls_wake, 4, {{-2, 0}, {-2, 0}, {-1, 16}, {emit_piece_owner, 0}}, {-1, 0}},
    {emit_piece_calls_visible, 2, {{emit_piece_world, 9220}, {emit_piece_unit, 0}}, {-1, 1}},
    {emit_piece_calls_refresh, 1, {{emit_piece_unit, 0}}, {-1, 0}},
    {emit_piece_calls_wake, 4, {{-2, 0}, {-2, 0}, {-1, 8}, {emit_piece_owner, 0}}, {-1, 0}},
    {emit_piece_calls_visible, 2, {{emit_piece_world, 9220}, {emit_piece_unit, 0}}, {-1, 1}},
    {emit_piece_calls_refresh, 1, {{emit_piece_unit, 0}}, {-1, 0}},
    {emit_piece_calls_wake, 4, {{-2, 0}, {-2, 0}, {-1, 16}, {emit_piece_owner, 0}}, {-1, 0}},
    {emit_piece_calls_visible, 2, {{emit_piece_world, 9220}, {emit_piece_unit, 0}}, {-1, 1}},
    {emit_piece_calls_refresh, 1, {{emit_piece_unit, 0}}, {-1, 0}},
    {emit_piece_calls_wake, 4, {{-2, 0}, {-2, 0}, {-1, 8}, {emit_piece_owner, 0}}, {-1, 0}},
    {emit_piece_calls_visible, 2, {{emit_piece_world, 9220}, {emit_piece_unit, 0}}, {-1, 1}},
    {emit_piece_calls_refresh, 1, {{emit_piece_unit, 0}}, {-1, 0}},
    {emit_piece_calls_white, 2, {{-2, 0}, {emit_piece_owner, 0}}, {-1, 0}},
    {emit_piece_calls_visible, 2, {{emit_piece_world, 9220}, {emit_piece_unit, 0}}, {-1, 1}},
    {emit_piece_calls_refresh, 1, {{emit_piece_unit, 0}}, {-1, 0}},
    {emit_piece_calls_black, 2, {{-2, 0}, {emit_piece_owner, 0}}, {-1, 0}},
    {emit_piece_calls_visible, 2, {{emit_piece_world, 9220}, {emit_piece_unit, 0}}, {-1, 1}},
    {emit_piece_calls_refresh, 1, {{emit_piece_unit, 0}}, {-1, 0}},
    {emit_piece_calls_bubbles, 4, {{-2, 0}, {-2, 0}, {-1, 8}, {-1, 7}}, {-1, 0}},
};
// End of reference cases pzhvrsvwtz.

// Each point argument in dispatch order, including both reversed wakes.
struct PiecePoints {
    uint32_t code{};
    Position first{}, second{};
};

constexpr PiecePoints piece_points[]{
    {0u, {11, 22, 27}, {14, 25, 24}},
    {1u, {11, 22, 27}, {14, 25, 24}},
    {2u, {11, 22, 27}, {14, 25, 24}},
    {3u, {11, 22, 27}, {14, 25, 24}},
    {4u, {14, 25, 24}, {11, 22, 27}},
    {5u, {14, 25, 24}, {11, 22, 27}},
    {257u, {17, 28, 21}},
    {258u, {17, 28, 21}},
    {259u, {17, 28, 21}, {17, 65536, 21}},
};
static_assert(std::size(piece_points) == std::size(emit_piece_cases));

enum class Kind : uint8_t {
    none,
    sub_bubbles = emit_piece_calls_bubbles,
    white_smoke = emit_piece_calls_white,
    black_smoke = emit_piece_calls_black,
    wake = emit_piece_calls_wake,
    thrust_flame = emit_piece_calls_flame
};

struct Event {
    Position second{}, first{};
    Kind kind{};
    uint32_t flags{}, piece{}, unit{}, code{};
};

struct Unit {
    Position position{};
};

struct Slot {
    uint32_t unit_index{19};
    Unit* unit{};
};

struct Model {
    const EmitPieceCase& input;
    Event event{};
    int checked{}, refreshed{}, sent{}, extra{};
    bool seen{true};

    bool visible(Slot&) {
        ++checked;
        return seen;
    }

    void refresh_transform(Slot&) {
        OA_CHECK(checked == refreshed + 1);
        ++refreshed;
    }

    Position piece_start(Slot&, uint32_t piece) const {
        OA_CHECK(piece == input.piece);
        return std::to_array(input.ends_start);
    }

    Position piece_end(Slot&, uint32_t piece) const {
        OA_CHECK(piece == input.piece);
        return std::to_array(input.ends_end);
    }

    Position piece_origin(Slot&, uint32_t piece) const {
        OA_CHECK(piece == input.piece);
        return std::to_array(input.owner_origin);
    }

    int32_t sea_level_fixed() const { return static_cast<int32_t>(input.world_sea) << 16; }

    void effect(const Event& e) {
        OA_CHECK(refreshed == sent + 1);
        event = e;
        ++sent;
    }

    void other_effect(Slot&, const Event& e) {
        event = e;
        ++extra;
    }
};

void dispatch_points() {
    for (std::size_t i = 0; i < std::size(emit_piece_cases); ++i) {
        const auto& c = emit_piece_cases[i];
        const auto& points = piece_points[i];
        const auto* calls = emit_piece_calls + c.first_call;
        OA_CHECK(c.call_count == 3 && calls[0].called == emit_piece_calls_visible);
        OA_CHECK(calls[1].called == emit_piece_calls_refresh);
        const auto& action = calls[2];
        Model model{c};
        model.seen = calls[0].result.offset != 0;
        Unit unit{std::to_array(c.unit_position)};
        Slot slot{19, &unit};
        emit_sfx<Event>(model, model, slot, c.piece, c.code);
        OA_CHECK(model.checked == 1 && model.refreshed == 1 && model.sent == 1 && model.extra == 0);
        const auto& event = model.event;
        OA_CHECK(event.kind == static_cast<Kind>(action.called) && event.code == points.code);
        OA_CHECK(event.first == points.first && event.second == points.second);
        if (action.called == emit_piece_calls_flame)
            OA_CHECK(event.flags == action.arguments[3].offset);
        else if (action.called == emit_piece_calls_wake)
            OA_CHECK(event.flags == action.arguments[2].offset);
        else
            OA_CHECK(event.flags == 0);
    }
}

void dispatch_interface() {
    const auto& input = emit_piece_cases[0];
    Unit unit{std::to_array(input.unit_position)};
    Slot slot{};
    Model hidden{input};
    emit_sfx<Event>(hidden, hidden, slot, 5, 0);
    OA_CHECK(hidden.checked == 0);
    slot.unit = &unit;
    hidden.seen = false;
    emit_sfx<Event>(hidden, hidden, slot, 5, 1);
    OA_CHECK(hidden.checked == 1 && hidden.sent == 0 && hidden.refreshed == 0);

    Model model{input};
    emit_sfx<Event>(model, model, slot, 5, 257);
    OA_CHECK(model.event.unit == 19 && model.event.piece == 5);
    const auto origin = model.event.first;
    emit_sfx<Event>(model, model, slot, 5, 301);
    OA_CHECK(model.extra == 1 && model.sent == 1 && model.refreshed == 2);
    OA_CHECK(model.event.code == 301 && model.event.first == origin);
}

void dispatch() {
    dispatch_points();
    dispatch_interface();
}
} // namespace

int main() {
    smoke_puffs<FlaggedPuff>();
    steam_limits();
    smoke_deadlines();
    nano_steps();
    forward_steps();
    ring_steps();
    stationary_segments();
    shoreline();
    alternate_world();
    dispatch();
    return oa::test::check_exit_status();
}

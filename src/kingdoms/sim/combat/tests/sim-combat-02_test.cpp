// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Claiming a shot, firing it, and stepping a mind, stone or freeze shot.
// Expected numbers are written out in full.

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::sim::combat::CombatCalls;
using oa::kingdoms::sim::combat::DamageScale;
using oa::kingdoms::sim::combat::DefTable;
using oa::kingdoms::sim::combat::EffectLabels;
using oa::kingdoms::sim::combat::ProjectileNotice;
using oa::kingdoms::sim::combat::ShotEnv;
using oa::kingdoms::sim::combat::ShotPool;
using oa::kingdoms::sim::combat::SpreadBurst;
using oa::kingdoms::sim::combat::SpreadSource;
using oa::kingdoms::sim::combat::UnitWindow;
using oa::kingdoms::sim::combat::WeaponTable;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::map::MapPlot;

// Reference cases, generated: set zxtnvstppq, 3 cases. Do not edit by hand.
enum SpreadBuffer : int8_t {
    spread_object,
    spread_source,
    spread_config,
    spread_extra,
    spread_position
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpreadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpreadCase {
    SpreadRef object_ptr{};
    uint32_t subject{};
    uint32_t marks{};
    SpreadRef object_part{};
    uint32_t source_piece{};
    SpreadRef config_opts{};
    uint8_t extra_show{};
    int32_t position_xyz[3]{};
    uint32_t seed{};
    SpreadRef settings{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into spread_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SpreadCase spread_cases[] = {
    {{spread_object, 0},
     7u,
     0u,
     {spread_source, 0},
     42u,
     {spread_extra, 0},
     1u,
     {4, 5, 6},
     1u,
     {spread_config, 0},
     true,
     1622650073u,
     0,
     1},
    {{spread_object, 0},
     7u,
     32u,
     {spread_source, 0},
     42u,
     {spread_extra, 0},
     1u,
     {4, 5, 6},
     1u,
     {spread_config, 0},
     false,
     0,
     1,
     0},
    {{spread_object, 0},
     7u,
     130911u,
     {spread_source, 0},
     42u,
     {spread_extra, 0},
     1u,
     {4, 5, 6},
     1u,
     {spread_config, 0},
     true,
     1622650073u,
     1,
     11},
};

enum SpreadCalled : uint8_t { spread_calls_burst, spread_calls_position, spread_calls_picture };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpreadCall {
    SpreadCalled called{};
    uint8_t argument_count{};
    SpreadRef arguments[3]{};
    SpreadRef result{};
};

inline constexpr SpreadCall spread_calls[] = {
    {spread_calls_burst, 1, {{-2, 0}}, {-1, 0}},
    {spread_calls_burst, 1, {{-2, 0}}, {-1, 0}},
    {spread_calls_position, 3, {{-2, 0}, {-1, 42}, {-1, 7}}, {spread_position, 0}},
    {spread_calls_picture, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spread_calls_picture, 3, {{-2, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {spread_calls_picture, 3, {{-2, 0}, {-1, 2}, {-1, 2}}, {-1, 0}},
    {spread_calls_picture, 3, {{-2, 0}, {-1, 3}, {-1, 2}}, {-1, 0}},
    {spread_calls_picture, 3, {{-2, 0}, {-1, 4}, {-1, 4294967295}}, {-1, 0}},
    {spread_calls_picture, 3, {{-2, 0}, {-1, 5}, {-1, 4294967295}}, {-1, 0}},
    {spread_calls_picture, 3, {{-2, 0}, {-1, 6}, {-1, 4294967295}}, {-1, 0}},
    {spread_calls_picture, 3, {{-2, 0}, {-1, 7}, {-1, 4294967295}}, {-1, 0}},
    {spread_calls_picture, 3, {{-2, 0}, {-1, 8}, {-1, 4294967295}}, {-1, 0}},
};
// End of reference cases zxtnvstppq.

struct EmitAt {
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;
    int32_t kind = 0;
    int32_t extra = 0;
};

enum class FlightAction { release, start, impact, step };

struct FlightCall {
    FlightAction action{};
    const oa::kingdoms::KingdomsShot* shot = nullptr;
    uint8_t* state = nullptr;
    oa_ref32 art = 0;
    int32_t frame = 0;
};

enum class RollAction { level, take, hit, emit, release, sound, class_sound, wide };

struct RollCall {
    RollAction action{};
    uint32_t random_state{};
};

namespace terrain = oa::kingdoms::sim::map;
namespace walk = oa::kingdoms::sim::core::walk;

struct World {
    std::vector<FlightCall> flight_calls;
    std::vector<RollCall> roll_calls;
    const oa::kingdoms::KingdomsUnit* level_unit = nullptr;
    oa::kingdoms::KingdomsUnit* hit_owner = nullptr;
    oa::kingdoms::KingdomsUnit* hit_victim = nullptr;
    oa::kingdoms::KingdomsUnit* take_unit = nullptr;
    oa::kingdoms::KingdomsPlayer* take_seat = nullptr;
    int32_t take_mode = -1;
    std::vector<oa::kingdoms::KingdomsUnit> units;
    std::vector<oa::kingdoms::KingdomsUnitDef> defs;
    std::vector<oa::kingdoms::KingdomsWeapon> weapons;
    std::vector<oa::kingdoms::KingdomsFeature> features;
    ShotPool pool;
    std::unique_ptr<oa::kingdoms::KingdomsGame> game =
        std::make_unique<oa::kingdoms::KingdomsGame>();
    uint32_t random_state = 1;
    uint32_t draw_state = 1;
    DamageScale damage_scale{};
    ShotEnv env{};
    MapPlot plot{};
    bool off_map = false;
    bool shrink_steps = false;
    int32_t spread_xyz[3] = {9, 8, 7};
    int32_t* spread_return = nullptr;
    uint32_t fire_armed_count = 0;
    const oa::kingdoms::KingdomsUnit* armed_unit = nullptr;
    uint32_t armed_seed = 0;
    const oa::kingdoms::KingdomsWeapon* damage_weapon = nullptr;
    const oa::kingdoms::KingdomsUnit* damage_unit = nullptr;
    uint32_t seed_at_damage = 0;
    oa_ref32 spread_piece = 0;
    oa_ref32 spread_subject = 0;
    uint32_t seed_at_burst = 0;
    std::vector<SpreadCalled> spread_trace;
    int32_t level = 0;
    std::string script_name;
    int32_t script_args[7]{};
    uint32_t script_count = 0;
    uint32_t after_count = 0;
    uint32_t seed_at_script = 0;
    oa::kingdoms::KingdomsUnit* after_unit = nullptr;
    oa_ref32 script_ref = 0;
    int32_t after_slot = -1;
    int32_t damage_value = 0;
    int hit_count = 0;
    int32_t hit_damage = 0;
    int32_t hit_kind = 0;
    int32_t hit_heading = 0;
    bool hit_owner_null = false;
    std::vector<EmitAt> emits;
    uint32_t smoke_count = 0;
    int32_t smoke_kind = -1;
    int32_t smoke_position[3]{};
    int spawn_count = 0;
    oa_ref32 spawn_behavior = 0;
    oa::kingdoms::KingdomsShot* spawned_shot = nullptr;
    oa::kingdoms::KingdomsUnit* spawned_unit = nullptr;
    oa::kingdoms::KingdomsWeaponSlot* spawned_slot = nullptr;
    uint8_t hits_byte = 0;
    int32_t blocks = 1;
    int plot_calls = 0;
    int release_count = 0;
    oa::kingdoms::KingdomsShot* wide_shot = nullptr;
    bool visit_wide_unit = false;
    uint16_t sound = 0;
    int32_t sound_class = 0;
    int32_t channel = 0;
    terrain::CellPoint sound_position{};
    int start_count = 0;
    int step_count = 0;
    int spread_calls = 0;
    int burst_count = 0;
    SpreadBurst burst{};
    int take_count = 0;
};

World& from(void* context) {
    return *static_cast<World*>(context);
}

void on_fire_armed(void* context, oa::kingdoms::KingdomsUnit& unit) {
    auto& world = from(context);
    ++world.fire_armed_count;
    world.armed_unit = &unit;
    world.armed_seed = world.draw_state;
}

int32_t on_level(void* context, const oa::kingdoms::KingdomsUnit& unit) {
    World& world = from(context);
    world.level_unit = &unit;
    world.roll_calls.push_back({RollAction::level, world.random_state});
    return world.level;
}

void on_script(
    void* context,
    oa_ref32 script,
    const char* name,
    int32_t a,
    int32_t b,
    int32_t c,
    int32_t d,
    int32_t e,
    int32_t f,
    int32_t g
) {
    World& world = from(context);
    ++world.script_count;
    world.seed_at_script = world.random_state;
    world.script_ref = script;
    world.script_name = name;
    world.script_args[0] = a;
    world.script_args[1] = b;
    world.script_args[2] = c;
    world.script_args[3] = d;
    world.script_args[4] = e;
    world.script_args[5] = f;
    world.script_args[6] = g;
}

void on_after(void* context, oa::kingdoms::KingdomsUnit& unit, int32_t slot_index) {
    World& world = from(context);
    OA_CHECK(world.script_count == 1);
    ++world.after_count;
    world.after_unit = &unit;
    world.after_slot = slot_index;
}

int32_t on_damage(
    void* context,
    const oa::kingdoms::KingdomsWeapon& weapon,
    const oa::kingdoms::KingdomsUnit& unit
) {
    auto& world = from(context);
    world.damage_weapon = &weapon;
    world.damage_unit = &unit;
    world.seed_at_damage = world.random_state;
    return world.damage_value;
}

void on_hit(
    void* context,
    oa::kingdoms::KingdomsUnit* owner,
    oa::kingdoms::KingdomsUnit& victim,
    int32_t damage,
    int32_t kind,
    int32_t heading
) {
    World& world = from(context);
    ++world.hit_count;
    world.hit_owner = owner;
    world.hit_victim = &victim;
    world.roll_calls.push_back({RollAction::hit, world.random_state});
    world.hit_owner_null = owner == nullptr;
    world.hit_damage = damage;
    world.hit_kind = kind;
    world.hit_heading = heading;
}

void on_smoke(void* context, int32_t* live, int32_t kind) {
    auto& world = from(context);
    ++world.smoke_count;
    world.smoke_kind = kind;
    std::memcpy(world.smoke_position, live, sizeof world.smoke_position);
}

void on_emit_at(void* context, const int32_t* position, int32_t kind, int32_t extra) {
    from(context).spread_trace.push_back(spread_calls_picture);
    EmitAt row;
    row.x = position[0];
    row.y = position[1];
    row.z = position[2];
    row.kind = kind;
    row.extra = extra;
    from(context).emits.push_back(row);
    from(context).roll_calls.push_back({RollAction::emit, from(context).random_state});
}

void on_spawn(
    void* context,
    oa_ref32 behavior,
    oa::kingdoms::KingdomsShot& shot,
    oa::kingdoms::KingdomsUnit& unit,
    oa::kingdoms::KingdomsWeaponSlot& slot
) {
    World& world = from(context);
    ++world.spawn_count;
    world.spawn_behavior = behavior;
    world.spawned_shot = &shot;
    world.spawned_unit = &unit;
    world.spawned_slot = &slot;
}

int32_t on_hits(void* context, oa_ref32) {
    return from(context).hits_byte;
}

int32_t on_blocks(void* context, const oa::kingdoms::KingdomsUnit&, const int32_t*) {
    return from(context).blocks;
}

const MapPlot* on_plot(void* context, const int32_t*) {
    World& world = from(context);
    ++world.plot_calls;
    world.flight_calls.push_back({FlightAction::impact});
    if (world.shrink_steps && !world.weapons.empty())
        world.weapons[1].velocity_divisor = 0;
    if (world.off_map)
        return nullptr;
    return &world.plot;
}

void on_release(void* context, oa::kingdoms::KingdomsShot& shot) {
    from(context).flight_calls.push_back({FlightAction::release, &shot});
    ++from(context).release_count;
    from(context).roll_calls.push_back({RollAction::release, from(context).random_state});
}

void on_sound(void* context, uint16_t sound, int32_t channel, const terrain::CellPoint& pos) {
    auto& world = from(static_cast<ShotEnv*>(context)->calls.context);
    world.roll_calls.push_back({RollAction::sound, world.random_state});
    world.sound = sound;
    world.channel = channel;
    world.sound_position = pos;
}

void on_class_sound(
    void* context,
    int32_t sound_class,
    const char* body,
    int32_t channel,
    const terrain::CellPoint& pos
) {
    auto& world = from(static_cast<ShotEnv*>(context)->calls.context);
    OA_CHECK(body == world.defs[1].body_type);
    world.roll_calls.push_back({RollAction::class_sound, world.random_state});
    world.sound_class = sound_class;
    world.channel = channel;
    world.sound_position = pos;
}

void on_wide(
    const terrain::ImpactHooks& hooks, oa::kingdoms::KingdomsShot& shot, terrain::ImpactScore score
) {
    auto& env = *static_cast<ShotEnv*>(hooks.context);
    auto& world = from(env.calls.context);
    OA_CHECK(&world.env == &env);
    world.wide_shot = &shot;
    OA_CHECK(score != nullptr);
    if (!world.visit_wide_unit) {
        world.roll_calls.push_back({RollAction::wide, world.random_state});
        return;
    }
    // The area contains just the one air unit. Give it the score and hooks
    // received from the map, including the match that owns this shot.
    terrain::sim_attribute_impact_value(
        shot, world.units[1], &world.game->players[shot.owner_byte], score, hooks
    );
}

void on_start(void* context, uint8_t* state, oa_ref32 art, int32_t frame) {
    from(context).flight_calls.push_back({FlightAction::start, nullptr, state, art, frame});
    ++from(context).start_count;
}

void on_step_art(void* context, uint8_t* state) {
    from(context).flight_calls.push_back({FlightAction::step, nullptr, state});
    ++from(context).step_count;
}

int32_t* on_spread(void* context, int32_t out[3], oa_ref32 piece, oa_ref32 subject) {
    World& world = from(context);
    ++world.spread_calls;
    world.spread_piece = piece;
    world.spread_subject = subject;
    world.spread_trace.push_back(spread_calls_position);
    out[0] = world.spread_xyz[0];
    out[1] = world.spread_xyz[1];
    out[2] = world.spread_xyz[2];
    return world.spread_return != nullptr ? world.spread_return : out;
}

void on_burst(void* context, const SpreadBurst& burst) {
    World& world = from(context);
    ++world.burst_count;
    world.seed_at_burst = world.draw_state;
    world.spread_trace.push_back(spread_calls_burst);
    world.burst = burst;
}

void on_take(
    void* context,
    oa::kingdoms::KingdomsUnit& unit,
    oa::kingdoms::KingdomsPlayer& seat,
    int32_t mode
) {
    World& world = from(context);
    world.take_unit = &unit;
    world.take_seat = &seat;
    world.take_mode = mode;
    world.roll_calls.push_back({RollAction::take, world.random_state});
    ++from(context).take_count;
}

void bind(World& world) {
    world.units.resize(2);
    world.defs.resize(2);
    world.weapons.resize(2);
    world.features.resize(2);
    world.env.units = UnitWindow{world.units.data(), world.units.data() + 1};
    world.env.weapons = WeaponTable{world.weapons.data(), 2};
    world.env.definitions = DefTable{world.defs.data(), 2};
    world.env.pool = &world.pool;
    world.env.game = world.game.get();
    world.env.features = world.features.data();
    world.env.random_state = &world.random_state;
    world.env.draw_state = &world.draw_state;
    world.env.damage_scale = &world.damage_scale;
    world.env.calls.context = &world;
    world.env.calls.fire_armed = on_fire_armed;
    world.env.calls.experience_scale = walk::unit_strength_scale;
    world.env.calls.veteran_level = on_level;
    world.env.calls.run_script = on_script;
    world.env.calls.after_fire = on_after;
    world.env.calls.weapon_damage = on_damage;
    world.env.calls.submit_hit = on_hit;
    world.env.calls.emit_smoke = on_smoke;
    world.env.calls.emit_at = on_emit_at;
    world.env.calls.on_spawn = on_spawn;
    world.env.calls.hits_unit = on_hits;
    world.env.calls.point_inside_unit = on_blocks;
    world.env.calls.plot_at = on_plot;
    world.env.calls.release_shot = on_release;
    world.env.effects.play_sound = on_sound;
    world.env.effects.play_class = on_class_sound;
    world.env.effects.scatter_wide = on_wide;
    world.env.calls.start_art = on_start;
    world.env.calls.step_art = on_step_art;
    world.env.calls.spread_position = on_spread;
    world.env.calls.emit_burst = on_burst;
    world.env.calls.take_mind = on_take;
    world.game->feature_def_count = 2;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.units[1].motion = 1;
    world.units[1].def = 1;
    world.units[1].seat_byte = 2;
}

#ifndef _WIN32
template <typename Fn>
void expect_abort(const char* name, Fn fn) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        fn();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

// Reference cases, generated: set xhtwhvxxsq, 7 cases. Do not edit by hand.
enum DirtyBuffer : int8_t { dirty_shot, dirty_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DirtyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DirtyCase {
    DirtyRef shot_ptr{};
    int32_t second{};
    int32_t third{};
    DirtyRef shot_owner{};
    uint32_t shot_flags{};
    uint32_t unit_bits{};
    /// Index into dirty_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr DirtyCase dirty_cases[] = {
    {{dirty_shot, 0}, 10, 4, {dirty_unit, 0}, 0u, 2u, 0, 1},
    {{dirty_shot, 0}, 8, 4, {dirty_unit, 0}, 0u, 2u, 1, 1},
    {{dirty_shot, 0}, 7, 4, {dirty_unit, 0}, 4u, 2u, 2, 1},
    {{dirty_shot, 0}, 7, 4, {dirty_unit, 0}, 8u, 2u, 3, 1},
    {{dirty_shot, 0}, 7, 4, {dirty_unit, 0}, 12u, 2u, 4, 1},
    {{dirty_shot, 0}, 0, 2147483647, {dirty_unit, 0}, 0u, 2u, 5, 1},
    {{dirty_shot, 0}, 10, 4, {-1, 0}, 0u, 2u, 6, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DirtyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DirtyChange dirty_changes[] = {
    {dirty_unit, 211, 0x01},
    {dirty_unit, 210, 0x20},
    {dirty_unit, 210, 0x40},
    {dirty_unit, 210, 0x80},
    {dirty_unit, 210, 0x80},
    {dirty_unit, 211, 0x01},
};
// End of reference cases xhtwhvxxsq.

// Reference cases, generated: set snpspqtthk, 7 cases. Do not edit by hand.
enum PointBuffer : int8_t { point_unit, point_goal, point_weapon };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PointRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PointCase {
    PointRef unit_ptr{};
    PointRef goal_ptr{};
    PointRef weapon_ptr{};
    int32_t unit_x{};
    int32_t unit_z{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t goal_z{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint8_t result{};
};

inline constexpr PointCase point_cases[] = {
    {{point_unit, 0}, {point_goal, 0}, {point_weapon, 0}, 0, 0, 0, 99, 131072, 0, 0u, 1u},
    {{point_unit, 0}, {point_goal, 0}, {point_weapon, 0}, 0, 0, 65536, 99, 0, 1, 0u, 1u},
    {{point_unit, 0}, {point_goal, 0}, {point_weapon, 0}, 0, 0, 0, 99, 131072, 1, 0u, 0u},
    {{point_unit, 0}, {point_goal, 0}, {point_weapon, 0}, 0, 0, 196608, 99, 262144, 5, 0u, 1u},
    {{point_unit, 0}, {point_goal, 0}, {point_weapon, 0}, 0, 0, 196608, 99, 327680, 5, 0u, 0u},
    {{point_unit, 0}, {point_goal, 0}, {point_weapon, 0}, 0, 0, 0, 99, 0, 2147483647, 0u, 1u},
    {{point_unit, 0}, {point_goal, 0}, {point_weapon, 0}, 0, 0, 0, 99, 0, 65535, 0u, 0u},
};
// End of reference cases snpspqtthk.

// Reference cases, generated: set xjkwyphqpn, 7 cases. Do not edit by hand.
enum DropPointBuffer : int8_t { drop_point_unit, drop_point_goal, drop_point_weapon };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropPointRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DropPointCase {
    DropPointRef unit_ptr{};
    DropPointRef goal_ptr{};
    DropPointRef weapon_ptr{};
    int32_t unit_x{};
    int32_t unit_z{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t goal_z{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint8_t result{};
};

inline constexpr DropPointCase drop_point_cases[] = {
    {{drop_point_unit, 0},
     {drop_point_goal, 0},
     {drop_point_weapon, 0},
     0,
     0,
     0,
     99,
     131072,
     0,
     0u,
     1u},
    {{drop_point_unit, 0},
     {drop_point_goal, 0},
     {drop_point_weapon, 0},
     0,
     0,
     65536,
     99,
     0,
     1,
     0u,
     1u},
    {{drop_point_unit, 0},
     {drop_point_goal, 0},
     {drop_point_weapon, 0},
     0,
     0,
     0,
     99,
     131072,
     1,
     0u,
     0u},
    {{drop_point_unit, 0},
     {drop_point_goal, 0},
     {drop_point_weapon, 0},
     0,
     0,
     196608,
     99,
     262144,
     5,
     0u,
     1u},
    {{drop_point_unit, 0},
     {drop_point_goal, 0},
     {drop_point_weapon, 0},
     0,
     0,
     196608,
     99,
     327680,
     5,
     0u,
     0u},
    {{drop_point_unit, 0},
     {drop_point_goal, 0},
     {drop_point_weapon, 0},
     0,
     0,
     0,
     99,
     0,
     2147483647,
     0u,
     1u},
    {{drop_point_unit, 0},
     {drop_point_goal, 0},
     {drop_point_weapon, 0},
     0,
     0,
     0,
     99,
     0,
     65535,
     0u,
     0u},
};
// End of reference cases xjkwyphqpn.

// Reference cases, generated: set kxqvxnhqvm, 13 cases. Do not edit by hand.
enum AimedBuffer : int8_t { aimed_unit, aimed_goal, aimed_weapon };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AimedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AimedCase {
    AimedRef unit_ptr{};
    AimedRef goal_ptr{};
    AimedRef weapon_ptr{};
    int32_t unit_x{};
    int32_t unit_z{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t goal_z{};
    uint32_t goal_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint8_t result{};
};

inline constexpr AimedCase aimed_cases[] = {
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 0, 99, 131072, 0u, 0, 0u, 1u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 65536, 99, 0, 0u, 1, 0u, 1u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 0, 99, 131072, 1u, 1, 0u, 0u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 196608, 99, 262144, 0u, 5, 0u, 1u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 196608, 99, 327680, 0u, 5, 0u, 0u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 0, 99, 0, 1u, 2147483647, 0u, 1u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 0, 99, 0, 1u, 65535, 0u, 0u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 0, 99, 0, 1u, 10, 16384u, 0u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 0, 99, 0, 2u, 10, 16384u, 1u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 0, 99, 0, 2u, 10, 32768u, 0u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 0, 99, 0, 1u, 10, 32768u, 1u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 0, 99, 0, 2u, 10, 49152u, 0u},
    {{aimed_unit, 0}, {aimed_goal, 0}, {aimed_weapon, 0}, 0, 0, 0, 99, 0, 1u, 0, 16384u, 0u},
};
// End of reference cases kxqvxnhqvm.

// Reference cases, generated: set pzktjjtmvy, 13 cases. Do not edit by hand.
enum DropAimedBuffer : int8_t { drop_aimed_unit, drop_aimed_goal, drop_aimed_weapon };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropAimedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DropAimedCase {
    DropAimedRef unit_ptr{};
    DropAimedRef goal_ptr{};
    DropAimedRef weapon_ptr{};
    int32_t unit_x{};
    int32_t unit_z{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t goal_z{};
    uint32_t goal_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint8_t result{};
};

inline constexpr DropAimedCase drop_aimed_cases[] = {
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     0,
     99,
     131072,
     0u,
     0,
     0u,
     1u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     65536,
     99,
     0,
     0u,
     1,
     0u,
     1u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     0,
     99,
     131072,
     1u,
     1,
     0u,
     0u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     196608,
     99,
     262144,
     0u,
     5,
     0u,
     1u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     196608,
     99,
     327680,
     0u,
     5,
     0u,
     0u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     0,
     99,
     0,
     1u,
     2147483647,
     0u,
     1u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     0,
     99,
     0,
     1u,
     65535,
     0u,
     0u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     0,
     99,
     0,
     1u,
     10,
     16384u,
     0u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     0,
     99,
     0,
     2u,
     10,
     16384u,
     1u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     0,
     99,
     0,
     2u,
     10,
     32768u,
     0u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     0,
     99,
     0,
     1u,
     10,
     32768u,
     1u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     0,
     99,
     0,
     2u,
     10,
     49152u,
     0u},
    {{drop_aimed_unit, 0},
     {drop_aimed_goal, 0},
     {drop_aimed_weapon, 0},
     0,
     0,
     0,
     99,
     0,
     1u,
     0,
     16384u,
     0u},
};
// End of reference cases pzktjjtmvy.

// Reference cases, generated: set jrtjshpvks, 3 cases. Do not edit by hand.
enum CooldownBuffer : int8_t { cooldown_unit, cooldown_piece, cooldown_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CooldownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CooldownCase {
    CooldownRef unit_ptr{};
    CooldownRef piece_ptr{};
    uint32_t unused{};
    uint32_t unit_flags{};
    uint32_t piece_gate{};
    uint32_t piece_wake{};
    uint32_t game_tick{};
    CooldownRef match{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into cooldown_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cooldown_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CooldownCase cooldown_cases[] = {
    {{cooldown_unit, 0},
     {cooldown_piece, 0},
     78u,
     134217728u,
     4u,
     99u,
     100u,
     {cooldown_game, 0},
     3u,
     6,
     true,
     50421u,
     0,
     2,
     0,
     1},
    {{cooldown_unit, 0},
     {cooldown_piece, 0},
     78u,
     0u,
     4u,
     99u,
     4294967294u,
     {cooldown_game, 0},
     1u,
     6,
     true,
     16807u,
     2,
     2,
     1,
     0},
    {{cooldown_unit, 0},
     {cooldown_piece, 0},
     78u,
     134217728u,
     4u,
     99u,
     0u,
     {cooldown_game, 0},
     7u,
     6,
     true,
     117649u,
     4,
     2,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CooldownChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CooldownChange cooldown_changes[] = {
    {cooldown_piece, 6, 0x05},
    {cooldown_piece, 10, 0x71},
    {cooldown_piece, 6, 0x05},
    {cooldown_piece, 10, 0x0c},
    {cooldown_piece, 6, 0x05},
    {cooldown_piece, 10, 0x0b},
};

enum CooldownCalled : uint8_t { cooldown_calls_armed };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CooldownCall {
    CooldownCalled called{};
    uint8_t argument_count{};
    CooldownRef arguments[1]{};
    CooldownRef result{};
};

inline constexpr CooldownCall cooldown_calls[] = {
    {cooldown_calls_armed, 1, {{cooldown_unit, 0}}, {-1, 0}},
    {cooldown_calls_armed, 1, {{cooldown_unit, 0}}, {-1, 0}},
};
// End of reference cases jrtjshpvks.

// Reference cases, generated: set myqxhvgtng, 4 cases. Do not edit by hand.
enum TokensBuffer : int8_t { tokens_labels, tokens_text, tokens_config, tokens_output };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TokensRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TokensCase {
    TokensRef labels_ptr{};
    TokensRef labels_words[6]{};
    int32_t labels_count{};
    TokensRef config_result{};
    uint8_t output_flag{};
    TokensRef settings{};
    /// Index into tokens_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr TokensCase tokens_cases[] = {
    {{tokens_labels, 0},
     {{tokens_text, 0},
      {tokens_text, 16},
      {tokens_text, 32},
      {tokens_text, 48},
      {tokens_text, 64},
      {tokens_text, 80}},
     4,
     {tokens_output, 0},
     9u,
     {tokens_config, 0},
     0,
     1},
    {{tokens_labels, 0},
     {{tokens_text, 0},
      {tokens_text, 16},
      {tokens_text, 32},
      {tokens_text, 48},
      {tokens_text, 64},
      {tokens_text, 80}},
     5,
     {tokens_output, 0},
     9u,
     {tokens_config, 0},
     1,
     1},
    {{tokens_labels, 0},
     {{tokens_text, 0},
      {tokens_text, 16},
      {tokens_text, 32},
      {tokens_text, 48},
      {tokens_text, 64},
      {tokens_text, 80}},
     6,
     {tokens_output, 0},
     9u,
     {tokens_config, 0},
     2,
     1},
    {{tokens_labels, 0},
     {{tokens_text, 0},
      {tokens_text, 0},
      {-1, 0},
      {tokens_text, 48},
      {tokens_text, 64},
      {tokens_text, 80}},
     5,
     {tokens_output, 0},
     9u,
     {tokens_config, 0},
     3,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TokensChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TokensChange tokens_changes[] = {
    {tokens_output, 4, 0x00},
    {tokens_output, 4, 0x00},
    {tokens_output, 4, 0x00},
    {tokens_output, 4, 0x00},
};
// End of reference cases myqxhvgtng.

// Reference cases, generated: set ytmxvyxtmk, 10 cases. Do not edit by hand.
enum VeteranBuffer : int8_t { veteran_veteran, veteran_target, veteran_first, veteran_second };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VeteranRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VeteranCase {
    VeteranRef veteran_ptr{};
    VeteranRef target_ptr{};
    int32_t count{};
    VeteranRef veteran_definition{};
    /// Bit pattern.
    uint32_t veteran_experience{};
    VeteranRef target_definition{};
    uint32_t first_health{};
    /// Bit pattern.
    uint32_t first_time{};
    uint32_t second_health{};
    /// Bit pattern.
    uint32_t second_time{};
    int32_t result{};
};

inline constexpr VeteranCase veteran_cases[] = {
    {{veteran_veteran, 0},
     {veteran_target, 0},
     5,
     {veteran_first, 0},
     0x3f800000u,
     {veteran_second, 0},
     11000u,
     0x3f800000u,
     1718u,
     0x40e00000u,
     2},
    {{veteran_veteran, 0},
     {veteran_target, 0},
     1,
     {veteran_first, 0},
     0x3f800000u,
     {veteran_second, 0},
     11000u,
     0x3f800000u,
     1u,
     0x40e00000u,
     1},
    {{veteran_veteran, 0},
     {veteran_target, 0},
     1,
     {veteran_first, 0},
     0x3f800000u,
     {veteran_second, 0},
     11000u,
     0x3f800000u,
     3000u,
     0x40e00000u,
     1},
    {{veteran_veteran, 0},
     {veteran_target, 0},
     1,
     {veteran_first, 0},
     0x3f800000u,
     {veteran_second, 0},
     11000u,
     0x3f800000u,
     6000u,
     0x40e00000u,
     1},
    {{veteran_veteran, 0},
     {veteran_target, 0},
     3,
     {veteran_first, 0},
     0x3fc00000u,
     {veteran_second, 0},
     11000u,
     0x40000000u,
     9000u,
     0x40e00000u,
     26},
    {{veteran_veteran, 0},
     {veteran_target, 0},
     1,
     {veteran_first, 0},
     0x3f800000u,
     {veteran_second, 0},
     11000u,
     0x3f800000u,
     2999u,
     0x40e00000u,
     1},
    {{veteran_veteran, 0},
     {veteran_target, 0},
     2,
     {veteran_first, 0},
     0x3f800000u,
     {veteran_second, 0},
     11000u,
     0x3f800000u,
     3000u,
     0x40e00000u,
     1},
    {{veteran_veteran, 0},
     {veteran_target, 0},
     500000000,
     {veteran_first, 0},
     0x3fc00000u,
     {veteran_second, 0},
     11000u,
     0x40000000u,
     9000u,
     0x40e00000u,
     205032655},
    {{veteran_veteran, 0},
     {veteran_target, 0},
     30000000,
     {veteran_first, 0},
     0x3f800000u,
     {veteran_second, 0},
     11000u,
     0x3f800000u,
     3000u,
     0x40e00000u,
     29999999},
    {{veteran_veteran, 0},
     {veteran_target, 0},
     3000,
     {veteran_first, 0},
     0x3f800000u,
     {veteran_second, 0},
     11000u,
     0x40000000u,
     4294967295u,
     0x40e00000u,
     1},
};
// End of reference cases ytmxvyxtmk.

// Reference cases, generated: set hphzqtnsnt, 7 cases. Do not edit by hand.
enum SmokeBuffer : int8_t { smoke_shot, smoke_weapon, smoke_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SmokeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SmokeCase {
    SmokeRef shot_ptr{};
    SmokeRef shot_weapon{};
    int32_t shot_xyz[3]{};
    uint32_t shot_due{};
    uint32_t weapon_flags{};
    int32_t weapon_delay{};
    uint32_t game_tick{};
    SmokeRef match{};
    /// Index into smoke_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into smoke_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SmokeCase smoke_cases[] = {
    {{smoke_shot, 0},
     {smoke_weapon, 0},
     {17, -5, 88},
     10u,
     65536u,
     5,
     10u,
     {smoke_game, 0},
     0,
     1,
     0,
     1},
    {{smoke_shot, 0},
     {smoke_weapon, 0},
     {17, -5, 88},
     10u,
     65536u,
     5,
     9u,
     {smoke_game, 0},
     1,
     0,
     1,
     0},
    {{smoke_shot, 0},
     {smoke_weapon, 0},
     {17, -5, 88},
     0u,
     65536u,
     5,
     4294967295u,
     {smoke_game, 0},
     1,
     1,
     1,
     1},
    {{smoke_shot, 0},
     {smoke_weapon, 0},
     {17, -5, 88},
     2147483648u,
     65536u,
     5,
     5u,
     {smoke_game, 0},
     2,
     0,
     2,
     0},
    {{smoke_shot, 0},
     {smoke_weapon, 0},
     {17, -5, 88},
     5u,
     65536u,
     5,
     2147483648u,
     {smoke_game, 0},
     2,
     1,
     2,
     1},
    {{smoke_shot, 0},
     {smoke_weapon, 0},
     {17, -5, 88},
     4294967294u,
     65536u,
     5,
     4294967295u,
     {smoke_game, 0},
     3,
     4,
     3,
     1},
    {{smoke_shot, 0},
     {smoke_weapon, 0},
     {17, -5, 88},
     10u,
     0u,
     5,
     10u,
     {smoke_game, 0},
     7,
     0,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SmokeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SmokeChange smoke_changes[] = {
    {smoke_shot, 116, 0x0f},
    {smoke_shot, 116, 0x05},
    {smoke_shot, 116, 0x0a},
    {smoke_shot, 116, 0x03},
    {smoke_shot, 117, 0x00},
    {smoke_shot, 118, 0x00},
    {smoke_shot, 119, 0x00},
};

enum SmokeCalled : uint8_t { smoke_calls_puff };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SmokeCall {
    SmokeCalled called{};
    uint8_t argument_count{};
    SmokeRef arguments[2]{};
    SmokeRef result{};
};

inline constexpr SmokeCall smoke_calls[] = {
    {smoke_calls_puff, 2, {{smoke_shot, 4}, {-1, 0}}, {-1, 0}},
    {smoke_calls_puff, 2, {{smoke_shot, 4}, {-1, 0}}, {-1, 0}},
    {smoke_calls_puff, 2, {{smoke_shot, 4}, {-1, 0}}, {-1, 0}},
    {smoke_calls_puff, 2, {{smoke_shot, 4}, {-1, 0}}, {-1, 0}},
};
// End of reference cases hphzqtnsnt.

// Reference cases, generated: set ttpjhggxmx, 11 cases. Do not edit by hand.
enum ScatterBuffer : int8_t {
    scatter_shot,
    scatter_victim,
    scatter_weapon,
    scatter_config,
    scatter_options,
    scatter_thread
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScatterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScatterCase {
    ScatterRef shot_ptr{};
    ScatterRef victim_ptr{};
    /// Bit pattern.
    uint32_t scale{};
    ScatterRef shot_weapon{};
    int32_t shot_x{};
    /// Bit pattern.
    uint32_t victim_armor{};
    uint32_t weapon_flags{};
    ScatterRef config_scale{};
    uint8_t options_double_hit{};
    uint8_t options_half_hit{};
    uint32_t thread_seed{};
    ScatterRef settings{};
    uint8_t enabled{};
    int32_t result{};
    bool enabled_written{};
    uint8_t enabled_after{};
    /// Index into scatter_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scatter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScatterCase scatter_cases[] = {
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x7fc00000u,
     {scatter_weapon, 0},
     1,
     0x00000000u,
     30u,
     {scatter_options, 0},
     0u,
     0u,
     1u,
     {scatter_config, 0},
     1u,
     0,
     false,
     0,
     0,
     3,
     0,
     3},
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x3f800000u,
     {scatter_weapon, 0},
     1,
     0x3f800000u,
     30u,
     {scatter_options, 0},
     0u,
     0u,
     1u,
     {scatter_config, 0},
     1u,
     85,
     false,
     0,
     3,
     3,
     3,
     3},
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x3f800000u,
     {scatter_weapon, 0},
     1,
     0x3f800000u,
     30u,
     {scatter_options, 0},
     0u,
     1u,
     1u,
     {scatter_config, 0},
     1u,
     42,
     false,
     0,
     6,
     3,
     6,
     3},
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x3f800000u,
     {scatter_weapon, 0},
     1,
     0x3f800000u,
     30u,
     {scatter_options, 0},
     0u,
     1u,
     1u,
     {scatter_config, 0},
     1u,
     17,
     false,
     0,
     9,
     3,
     9,
     3},
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x3f800000u,
     {scatter_weapon, 0},
     1,
     0x3f800000u,
     30u,
     {scatter_options, 0},
     1u,
     0u,
     1u,
     {scatter_config, 0},
     1u,
     170,
     false,
     0,
     12,
     3,
     12,
     3},
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x3f800000u,
     {scatter_weapon, 0},
     1,
     0x40000000u,
     30u,
     {scatter_options, 0},
     0u,
     0u,
     1u,
     {scatter_config, 0},
     1u,
     43,
     false,
     0,
     15,
     3,
     15,
     3},
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x3f800000u,
     {scatter_weapon, 0},
     1,
     0x3f800000u,
     30u,
     {scatter_options, 0},
     0u,
     0u,
     1u,
     {scatter_config, 0},
     1u,
     17,
     false,
     0,
     18,
     3,
     18,
     3},
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x3f800000u,
     {scatter_weapon, 0},
     1,
     0x3f800000u,
     30u,
     {scatter_options, 0},
     0u,
     0u,
     1u,
     {scatter_config, 0},
     1u,
     51,
     false,
     0,
     21,
     3,
     21,
     3},
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x40000000u,
     {scatter_weapon, 0},
     1,
     0x00000000u,
     30u,
     {scatter_options, 0},
     0u,
     0u,
     1u,
     {scatter_config, 0},
     1u,
     -642632960,
     false,
     0,
     24,
     3,
     24,
     3},
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x3fb33333u,
     {scatter_weapon, 0},
     1,
     0x00000000u,
     30u,
     {scatter_options, 0},
     0u,
     0u,
     1u,
     {scatter_config, 0},
     1u,
     119,
     false,
     0,
     27,
     3,
     27,
     3},
    {{scatter_shot, 0},
     {scatter_victim, 0},
     0x4e000000u,
     {scatter_weapon, 0},
     1,
     0x00000000u,
     30u,
     {scatter_options, 0},
     0u,
     1u,
     9709u,
     {scatter_config, 0},
     1u,
     -536870912,
     false,
     0,
     30,
     3,
     30,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScatterChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScatterChange scatter_changes[] = {
    {scatter_thread, 20, 0xc0}, {scatter_thread, 21, 0xe2}, {scatter_thread, 22, 0x29},
    {scatter_thread, 20, 0xc0}, {scatter_thread, 21, 0xe2}, {scatter_thread, 22, 0x29},
    {scatter_thread, 20, 0xc0}, {scatter_thread, 21, 0xe2}, {scatter_thread, 22, 0x29},
    {scatter_thread, 20, 0xc0}, {scatter_thread, 21, 0xe2}, {scatter_thread, 22, 0x29},
    {scatter_thread, 20, 0xc0}, {scatter_thread, 21, 0xe2}, {scatter_thread, 22, 0x29},
    {scatter_thread, 20, 0xc0}, {scatter_thread, 21, 0xe2}, {scatter_thread, 22, 0x29},
    {scatter_thread, 20, 0xc0}, {scatter_thread, 21, 0xe2}, {scatter_thread, 22, 0x29},
    {scatter_thread, 20, 0xc0}, {scatter_thread, 21, 0xe2}, {scatter_thread, 22, 0x29},
    {scatter_thread, 20, 0xc0}, {scatter_thread, 21, 0xe2}, {scatter_thread, 22, 0x29},
    {scatter_thread, 20, 0xc0}, {scatter_thread, 21, 0xe2}, {scatter_thread, 22, 0x29},
    {scatter_thread, 20, 0xfc}, {scatter_thread, 21, 0x20}, {scatter_thread, 23, 0x7c},
};

enum ScatterCalled : uint8_t {
    scatter_calls_damage,
    scatter_calls_random_state,
    scatter_calls_hit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScatterCall {
    ScatterCalled called{};
    uint8_t argument_count{};
    ScatterRef arguments[5]{};
    ScatterRef result{};
};

inline constexpr ScatterCall scatter_calls[] = {
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 0}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit, 5, {{-1, 0}, {scatter_victim, 0}, {-1, 0}, {-1, 14}, {-1, 16384}}, {-1, 0}},
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 100}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit,
     5,
     {{-1, 0}, {scatter_victim, 0}, {-1, 85}, {-1, 14}, {-1, 16384}},
     {-1, 0}},
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 100}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit,
     5,
     {{-1, 0}, {scatter_victim, 0}, {-1, 42}, {-1, 14}, {-1, 16384}},
     {-1, 0}},
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 40}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit,
     5,
     {{-1, 0}, {scatter_victim, 0}, {-1, 17}, {-1, 14}, {-1, 16384}},
     {-1, 0}},
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 100}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit,
     5,
     {{-1, 0}, {scatter_victim, 0}, {-1, 170}, {-1, 14}, {-1, 16384}},
     {-1, 0}},
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 100}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit,
     5,
     {{-1, 0}, {scatter_victim, 0}, {-1, 43}, {-1, 14}, {-1, 16384}},
     {-1, 0}},
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 20}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit,
     5,
     {{-1, 0}, {scatter_victim, 0}, {-1, 17}, {-1, 14}, {-1, 16384}},
     {-1, 0}},
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 60}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit,
     5,
     {{-1, 0}, {scatter_victim, 0}, {-1, 51}, {-1, 14}, {-1, 16384}},
     {-1, 0}},
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 2147483647}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit,
     5,
     {{-1, 0}, {scatter_victim, 0}, {-1, 3652334336}, {-1, 14}, {-1, 644235264}},
     {-1, 0}},
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 100}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit,
     5,
     {{-1, 0}, {scatter_victim, 0}, {-1, 119}, {-1, 14}, {-1, 16384}},
     {-1, 0}},
    {scatter_calls_damage, 2, {{scatter_weapon, 0}, {scatter_victim, 0}}, {-1, 11534336}},
    {scatter_calls_random_state, 0, {}, {scatter_thread, 0}},
    {scatter_calls_hit,
     5,
     {{-1, 0}, {scatter_victim, 0}, {-1, 3758096384}, {-1, 14}, {-1, 3435937792}},
     {-1, 0}},
};
// End of reference cases ttpjhggxmx.

namespace combat = oa::kingdoms::sim::combat;

template <typename Record, typename Row, typename Change>
Record
with_changes(Record initial, const Row& row, const Change* changes, int buffer, uint32_t base = 0) {
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        const auto offset = change.offset - base;
        OA_CHECK(change.buffer == buffer && offset < sizeof(initial));
        if (change.buffer == buffer && offset < sizeof(initial))
            reinterpret_cast<unsigned char*>(&initial)[offset] = change.value;
    }
    return initial;
}

void check_mark() {
    oa::kingdoms::KingdomsUnit only{};
    OA_CHECK(combat::unit_from({&only, nullptr}, 1) == nullptr);
    OA_CHECK(combat::unit_from({&only, &only}, 2) == nullptr);
    OA_CHECK(combat::unit_from({&only, &only}, 1) == &only);

    for (const auto& row : dirty_cases) {
        World world;
        bind(world);
        oa::kingdoms::KingdomsShot shot{};
        const bool owned = row.shot_owner.buffer == dirty_unit;
        shot.owner = owned ? 2u : 0u;
        shot.flags = row.shot_flags;
        auto& owner = world.units[1];
        owner.dirty_bits = row.unit_bits;
        const auto expected = with_changes(owner, row, dirty_changes, dirty_unit);
        OA_CHECK(
            combat::sim_mark_weapon_bits(shot, row.second, row.third, world.env) ==
            (owned ? &owner : nullptr)
        );
        OA_CHECK(std::memcmp(&expected, &owner, sizeof owner) == 0);
    }
}

void check_range() {
    oa::kingdoms::KingdomsUnit unit{};
    oa::kingdoms::KingdomsWeapon weapon{};
    auto points = [&](const auto& cases, auto check) {
        for (const auto& row : cases) {
            unit.pos_x = row.unit_x;
            unit.pos_z = row.unit_z;
            const int32_t point[] = {row.goal_x, row.goal_y, row.goal_z};
            weapon.range = row.weapon_reach;
            weapon.flags = row.weapon_flags;
            OA_CHECK(check(unit, point, weapon) == row.result);
        }
    };
    auto targets = [&](const auto& cases, auto check) {
        for (const auto& row : cases) {
            unit.pos_x = row.unit_x;
            unit.pos_z = row.unit_z;
            oa::kingdoms::KingdomsUnit target{};
            target.pos_x = row.goal_x;
            target.pos_y = row.goal_y;
            target.pos_z = row.goal_z;
            target.flags = row.goal_flags;
            weapon.range = row.weapon_reach;
            weapon.flags = row.weapon_flags;
            OA_CHECK(check(unit, target, weapon) == row.result);
        }
    };
    points(point_cases, combat::sim_point_in_weapon_range);
    points(drop_point_cases, combat::sim_forward_point_range);
    targets(aimed_cases, combat::sim_target_in_weapon_range);
    targets(drop_aimed_cases, combat::sim_forward_target_range);
}

void check_arm_and_labels() {
    for (const auto& row : cooldown_cases) {
        World world;
        bind(world);
        world.draw_state = row.seed;
        world.units[1].flags = row.unit_flags;
        world.game->sim_tick = row.game_tick;
        oa::kingdoms::sim::orders::OrderPiece piece{};
        piece.pieces = row.piece_gate;
        piece.wake_tick = row.piece_wake;
        const auto expected = with_changes(piece, row, cooldown_changes, cooldown_piece);
        OA_CHECK(
            combat::sim_order_weapon_wait(world.units[1], piece, row.unused, world.env) ==
            row.result
        );
        OA_CHECK(std::memcmp(&piece, &expected, sizeof piece) == 0);
        OA_CHECK(world.draw_state == row.seed_after);
        OA_CHECK(world.fire_armed_count == row.call_count);
        if (row.call_count) {
            const auto& call = cooldown_calls[row.first_call];
            OA_CHECK(
                call.called == cooldown_calls_armed && call.arguments[0].buffer == cooldown_unit
            );
            OA_CHECK(world.armed_unit == &world.units[1] && world.armed_seed == row.seed);
        }
    }
    for (const auto& row : tokens_cases) {
        constexpr char text[][16] = {"command", "fire", "joy", "frozen", "bluefire", "reloadtime"};
        EffectLabels labels{};
        labels.count = row.labels_count;
        for (std::size_t i = 0; i < std::size(row.labels_words); ++i) {
            const auto word = row.labels_words[i];
            if (word.buffer == tokens_text)
                labels.entry[i] = text[static_cast<std::size_t>(word.offset) / sizeof text[0]];
        }
        uint8_t flag = row.output_flag;
        combat::sim_command_bluefire_reload(labels, flag);
        OA_CHECK(flag == with_changes(row.output_flag, row, tokens_changes, tokens_output, 4));
    }
}

namespace levels {
// Reference cases, generated: set nnkxnhvgws, 2 cases. Do not edit by hand.
enum VeteranBuffer : int8_t { veteran_veteran, veteran_target, veteran_first, veteran_second };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VeteranRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VeteranCase {
    VeteranRef veteran_ptr{};
    VeteranRef target_ptr{};
    int32_t count{};
    VeteranRef veteran_definition{};
    /// Bit pattern.
    uint32_t veteran_experience{};
    int32_t veteran_xp{};
    VeteranRef target_definition{};
    uint32_t first_health{};
    /// Bit pattern.
    uint32_t first_time{};
    int32_t first_step{};
    uint32_t second_health{};
    /// Bit pattern.
    uint32_t second_time{};
    int32_t result{};
};

inline constexpr VeteranCase veteran_cases[] = {
    {{veteran_veteran, 0},
     {veteran_target, 0},
     1,
     {veteran_first, 0},
     0x00000000u,
     100,
     {veteran_second, 0},
     11000u,
     0x40400000u,
     100,
     10000u,
     0x40e00000u,
     10},
    {{veteran_veteran, 0},
     {veteran_target, 0},
     1,
     {veteran_first, 0},
     0x3f8ccccdu,
     100,
     {veteran_second, 0},
     11000u,
     0x40400000u,
     100,
     10000u,
     0x40e00000u,
     11},
};
// End of reference cases nnkxnhvgws.
} // namespace levels

void check_veteran() {
    World world;
    bind(world);
    // WalkHooks resolves records by match slot. Its level provider reads the
    // recorded experience and step when the core finds no override.
    static oa::kingdoms::KingdomsUnitDef definitions[3]{};
    walk::WalkHooks hooks{};
    hooks.record_at = [](void*, walk::RecordKind kind, oa_ref32 ref) -> void* {
        OA_CHECK(kind == walk::RecordKind::definition);
        return ref < std::size(definitions) ? &definitions[ref] : nullptr;
    };
    hooks.veteran_level = [](void*, const oa::kingdoms::KingdomsUnit& unit) {
        const auto step = static_cast<int32_t>(definitions[unit.def].experience);
        OA_CHECK(step != 0);
        return step == 0 ? 0 : unit.experience / step;
    };
    world.env.walk = &hooks;
    world.env.definitions = {definitions, 3};
    auto& veteran = world.units[0];
    auto& target = world.units[1];
    veteran.def = 1;
    target.def = 2;
    const auto check = [&](const auto& row) {
        definitions[1].max_damage = row.first_health;
        definitions[1].worker_time = std::bit_cast<float>(row.first_time);
        definitions[2].max_damage = row.second_health;
        definitions[2].worker_time = std::bit_cast<float>(row.second_time);
        veteran.level_override = std::bit_cast<float>(row.veteran_experience);
        OA_CHECK(
            combat::sim_experience_at_least_one(veteran, target, row.count, world.env) == row.result
        );
    };
    for (const auto& row : veteran_cases)
        check(row);
    for (const auto& row : levels::veteran_cases) {
        veteran.experience = row.veteran_xp;
        definitions[1].experience = static_cast<uint32_t>(row.first_step);
        check(row);
    }
#ifndef _WIN32
    // No definition slot, the first slot past the table, and a missing table
    // must each name the missing definition before reading its fields.
    const auto require_definition = [&] {
        combat::sim_experience_at_least_one(veteran, target, 1, world.env);
    };
    expect_abort("unit_def", [&] {
        target.def = 0;
        require_definition();
    });
    expect_abort("unit_def", [&] {
        target.def = std::size(definitions);
        require_definition();
    });
    expect_abort("unit_def", [&] {
        world.env.definitions.items = nullptr;
        require_definition();
    });
#endif
}

void check_spread_trace() {
    for (const auto& row : spread_cases) {
        World world;
        bind(world);
        SpreadSource source{};
        source.piece = row.source_piece;
        world.draw_state = row.seed;
        world.env.spread_extra = row.extra_show;
        int32_t position[] = {row.position_xyz[0], row.position_xyz[1], row.position_xyz[2]};
        world.spread_return = position;
        combat::cob_emit_piece_burst(source, row.subject, row.marks, world.env);
        OA_CHECK(world.draw_state == (row.seed_written ? row.seed_after : row.seed));
        OA_CHECK(world.spread_trace.size() == row.call_count);
        std::size_t picture = 0;
        for (uint32_t i = 0; i < row.call_count && i < world.spread_trace.size(); ++i) {
            const auto& call = spread_calls[row.first_call + i];
            OA_CHECK(world.spread_trace[i] == call.called);
            if (call.called == spread_calls_position) {
                OA_CHECK(
                    world.spread_piece == call.arguments[1].offset &&
                    world.spread_subject == call.arguments[2].offset
                );
            } else if (call.called == spread_calls_picture) {
                OA_CHECK(picture < world.emits.size());
                if (picture >= world.emits.size())
                    break;
                const auto& emit = world.emits[picture++];
                OA_CHECK(
                    emit.kind == call.arguments[1].offset &&
                    emit.extra == static_cast<int32_t>(call.arguments[2].offset)
                );
                OA_CHECK(emit.x == 4 && emit.y == 5 && emit.z == 6);
            } else {
                const auto& burst = world.burst;
                OA_CHECK(burst.source == 42u && burst.subject == 7u && burst.reach == 900);
                OA_CHECK(burst.zero_a == 0 && burst.zero_b == 0 && burst.zero_c == 0);
                OA_CHECK(
                    burst.along == 53248 && burst.across == 147456 && burst.vertical == -53248
                );
                OA_CHECK(burst.primary == (row.marks == 0 ? 0 : 1));
                OA_CHECK(burst.marks == (row.marks == 0 ? 0u : 111u));
                OA_CHECK(world.seed_at_burst == row.seed_after);
            }
        }
    }
}

void check_smoke() {
    for (const auto& row : smoke_cases) {
        World world;
        bind(world);
        world.game->sim_tick = row.game_tick;
        world.weapons[1].flags = row.weapon_flags;
        world.weapons[1].smoke_delay = row.weapon_delay;
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.live_x = row.shot_xyz[0];
        shot.live_y = row.shot_xyz[1];
        shot.live_z = row.shot_xyz[2];
        shot.smoke_due = static_cast<int32_t>(row.shot_due);
        const auto expected = with_changes(shot, row, smoke_changes, smoke_shot);
        combat::sim_pulse_weapon_effect(shot, world.env);
        OA_CHECK(std::memcmp(&shot, &expected, sizeof shot) == 0);
        OA_CHECK(world.smoke_count == row.call_count);
        if (row.call_count) {
            const auto& call = smoke_calls[row.first_call];
            OA_CHECK(call.called == smoke_calls_puff && call.arguments[0].buffer == smoke_shot);
            OA_CHECK(call.arguments[0].offset == offsetof(oa::kingdoms::KingdomsShot, live_x));
            OA_CHECK(world.smoke_kind == call.arguments[1].offset);
            OA_CHECK(std::memcmp(world.smoke_position, row.shot_xyz, sizeof row.shot_xyz) == 0);
        }
    }
}

void check_scatter() {
    for (const auto& row : scatter_cases) {
        World world;
        bind(world);
        auto& victim = world.units[1];
        victim.armor_work = std::bit_cast<float>(row.victim_armor);
        world.env.damage_scatter = row.enabled;
        world.damage_scale.doubled = row.options_double_hit;
        world.damage_scale.halved = row.options_half_hit;
        world.random_state = row.thread_seed;
        world.weapons[1].flags = row.weapon_flags;
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.live_x = row.shot_x;
        OA_CHECK(row.call_count == 3);
        const auto* calls = scatter_calls + row.first_call;
        OA_CHECK(
            calls[0].called == scatter_calls_damage &&
            calls[1].called == scatter_calls_random_state && calls[2].called == scatter_calls_hit
        );
        world.damage_value = static_cast<int32_t>(calls[0].result.offset);
        const auto before = shot;
        const auto unit = victim;
        OA_CHECK(
            combat::sim_scatter_weapon_damage(
                shot, victim, std::bit_cast<float>(row.scale), world.env
            ) == row.result
        );
        OA_CHECK(
            std::memcmp(&shot, &before, sizeof shot) == 0 &&
            std::memcmp(&victim, &unit, sizeof victim) == 0
        );
        OA_CHECK(world.damage_weapon == &world.weapons[1] && world.damage_unit == &victim);
        OA_CHECK(world.seed_at_damage == row.thread_seed);
        OA_CHECK(
            world.random_state ==
            with_changes(row.thread_seed, row, scatter_changes, scatter_thread, 20)
        );
        OA_CHECK(
            world.roll_calls.size() == 1 &&
            world.roll_calls.front().random_state == world.random_state
        );
        const auto& args = calls[2].arguments;
        OA_CHECK(world.hit_count == 1 && world.hit_owner == nullptr && world.hit_victim == &victim);
        OA_CHECK(world.hit_damage == static_cast<int32_t>(args[2].offset));
        OA_CHECK(
            world.hit_kind == args[3].offset &&
            world.hit_heading == static_cast<uint16_t>(args[4].offset)
        );
    }
}

// Reference cases, generated: set qhrptjmkmr, 3 cases. Do not edit by hand.
enum ClaimSlotBuffer : int8_t { claim_slot_shots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClaimSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClaimSlotCase {
    int32_t shots_x{};
    uint32_t shots_target{};
    uint32_t shots_effect{};
    uint32_t shots_a{};
    uint32_t shots_b{};
    uint32_t shots_c{};
    uint8_t shots_cleared[4]{};
    uint32_t shots_flags{};
    uint32_t shots_last{};
    int32_t count{};
    ClaimSlotRef pool{};
    ClaimSlotRef result{};
    bool count_written{};
    int32_t count_after{};
    /// Index into claim_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClaimSlotCase claim_slot_cases[] = {
    {99,
     4u,
     5u,
     6u,
     7u,
     8u,
     {9u, 10u, 11u, 12u},
     4294967295u,
     0u,
     0,
     {claim_slot_shots, 0},
     {claim_slot_shots, 0},
     true,
     1,
     0,
     10},
    {0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0u, 0u, 0u, 0u},
     0u,
     4294967295u,
     299,
     {claim_slot_shots, 0},
     {claim_slot_shots, 65780},
     true,
     300,
     10,
     1},
    {0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0u, 0u, 0u, 0u},
     0u,
     4294967295u,
     300,
     {claim_slot_shots, 0},
     {-1, 0},
     false,
     0,
     11,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClaimSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClaimSlotChange claim_slot_changes[] = {
    {claim_slot_shots, 120, 0x00},
    {claim_slot_shots, 147, 0x00},
    {claim_slot_shots, 148, 0x00},
    {claim_slot_shots, 149, 0x00},
    {claim_slot_shots, 150, 0x00},
    {claim_slot_shots, 164, 0x00},
    {claim_slot_shots, 168, 0x00},
    {claim_slot_shots, 172, 0x00},
    {claim_slot_shots, 176, 0x00},
    {claim_slot_shots, 216, 0xfd},
    {claim_slot_shots, 65996, 0xfd},
};

// End of reference cases qhrptjmkmr.
// Reference cases, generated: set qsswgqvgzn, 1 case. Do not edit by hand.
enum EmptyPoolBuffer : int8_t { empty_pool_shots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EmptyPoolRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EmptyPoolCase {
    uint32_t shots_first{};
    uint32_t shots_middle{};
    uint32_t shots_last{};
    int32_t count{};
    EmptyPoolRef pool{};
    bool count_written{};
    int32_t count_after{};
    /// Index into empty_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into empty_pool_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EmptyPoolCase empty_pool_cases[] = {
    {3u, 42u, 1560281088u, 113, {-1, 0}, true, 0, 0, 3, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EmptyPoolChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EmptyPoolChange empty_pool_changes[] = {
    {empty_pool_shots, 0, 0x00},
    {empty_pool_shots, 33000, 0x00},
    {empty_pool_shots, 65999, 0x00},
};

enum EmptyPoolCalled : uint8_t { empty_pool_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EmptyPoolCall {
    EmptyPoolCalled called{};
    uint8_t argument_count{};
    EmptyPoolRef arguments[2]{};
    EmptyPoolRef result{};
};

inline constexpr EmptyPoolCall empty_pool_calls[] = {
    {empty_pool_calls_allocate, 2, {{-3, 0}, {-1, 66000}}, {empty_pool_shots, 0}},
};

// End of reference cases qsswgqvgzn.
// Reference cases, generated: set jkjgsjyhks, 2 cases. Do not edit by hand.
enum CloseGapsBuffer : int8_t { close_gaps_game, close_gaps_shots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseGapsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseGapsCase {
    CloseGapsRef game_focus{};
    uint32_t game_focus_word{};
    uint32_t shots_first{};
    uint32_t shots_second{};
    int32_t shots_source{};
    int32_t shots_destination{};
    CloseGapsRef shots_link{};
    CloseGapsRef match{};
    int32_t count{};
    CloseGapsRef pool{};
    bool count_written{};
    int32_t count_after{};
    /// Index into close_gaps_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CloseGapsCase close_gaps_cases[] = {
    {{close_gaps_shots, 440},
     939614392u,
     2u,
     2u,
     31,
     42,
     {close_gaps_shots, 660},
     {close_gaps_game, 0},
     4,
     {close_gaps_shots, 0},
     true,
     2,
     0,
     14},
    {{-1, 0},
     0u,
     2u,
     0u,
     0,
     0,
     {-1, 0},
     {close_gaps_game, 0},
     1,
     {close_gaps_shots, 0},
     true,
     0,
     14,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseGapsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CloseGapsChange close_gaps_changes[] = {
    {close_gaps_game, 85672, 0x00},
    {close_gaps_game, 85673, 0x5f},
    {close_gaps_shots, 4, 0x1f},
    {close_gaps_shots, 58, 0x02},
    {close_gaps_shots, 132, 0xdc},
    {close_gaps_shots, 133, 0x5f},
    {close_gaps_shots, 134, 0x01},
    {close_gaps_shots, 135, 0x38},
    {close_gaps_shots, 216, 0x00},
    {close_gaps_shots, 224, 0x2a},
    {close_gaps_shots, 278, 0x03},
    {close_gaps_shots, 436, 0x00},
    {close_gaps_shots, 498, 0x02},
    {close_gaps_shots, 718, 0x03},
};

// End of reference cases jkjgsjyhks.
// Reference cases, generated: set gtzgrqjjzt, 2 cases. Do not edit by hand.
enum AttachSlotsBuffer : int8_t {
    attach_slots_unit,
    attach_slots_def,
    attach_slots_weapon,
    attach_slots_slow
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AttachSlotsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AttachSlotsCase {
    AttachSlotsRef actor{};
    uint32_t unit_script{};
    AttachSlotsRef unit_def{};
    AttachSlotsRef unit_first{};
    AttachSlotsRef unit_middle{};
    AttachSlotsRef unit_last{};
    uint32_t unit_old_a{};
    uint32_t unit_old_b{};
    uint32_t unit_old_c{};
    uint16_t unit_a{};
    uint16_t unit_b{};
    uint16_t unit_c{};
    uint16_t unit_first_flags{};
    uint16_t unit_middle_flags{};
    uint16_t unit_last_flags{};
    AttachSlotsRef def_a{};
    AttachSlotsRef def_b{};
    AttachSlotsRef def_c{};
    uint32_t def_first{};
    uint32_t def_second{};
    uint16_t weapon_time{};
    uint16_t slow_time{};
    /// Index into attach_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into attach_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AttachSlotsCase attach_slots_cases[] = {
    {{attach_slots_unit, 0},
     15u,
     {attach_slots_def, 0},
     {-1, 0},
     {-1, 0},
     {attach_slots_weapon, 0},
     0u,
     0u,
     939529472u,
     16u,
     30u,
     98u,
     65535u,
     65535u,
     65535u,
     {attach_slots_weapon, 0},
     {attach_slots_slow, 0},
     {-1, 0},
     939529472u,
     939529984u,
     10u,
     40u,
     0,
     12,
     0,
     1},
    {{attach_slots_unit, 0},
     13u,
     {attach_slots_def, 0},
     {attach_slots_weapon, 0},
     {attach_slots_weapon, 0},
     {attach_slots_weapon, 0},
     939529472u,
     939529472u,
     939529472u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     12,
     9,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AttachSlotsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AttachSlotsChange attach_slots_changes[] = {
    {attach_slots_unit, 13, 0x15}, {attach_slots_unit, 15, 0x38}, {attach_slots_unit, 32, 0x00},
    {attach_slots_unit, 38, 0x04}, {attach_slots_unit, 41, 0x17}, {attach_slots_unit, 43, 0x38},
    {attach_slots_unit, 60, 0x00}, {attach_slots_unit, 66, 0x05}, {attach_slots_unit, 69, 0x00},
    {attach_slots_unit, 71, 0x00}, {attach_slots_unit, 88, 0x00}, {attach_slots_unit, 94, 0x06},
    {attach_slots_unit, 13, 0x00}, {attach_slots_unit, 15, 0x00}, {attach_slots_unit, 38, 0x04},
    {attach_slots_unit, 41, 0x00}, {attach_slots_unit, 43, 0x00}, {attach_slots_unit, 66, 0x05},
    {attach_slots_unit, 69, 0x00}, {attach_slots_unit, 71, 0x00}, {attach_slots_unit, 94, 0x06},
};

enum AttachSlotsCalled : uint8_t { attach_slots_calls_script };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AttachSlotsCall {
    AttachSlotsCalled called{};
    uint8_t argument_count{};
    AttachSlotsRef arguments[9]{};
    AttachSlotsRef result{};
};

inline constexpr AttachSlotsCall attach_slots_calls[] = {
    {attach_slots_calls_script,
     9,
     {{-1, 15}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1333}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {attach_slots_calls_script,
     9,
     {{-1, 13}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};

// End of reference cases gtzgrqjjzt.
// Reference cases, generated: set xrmxktyqzk, 5 cases. Do not edit by hand.
enum FireSlotBuffer : int8_t {
    fire_slot_unit,
    fire_slot_slot,
    fire_slot_def,
    fire_slot_weapon,
    fire_slot_thread
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FireSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FireSlotCase {
    FireSlotRef actor{};
    FireSlotRef which{};
    uint32_t unit_script{};
    FireSlotRef unit_def{};
    uint32_t unit_flags{};
    uint32_t unit_dirty{};
    uint16_t slot_flags{};
    FireSlotRef slot_weapon{};
    uint16_t slot_reload{};
    uint32_t def_traits{};
    uint16_t weapon_time{};
    uint32_t weapon_flags{};
    uint32_t thread_seed{};
    /// Index into fire_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fire_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FireSlotCase fire_slot_cases[] = {
    {{fire_slot_unit, 0},
     {fire_slot_slot, 0},
     11u,
     {fire_slot_def, 0},
     3221225472u,
     34u,
     6u,
     {fire_slot_weapon, 0},
     0u,
     65536u,
     100u,
     0u,
     1u,
     0,
     5,
     0,
     3},
    {{fire_slot_unit, 0},
     {fire_slot_slot, 0},
     11u,
     {fire_slot_def, 0},
     0u,
     34u,
     1u,
     {fire_slot_weapon, 0},
     0u,
     65536u,
     100u,
     0u,
     11026u,
     5,
     6,
     3,
     3},
    {{fire_slot_unit, 0},
     {fire_slot_slot, 0},
     11u,
     {fire_slot_def, 0},
     0u,
     34u,
     0u,
     {fire_slot_weapon, 0},
     0u,
     0u,
     5u,
     0u,
     1u,
     11,
     5,
     6,
     3},
    {{fire_slot_unit, 0},
     {fire_slot_slot, 0},
     11u,
     {fire_slot_def, 0},
     0u,
     34u,
     1u,
     {fire_slot_weapon, 0},
     0u,
     0u,
     100u,
     131072u,
     1u,
     16,
     5,
     9,
     3},
    {{fire_slot_unit, 0},
     {fire_slot_slot, 0},
     11u,
     {fire_slot_def, 0},
     0u,
     34u,
     1u,
     {fire_slot_weapon, 0},
     0u,
     0u,
     65535u,
     0u,
     9999u,
     21,
     7,
     12,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FireSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FireSlotChange fire_slot_changes[] = {
    {fire_slot_unit, 210, 0x02},  {fire_slot_slot, 20, 0x50},   {fire_slot_thread, 20, 0xc0},
    {fire_slot_thread, 21, 0xe2}, {fire_slot_thread, 22, 0x29}, {fire_slot_unit, 210, 0x01},
    {fire_slot_slot, 20, 0x53},   {fire_slot_thread, 20, 0x8d}, {fire_slot_thread, 21, 0xe5},
    {fire_slot_thread, 22, 0xcc}, {fire_slot_thread, 23, 0x8c}, {fire_slot_unit, 210, 0x01},
    {fire_slot_slot, 20, 0x04},   {fire_slot_thread, 20, 0xc0}, {fire_slot_thread, 21, 0xe2},
    {fire_slot_thread, 22, 0x29}, {fire_slot_unit, 210, 0x04},  {fire_slot_slot, 20, 0x50},
    {fire_slot_thread, 20, 0xc0}, {fire_slot_thread, 21, 0xe2}, {fire_slot_thread, 22, 0x29},
    {fire_slot_unit, 210, 0x02},  {fire_slot_slot, 20, 0xf4},   {fire_slot_slot, 21, 0x32},
    {fire_slot_thread, 20, 0x96}, {fire_slot_thread, 21, 0x25}, {fire_slot_thread, 22, 0xb3},
    {fire_slot_thread, 23, 0x7f},
};

enum FireSlotCalled : uint8_t {
    fire_slot_calls_state,
    fire_slot_calls_script,
    fire_slot_calls_after
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FireSlotCall {
    FireSlotCalled called{};
    uint8_t argument_count{};
    FireSlotRef arguments[9]{};
    FireSlotRef result{};
};

inline constexpr FireSlotCall fire_slot_calls[] = {
    {fire_slot_calls_state, 0, {}, {fire_slot_thread, 0}},
    {fire_slot_calls_script,
     9,
     {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_slot_calls_after, 2, {{fire_slot_unit, 0}, {-1, 2}}, {-1, 0}},
    {fire_slot_calls_state, 0, {}, {fire_slot_thread, 0}},
    {fire_slot_calls_script,
     9,
     {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_slot_calls_after, 2, {{fire_slot_unit, 0}, {-1, 1}}, {-1, 0}},
    {fire_slot_calls_state, 0, {}, {fire_slot_thread, 0}},
    {fire_slot_calls_script,
     9,
     {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_slot_calls_after, 2, {{fire_slot_unit, 0}, {-1, 0}}, {-1, 0}},
    {fire_slot_calls_state, 0, {}, {fire_slot_thread, 0}},
    {fire_slot_calls_script,
     9,
     {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_slot_calls_after, 2, {{fire_slot_unit, 0}, {-1, 1}}, {-1, 0}},
    {fire_slot_calls_state, 0, {}, {fire_slot_thread, 0}},
    {fire_slot_calls_script,
     9,
     {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_slot_calls_after, 2, {{fire_slot_unit, 0}, {-1, 1}}, {-1, 0}},
};

// End of reference cases xrmxktyqzk.
// Reference cases, generated: set rtnhxprsqk, 3 cases. Do not edit by hand.
enum SpawnSlotBuffer : int8_t {
    spawn_slot_game,
    spawn_slot_units,
    spawn_slot_behavior,
    spawn_slot_methods,
    spawn_slot_weapon,
    spawn_slot_notice,
    spawn_slot_shot
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpawnSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpawnSlotCase {
    SpawnSlotRef action{};
    SpawnSlotRef actor{};
    SpawnSlotRef message{};
    SpawnSlotRef game_begin{};
    uint32_t game_base{};
    SpawnSlotRef game_end{};
    uint32_t game_tick{};
    uint8_t units_seat{};
    SpawnSlotRef units_weapon{};
    uint32_t units_weapon_word{};
    uint16_t units_flags{};
    uint32_t units_target_flags{};
    uint16_t units_aim_a{};
    uint16_t units_aim_b{};
    SpawnSlotRef behavior_table{};
    uint16_t weapon_burst{};
    int16_t notice_x{};
    int16_t notice_y{};
    int16_t notice_z{};
    uint8_t notice_a{};
    uint8_t notice_b{};
    uint16_t notice_target{};
    uint8_t notice_index{};
    uint32_t shot_flags{};
    SpawnSlotRef match{};
    int32_t result{};
    /// Index into spawn_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spawn_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SpawnSlotCase spawn_slot_cases[] = {
    {{spawn_slot_behavior, 0},
     {spawn_slot_units, 0},
     {spawn_slot_notice, 0},
     {spawn_slot_units, 0},
     939634688u,
     {spawn_slot_units, 312},
     50u,
     3u,
     {spawn_slot_weapon, 0},
     939635968u,
     5u,
     16777216u,
     0u,
     0u,
     {spawn_slot_methods, 0},
     4u,
     -2,
     3,
     4,
     18u,
     52u,
     1u,
     2u,
     2148597772u,
     {spawn_slot_game, 0},
     17,
     0,
     20,
     0,
     2},
    {{spawn_slot_behavior, 0},
     {spawn_slot_units, 0},
     {spawn_slot_notice, 0},
     {spawn_slot_units, 0},
     939634688u,
     {spawn_slot_units, 312},
     50u,
     3u,
     {spawn_slot_weapon, 0},
     939635968u,
     5u,
     0u,
     0u,
     0u,
     {spawn_slot_methods, 0},
     4u,
     -2,
     3,
     4,
     18u,
     52u,
     1u,
     2u,
     2148597772u,
     {spawn_slot_game, 0},
     17,
     20,
     16,
     2,
     2},
    {{spawn_slot_behavior, 0},
     {spawn_slot_units, 0},
     {spawn_slot_notice, 0},
     {spawn_slot_units, 0},
     939634688u,
     {spawn_slot_units, 312},
     50u,
     3u,
     {spawn_slot_weapon, 0},
     939635968u,
     5u,
     16777216u,
     0u,
     0u,
     {spawn_slot_methods, 0},
     4u,
     -2,
     3,
     4,
     18u,
     52u,
     1u,
     2u,
     2148597772u,
     {spawn_slot_game, 0},
     0,
     36,
     0,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SpawnSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SpawnSlotChange spawn_slot_changes[] = {
    {spawn_slot_units, 91, 0x12}, {spawn_slot_units, 93, 0x34}, {spawn_slot_shot, 1, 0xb5},
    {spawn_slot_shot, 2, 0x01},   {spawn_slot_shot, 3, 0x38},   {spawn_slot_shot, 42, 0xfe},
    {spawn_slot_shot, 43, 0xff},  {spawn_slot_shot, 46, 0x03},  {spawn_slot_shot, 50, 0x04},
    {spawn_slot_shot, 100, 0x32}, {spawn_slot_shot, 120, 0x38}, {spawn_slot_shot, 121, 0xb1},
    {spawn_slot_shot, 122, 0x01}, {spawn_slot_shot, 123, 0x38}, {spawn_slot_shot, 125, 0xb0},
    {spawn_slot_shot, 126, 0x01}, {spawn_slot_shot, 127, 0x38}, {spawn_slot_shot, 142, 0x04},
    {spawn_slot_shot, 146, 0x03}, {spawn_slot_shot, 216, 0x04}, {spawn_slot_units, 91, 0x12},
    {spawn_slot_units, 93, 0x34}, {spawn_slot_shot, 1, 0xb5},   {spawn_slot_shot, 2, 0x01},
    {spawn_slot_shot, 3, 0x38},   {spawn_slot_shot, 42, 0xfe},  {spawn_slot_shot, 43, 0xff},
    {spawn_slot_shot, 46, 0x03},  {spawn_slot_shot, 50, 0x04},  {spawn_slot_shot, 100, 0x32},
    {spawn_slot_shot, 125, 0xb0}, {spawn_slot_shot, 126, 0x01}, {spawn_slot_shot, 127, 0x38},
    {spawn_slot_shot, 142, 0x04}, {spawn_slot_shot, 146, 0x03}, {spawn_slot_shot, 216, 0x04},
};

enum SpawnSlotCalled : uint8_t { spawn_slot_calls_claim, spawn_slot_calls_place };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpawnSlotCall {
    SpawnSlotCalled called{};
    uint8_t argument_count{};
    SpawnSlotRef arguments[4]{};
    SpawnSlotRef result{};
};

inline constexpr SpawnSlotCall spawn_slot_calls[] = {
    {spawn_slot_calls_claim, 0, {}, {spawn_slot_shot, 0}},
    {spawn_slot_calls_place,
     4,
     {{spawn_slot_behavior, 0},
      {spawn_slot_shot, 0},
      {spawn_slot_units, 0},
      {spawn_slot_units, 68}},
     {-1, 17}},
    {spawn_slot_calls_claim, 0, {}, {spawn_slot_shot, 0}},
    {spawn_slot_calls_place,
     4,
     {{spawn_slot_behavior, 0},
      {spawn_slot_shot, 0},
      {spawn_slot_units, 0},
      {spawn_slot_units, 68}},
     {-1, 17}},
    {spawn_slot_calls_claim, 0, {}, {-1, 0}},
};

// End of reference cases rtnhxprsqk.
// Reference cases, generated: set mkkskrzsrh, 5 cases. Do not edit by hand.
enum NoticeSlotBuffer : int8_t {
    notice_slot_game,
    notice_slot_units,
    notice_slot_def,
    notice_slot_weapon,
    notice_slot_notice
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NoticeSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NoticeSlotCase {
    uint32_t unused{};
    NoticeSlotRef message{};
    NoticeSlotRef game_begin{};
    uint32_t game_base{};
    NoticeSlotRef game_end{};
    uint32_t game_tick{};
    NoticeSlotRef units_base_def{};
    uint32_t units_base_flags{};
    NoticeSlotRef units_other_def{};
    uint32_t units_other_flags{};
    NoticeSlotRef def_second{};
    uint32_t weapon_behavior{};
    uint16_t notice_shooter{};
    uint8_t notice_index{};
    NoticeSlotRef match{};
    /// Index into notice_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NoticeSlotCase notice_slot_cases[] = {
    {57005u,
     {notice_slot_notice, 0},
     {notice_slot_units, 0},
     939634688u,
     {notice_slot_units, 312},
     0u,
     {notice_slot_def, 0},
     16777216u,
     {notice_slot_def, 0},
     16777216u,
     {notice_slot_weapon, 0},
     9u,
     1u,
     1u,
     {notice_slot_game, 0},
     0,
     1},
    {57005u,
     {notice_slot_notice, 0},
     {notice_slot_units, 0},
     939634688u,
     {notice_slot_units, 312},
     0u,
     {notice_slot_def, 0},
     16777216u,
     {notice_slot_def, 0},
     16777216u,
     {notice_slot_weapon, 0},
     9u,
     0u,
     1u,
     {notice_slot_game, 0},
     1,
     0},
    {57005u,
     {notice_slot_notice, 0},
     {notice_slot_units, 0},
     939634688u,
     {notice_slot_units, 312},
     0u,
     {notice_slot_def, 0},
     16777216u,
     {notice_slot_def, 0},
     0u,
     {notice_slot_weapon, 0},
     9u,
     1u,
     1u,
     {notice_slot_game, 0},
     1,
     0},
    {57005u,
     {notice_slot_notice, 0},
     {notice_slot_units, 0},
     939634688u,
     {notice_slot_units, 312},
     0u,
     {notice_slot_def, 0},
     16777216u,
     {notice_slot_def, 0},
     16777216u,
     {-1, 0},
     9u,
     1u,
     1u,
     {notice_slot_game, 0},
     1,
     0},
    {57005u,
     {notice_slot_notice, 0},
     {notice_slot_units, 0},
     939634688u,
     {notice_slot_units, 312},
     0u,
     {notice_slot_def, 0},
     16777216u,
     {notice_slot_def, 0},
     16777216u,
     {notice_slot_weapon, 0},
     9u,
     1u,
     3u,
     {notice_slot_game, 0},
     1,
     0},
};

enum NoticeSlotCalled : uint8_t { notice_slot_calls_spawn };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NoticeSlotCall {
    NoticeSlotCalled called{};
    uint8_t argument_count{};
    NoticeSlotRef arguments[3]{};
    NoticeSlotRef result{};
};

inline constexpr NoticeSlotCall notice_slot_calls[] = {
    {notice_slot_calls_spawn,
     3,
     {{-1, 9}, {notice_slot_units, 312}, {notice_slot_notice, 0}},
     {-1, 0}},
};
// End of reference cases mkkskrzsrh.

// Apply the recorded edits to a copy so that stray writes also fail the check.
template <typename Record, typename Change>
void apply_slot_change(Record& expected, const Change& change, uint32_t start = 0) {
    const uint32_t offset = change.offset - start;
    OA_CHECK(offset < sizeof(expected));
    if (offset < sizeof(expected))
        reinterpret_cast<unsigned char*>(&expected)[offset] = change.value;
}

void check_claim_and_clear() {
    OA_CHECK(ShotPool::capacity == 300);
    for (const auto& row : claim_slot_cases) {
        ShotPool pool{};
        pool.count = row.count;
        auto& first = pool.shots[0];
        first.live_x = row.shots_x;
        first.target = row.shots_target;
        first.effect = row.shots_effect;
        first.object_a = row.shots_a;
        first.object_b = row.shots_b;
        first.object_c = row.shots_c;
        first.model = std::bit_cast<uint32_t>(row.shots_cleared);
        first.flags = row.shots_flags;
        pool.shots[299].flags = row.shots_last;
        auto expected = pool;
        for (uint32_t i = 0; i < row.change_count; ++i)
            apply_slot_change(expected.shots, claim_slot_changes[row.first_change + i]);

        const auto* shot = oa::kingdoms::sim::combat::sim_claim_shot(pool);
        if (row.result.buffer == claim_slot_shots) {
            const auto index = static_cast<std::size_t>(row.result.offset) / sizeof(*shot);
            OA_CHECK(shot == &pool.shots[index]);
        } else {
            OA_CHECK(shot == nullptr);
        }
        OA_CHECK(pool.count == (row.count_written ? row.count_after : row.count));
        OA_CHECK(std::memcmp(pool.shots, expected.shots, sizeof(pool.shots)) == 0);
    }
    for (const auto& row : empty_pool_cases) {
        ShotPool pool{};
        pool.count = row.count;
        pool.shots[0].weapon = row.shots_first;
        pool.shots[150].weapon = row.shots_middle;
        pool.shots[299].flags = row.shots_last;
        auto expected = pool;
        for (uint32_t i = 0; i < row.change_count; ++i)
            apply_slot_change(expected.shots, empty_pool_changes[row.first_change + i]);

        oa::kingdoms::sim::combat::sim_alloc_weapon_array(pool);
        const auto& allocation = empty_pool_calls[row.first_call];
        OA_CHECK(static_cast<int64_t>(sizeof(pool.shots)) == allocation.arguments[1].offset);
        OA_CHECK(pool.count == row.count_after);
        OA_CHECK(std::memcmp(pool.shots, expected.shots, sizeof(pool.shots)) == 0);
    }
}

// Reference cases, generated: set rhzykknjgx, 8 cases. Do not edit by hand.
enum RetireShotBuffer : int8_t {
    retire_shot_game,
    retire_shot_shots,
    retire_shot_spell,
    retire_shot_objects
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RetireShotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RetireShotCase {
    const char* name{};
    RetireShotRef subject{};
    RetireShotRef game_focus{};
    uint32_t game_x{};
    int32_t game_y{};
    uint32_t game_z{};
    uint16_t game_hold{};
    RetireShotRef shots_weapon{};
    int32_t shots_x{};
    int32_t shots_y{};
    int32_t shots_z{};
    RetireShotRef shots_effect{};
    RetireShotRef shots_a{};
    RetireShotRef shots_b{};
    RetireShotRef shots_c{};
    uint32_t shots_flags{};
    uint16_t spell_hold{};
    RetireShotRef match{};
    /// Index into retire_shot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into retire_shot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RetireShotCase retire_shot_cases[] = {
    {"followed with all dependencies",
     {retire_shot_shots, 220},
     {retire_shot_shots, 220},
     1234567u,
     -99988,
     2276113356u,
     901u,
     {retire_shot_spell, 0},
     -2147483647,
     12345678,
     -3,
     {retire_shot_objects, 16},
     {retire_shot_objects, 4},
     {retire_shot_objects, 8},
     {retire_shot_objects, 12},
     2864434397u,
     65535u,
     {retire_shot_game, 0},
     0,
     35,
     0,
     5},
    {"followed with no hold",
     {retire_shot_shots, 220},
     {retire_shot_shots, 220},
     1234567u,
     -99988,
     2276113356u,
     901u,
     {retire_shot_spell, 0},
     -2147483647,
     12345678,
     -3,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {retire_shot_game, 0},
     35,
     19,
     5,
     0},
    {"following another shot",
     {retire_shot_shots, 220},
     {retire_shot_shots, 0},
     1234567u,
     -99988,
     2276113356u,
     901u,
     {retire_shot_spell, 0},
     -2147483647,
     12345678,
     -3,
     {retire_shot_objects, 16},
     {retire_shot_objects, 8},
     {retire_shot_objects, 12},
     {retire_shot_objects, 4},
     4294967295u,
     17u,
     {retire_shot_game, 0},
     54,
     16,
     5,
     5},
    {"no focus, no dependencies",
     {retire_shot_shots, 220},
     {-1, 0},
     1234567u,
     -99988,
     2276113356u,
     901u,
     {retire_shot_spell, 0},
     -2147483647,
     12345678,
     -3,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     17u,
     {retire_shot_game, 0},
     70,
     1,
     10,
     0},
    {"first only",
     {retire_shot_shots, 220},
     {-1, 0},
     1234567u,
     -99988,
     2276113356u,
     901u,
     {retire_shot_spell, 0},
     -2147483647,
     12345678,
     -3,
     {-1, 0},
     {retire_shot_objects, 4},
     {-1, 0},
     {-1, 0},
     1u,
     17u,
     {retire_shot_game, 0},
     71,
     5,
     10,
     1},
    {"second only",
     {retire_shot_shots, 220},
     {retire_shot_shots, 0},
     1234567u,
     -99988,
     2276113356u,
     901u,
     {retire_shot_spell, 0},
     -2147483647,
     12345678,
     -3,
     {-1, 0},
     {-1, 0},
     {retire_shot_objects, 8},
     {-1, 0},
     10u,
     17u,
     {retire_shot_game, 0},
     76,
     4,
     11,
     1},
    {"third only",
     {retire_shot_shots, 220},
     {retire_shot_shots, 220},
     1234567u,
     -99988,
     2276113356u,
     901u,
     {retire_shot_spell, 0},
     -2147483647,
     12345678,
     -3,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {retire_shot_objects, 12},
     65280u,
     17u,
     {retire_shot_game, 0},
     80,
     23,
     12,
     1},
    {"effect only",
     {retire_shot_shots, 220},
     {retire_shot_shots, 220},
     1234567u,
     -99988,
     2276113356u,
     901u,
     {retire_shot_spell, 0},
     -2147483647,
     12345678,
     -3,
     {retire_shot_objects, 16},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     2u,
     17u,
     {retire_shot_game, 0},
     103,
     22,
     13,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RetireShotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RetireShotChange retire_shot_changes[] = {
    {retire_shot_game, 85672, 0x00}, {retire_shot_game, 85673, 0x00},
    {retire_shot_game, 85674, 0x00}, {retire_shot_game, 85675, 0x00},
    {retire_shot_game, 85740, 0x01}, {retire_shot_game, 85741, 0x00},
    {retire_shot_game, 85742, 0x00}, {retire_shot_game, 85743, 0x80},
    {retire_shot_game, 85744, 0x4e}, {retire_shot_game, 85745, 0x61},
    {retire_shot_game, 85746, 0xbc}, {retire_shot_game, 85747, 0x00},
    {retire_shot_game, 85748, 0xfd}, {retire_shot_game, 85749, 0xff},
    {retire_shot_game, 85750, 0xff}, {retire_shot_game, 85751, 0xff},
    {retire_shot_game, 85752, 0xff}, {retire_shot_game, 85753, 0xff},
    {retire_shot_shots, 384, 0x00},  {retire_shot_shots, 385, 0x00},
    {retire_shot_shots, 386, 0x00},  {retire_shot_shots, 387, 0x00},
    {retire_shot_shots, 388, 0x00},  {retire_shot_shots, 389, 0x00},
    {retire_shot_shots, 390, 0x00},  {retire_shot_shots, 391, 0x00},
    {retire_shot_shots, 392, 0x00},  {retire_shot_shots, 393, 0x00},
    {retire_shot_shots, 394, 0x00},  {retire_shot_shots, 395, 0x00},
    {retire_shot_shots, 396, 0x00},  {retire_shot_shots, 397, 0x00},
    {retire_shot_shots, 398, 0x00},  {retire_shot_shots, 399, 0x00},
    {retire_shot_shots, 436, 0xdf},  {retire_shot_game, 85672, 0x00},
    {retire_shot_game, 85673, 0x00}, {retire_shot_game, 85674, 0x00},
    {retire_shot_game, 85675, 0x00}, {retire_shot_game, 85740, 0x01},
    {retire_shot_game, 85741, 0x00}, {retire_shot_game, 85742, 0x00},
    {retire_shot_game, 85743, 0x80}, {retire_shot_game, 85744, 0x4e},
    {retire_shot_game, 85745, 0x61}, {retire_shot_game, 85746, 0xbc},
    {retire_shot_game, 85747, 0x00}, {retire_shot_game, 85748, 0xfd},
    {retire_shot_game, 85749, 0xff}, {retire_shot_game, 85750, 0xff},
    {retire_shot_game, 85751, 0xff}, {retire_shot_game, 85752, 0x00},
    {retire_shot_game, 85753, 0x00}, {retire_shot_shots, 436, 0x02},
    {retire_shot_shots, 384, 0x00},  {retire_shot_shots, 385, 0x00},
    {retire_shot_shots, 386, 0x00},  {retire_shot_shots, 387, 0x00},
    {retire_shot_shots, 388, 0x00},  {retire_shot_shots, 389, 0x00},
    {retire_shot_shots, 390, 0x00},  {retire_shot_shots, 391, 0x00},
    {retire_shot_shots, 392, 0x00},  {retire_shot_shots, 393, 0x00},
    {retire_shot_shots, 394, 0x00},  {retire_shot_shots, 395, 0x00},
    {retire_shot_shots, 396, 0x00},  {retire_shot_shots, 397, 0x00},
    {retire_shot_shots, 398, 0x00},  {retire_shot_shots, 399, 0x00},
    {retire_shot_shots, 436, 0x02},  {retire_shot_shots, 388, 0x00},
    {retire_shot_shots, 389, 0x00},  {retire_shot_shots, 390, 0x00},
    {retire_shot_shots, 391, 0x00},  {retire_shot_shots, 436, 0x03},
    {retire_shot_shots, 392, 0x00},  {retire_shot_shots, 393, 0x00},
    {retire_shot_shots, 394, 0x00},  {retire_shot_shots, 395, 0x00},
    {retire_shot_game, 85672, 0x00}, {retire_shot_game, 85673, 0x00},
    {retire_shot_game, 85674, 0x00}, {retire_shot_game, 85675, 0x00},
    {retire_shot_game, 85740, 0x01}, {retire_shot_game, 85741, 0x00},
    {retire_shot_game, 85742, 0x00}, {retire_shot_game, 85743, 0x80},
    {retire_shot_game, 85744, 0x4e}, {retire_shot_game, 85745, 0x61},
    {retire_shot_game, 85746, 0xbc}, {retire_shot_game, 85747, 0x00},
    {retire_shot_game, 85748, 0xfd}, {retire_shot_game, 85749, 0xff},
    {retire_shot_game, 85750, 0xff}, {retire_shot_game, 85751, 0xff},
    {retire_shot_game, 85752, 0x11}, {retire_shot_game, 85753, 0x00},
    {retire_shot_shots, 396, 0x00},  {retire_shot_shots, 397, 0x00},
    {retire_shot_shots, 398, 0x00},  {retire_shot_shots, 399, 0x00},
    {retire_shot_shots, 436, 0x02},  {retire_shot_game, 85672, 0x00},
    {retire_shot_game, 85673, 0x00}, {retire_shot_game, 85674, 0x00},
    {retire_shot_game, 85675, 0x00}, {retire_shot_game, 85740, 0x01},
    {retire_shot_game, 85741, 0x00}, {retire_shot_game, 85742, 0x00},
    {retire_shot_game, 85743, 0x80}, {retire_shot_game, 85744, 0x4e},
    {retire_shot_game, 85745, 0x61}, {retire_shot_game, 85746, 0xbc},
    {retire_shot_game, 85747, 0x00}, {retire_shot_game, 85748, 0xfd},
    {retire_shot_game, 85749, 0xff}, {retire_shot_game, 85750, 0xff},
    {retire_shot_game, 85751, 0xff}, {retire_shot_game, 85752, 0x11},
    {retire_shot_game, 85753, 0x00}, {retire_shot_shots, 384, 0x00},
    {retire_shot_shots, 385, 0x00},  {retire_shot_shots, 386, 0x00},
    {retire_shot_shots, 387, 0x00},
};

enum RetireShotCalled : uint8_t {
    retire_shot_calls_attachment,
    retire_shot_calls_effect,
    retire_shot_calls_free_effect
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RetireShotCall {
    RetireShotCalled called{};
    uint8_t argument_count{};
    RetireShotRef arguments[2]{};
    RetireShotRef result{};
};

inline constexpr RetireShotCall retire_shot_calls[] = {
    {retire_shot_calls_attachment, 2, {{retire_shot_objects, 4}, {-1, 1}}, {-1, 0}},
    {retire_shot_calls_effect, 1, {{retire_shot_objects, 16}}, {-1, 0}},
    {retire_shot_calls_free_effect, 1, {{retire_shot_objects, 16}}, {-1, 0}},
    {retire_shot_calls_attachment, 2, {{retire_shot_objects, 8}, {-1, 1}}, {-1, 0}},
    {retire_shot_calls_attachment, 2, {{retire_shot_objects, 12}, {-1, 1}}, {-1, 0}},
    {retire_shot_calls_attachment, 2, {{retire_shot_objects, 8}, {-1, 1}}, {-1, 0}},
    {retire_shot_calls_effect, 1, {{retire_shot_objects, 16}}, {-1, 0}},
    {retire_shot_calls_free_effect, 1, {{retire_shot_objects, 16}}, {-1, 0}},
    {retire_shot_calls_attachment, 2, {{retire_shot_objects, 12}, {-1, 1}}, {-1, 0}},
    {retire_shot_calls_attachment, 2, {{retire_shot_objects, 4}, {-1, 1}}, {-1, 0}},
    {retire_shot_calls_attachment, 2, {{retire_shot_objects, 4}, {-1, 1}}, {-1, 0}},
    {retire_shot_calls_attachment, 2, {{retire_shot_objects, 8}, {-1, 1}}, {-1, 0}},
    {retire_shot_calls_attachment, 2, {{retire_shot_objects, 12}, {-1, 1}}, {-1, 0}},
    {retire_shot_calls_effect, 1, {{retire_shot_objects, 16}}, {-1, 0}},
    {retire_shot_calls_free_effect, 1, {{retire_shot_objects, 16}}, {-1, 0}},
};
// End of reference cases rhzykknjgx.

struct Retirement {
    uint32_t next{};
    uint32_t end{};

    void check(RetireShotCalled called, oa_ref32 object, int32_t flag = 0) {
        OA_CHECK(next < end);
        if (next >= end)
            return;
        const auto& call = retire_shot_calls[next++];
        OA_CHECK(call.called == called);
        OA_CHECK(call.arguments[0].buffer == retire_shot_objects);
        OA_CHECK(call.arguments[0].offset == object);
        if (called == retire_shot_calls_attachment)
            OA_CHECK(call.arguments[1].offset == flag);
    }
};

void check_retirement(const RetireShotCase& row, bool use_focus_pointer) {
    World world;
    bind(world);
    auto& pool = world.pool;
    pool.count = 2;
    auto& game = *world.game;
    constexpr auto stride = static_cast<uint32_t>(sizeof(pool.shots[0]));
    game.focus_object = row.game_focus.buffer == retire_shot_shots
                            ? 1 + static_cast<oa_ref32>(row.game_focus.offset) / stride
                            : 0;
    auto* focus = game.focus_object == 0 ? nullptr : &pool.shots[game.focus_object - 1];
    if (use_focus_pointer)
        world.env.focus = &focus;
    game.hold_x = row.game_x;
    game.hold_y = row.game_y;
    game.hold_z = row.game_z;
    game.view_hold = std::bit_cast<int16_t>(row.game_hold);
    world.weapons[1].hold_time = row.spell_hold;
    auto& shot = pool.shots[static_cast<uint32_t>(row.subject.offset) / stride];
    shot.weapon = 1;
    shot.live_x = row.shots_x;
    shot.live_y = row.shots_y;
    shot.live_z = row.shots_z;
    shot.object_a = static_cast<oa_ref32>(row.shots_a.offset);
    shot.object_b = static_cast<oa_ref32>(row.shots_b.offset);
    shot.object_c = static_cast<oa_ref32>(row.shots_c.offset);
    shot.effect = static_cast<oa_ref32>(row.shots_effect.offset);
    shot.flags = row.shots_flags;

    auto expected_game = std::make_unique<oa::kingdoms::KingdomsGame>(game);
    auto expected = pool;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = retire_shot_changes[row.first_change + i];
        if (change.buffer == retire_shot_game)
            apply_slot_change(*expected_game, change);
        else {
            OA_CHECK(change.buffer == retire_shot_shots);
            apply_slot_change(expected.shots, change);
        }
    }

    Retirement trace{row.first_call, row.first_call + row.call_count};
    auto& calls = world.env.calls;
    calls.context = &trace;
    calls.release_attachment = [](void* context, oa_ref32 object, int32_t flag) {
        static_cast<Retirement*>(context)->check(retire_shot_calls_attachment, object, flag);
    };
    calls.destroy_effect = [](void* context, oa_ref32 effect) {
        auto& record = *static_cast<Retirement*>(context);
        record.check(retire_shot_calls_effect, effect);
        record.check(retire_shot_calls_free_effect, effect);
    };

    oa::kingdoms::sim::combat::render_release_focus_object(shot, world.env);
    OA_CHECK(trace.next == trace.end);
    OA_CHECK(pool.count == expected.count);
    OA_CHECK(std::memcmp(pool.shots, expected.shots, sizeof(pool.shots)) == 0);
    OA_CHECK(std::memcmp(&game, expected_game.get(), sizeof(game)) == 0);
    if (use_focus_pointer) {
        const auto slot = expected_game->focus_object;
        OA_CHECK(focus == (slot == 0 ? nullptr : &pool.shots[slot - 1]));
    }
}

void check_compact() {
    for (const auto& row : close_gaps_cases) {
        World world;
        bind(world);
        auto& shots = world.pool.shots;
        world.pool.count = row.count;
        shots[0].flags = row.shots_first;
        shots[1].flags = row.shots_second;
        shots[2].live_x = row.shots_source;
        shots[3].live_x = row.shots_destination;
        const auto stride = static_cast<uint32_t>(sizeof(shots[0]));
        const auto focus_offset = static_cast<uint32_t>(row.game_focus.offset);
        const auto base = row.game_focus_word - focus_offset;
        auto* focus =
            row.game_focus.buffer == close_gaps_shots ? &shots[focus_offset / stride] : nullptr;
        world.env.focus = &focus;
        world.game->focus_object = row.game_focus_word;
        const auto link_offset = static_cast<uint32_t>(row.shots_link.offset);
        auto expected = world.pool;
        if (row.shots_link.buffer == close_gaps_shots) {
            shots[2].slide_link = 1 + link_offset / stride;
            expected.shots[2].slide_link = base + link_offset;
        }
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = close_gaps_changes[row.first_change + i];
            if (change.buffer == close_gaps_game)
                apply_slot_change(*world.game, change);
            else
                apply_slot_change(expected.shots, change);
        }
        oa::kingdoms::sim::combat::sim_compact_shots(world.env);
        OA_CHECK(world.pool.count == row.count_after);
        const auto final_focus = world.game->focus_object;
        OA_CHECK(focus == (final_focus == 0 ? nullptr : &shots[(final_focus - base) / stride]));
        // A slide link names a shot by its one-based slot in the pool.
        for (auto& shot : expected.shots)
            if (shot.slide_link != 0)
                shot.slide_link = 1 + (shot.slide_link - base) / stride;
        OA_CHECK(std::memcmp(shots, expected.shots, sizeof(shots)) == 0);
    }
}

template <typename Call>
void check_slot_script(const World& world, const Call& call, const char* name) {
    OA_CHECK(world.script_count == 1);
    OA_CHECK(world.script_ref == call.arguments[0].offset);
    OA_CHECK(world.script_name == name);
    for (int i = 0; i < 7; ++i)
        OA_CHECK(world.script_args[i] == call.arguments[i + 2].offset);
}

oa_ref32 attached_weapon(AttachSlotsRef ref) {
    if (ref.buffer == attach_slots_weapon)
        return 1;
    if (ref.buffer == attach_slots_slow)
        return 2;
    return 0;
}

void check_attach() {
    for (const auto& row : attach_slots_cases) {
        World world;
        bind(world);
        auto& unit = world.units[1];
        unit.script = row.unit_script;
        unit.node_list = 0x11111111u;
        unit.weapons[0].weapon = attached_weapon(row.unit_first);
        unit.weapons[1].weapon = attached_weapon(row.unit_middle);
        unit.weapons[2].weapon = attached_weapon(row.unit_last);
        unit.weapons[0].flags = row.unit_first_flags;
        unit.weapons[1].flags = row.unit_middle_flags;
        unit.weapons[2].flags = row.unit_last_flags;
        unit.weapons[0].switch_reload = row.unit_a;
        unit.weapons[1].switch_reload = row.unit_b;
        unit.weapons[2].switch_reload = row.unit_c;
        world.defs[1].weapon_1 = attached_weapon(row.def_a);
        world.defs[1].weapon_2 = attached_weapon(row.def_b);
        world.defs[1].weapon_3 = attached_weapon(row.def_c);
        world.weapons.resize(3);
        world.env.weapons = WeaponTable{world.weapons.data(), 3};
        world.weapons[1].reload_time = row.weapon_time;
        world.weapons[2].reload_time = row.slow_time;
        auto expected = unit;
        expected.weapons[0].weapon = row.unit_old_a;
        expected.weapons[1].weapon = row.unit_old_b;
        expected.weapons[2].weapon = row.unit_old_c;
        for (uint32_t i = 0; i < row.change_count; ++i)
            apply_slot_change(expected, attach_slots_changes[row.first_change + i]);
        for (auto& slot : expected.weapons) {
            if (slot.weapon == 0)
                continue;
            OA_CHECK(slot.weapon == row.def_first || slot.weapon == row.def_second);
            slot.weapon = slot.weapon == row.def_first ? 1u : 2u;
        }
        oa::kingdoms::sim::combat::sim_init_weapon_slots(unit, world.env);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof(unit)) == 0);
        check_slot_script(world, attach_slots_calls[row.first_call], "SetMaxReloadTime");
        OA_CHECK(world.after_count == 0);
    }
}

// clang-format off
// Reference cases, generated: set qmrsvsspwg, 36 cases. Do not edit by hand.
enum SwitchSlotBuffer : int8_t { switch_slot_unit, switch_slot_definition, switch_slot_weapons };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SwitchSlotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SwitchSlotCase {
    SwitchSlotRef actor{};
    uint32_t choice{};
    uint32_t unit_script{};
    SwitchSlotRef unit_def{};
    uint32_t unit_flags{};
    uint32_t unit_dirty{};
    uint32_t unit_equipped0{};
    uint32_t unit_target0{};
    uint16_t unit_timer0{};
    uint32_t unit_equipped1{};
    uint32_t unit_target1{};
    uint16_t unit_timer1{};
    uint32_t unit_equipped2{};
    uint32_t unit_target2{};
    uint16_t unit_timer2{};
    uint32_t definition_traits{};
    SwitchSlotRef definition_ref0{};
    SwitchSlotRef definition_ref1{};
    SwitchSlotRef definition_ref2{};
    uint16_t weapons_time0{};
    uint16_t weapons_time1{};
    uint16_t weapons_time2{};
    /// Index into switch_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into switch_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SwitchSlotCase switch_slot_cases[] = {
    {{switch_slot_unit, 0}, 0u, 11u, {switch_slot_definition, 0}, 54775985u, 1080517907u, 3u, 2147483648u, 60321u, 2u, 2147483648u, 27740u, 1u, 2147483648u, 27117u, 1156298157u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 0, 0, 0, 0},
    {{switch_slot_unit, 0}, 0u, 11u, {switch_slot_definition, 0}, 1377510461u, 901284249u, 3u, 2147483648u, 17085u, 2u, 2147483648u, 24065u, 1u, 2147483648u, 22983u, 3987166751u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 0, 4, 0, 1},
    {{switch_slot_unit, 0}, 0u, 11u, {switch_slot_definition, 0}, 3076100945u, 3606998498u, 3u, 2147483648u, 18902u, 2u, 2147483648u, 16735u, 1u, 2147483648u, 32154u, 1999709713u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 4, 3, 1, 1},
    {{switch_slot_unit, 0}, 0u, 11u, {switch_slot_definition, 0}, 3736947135u, 1140160673u, 3u, 2147483648u, 20370u, 2u, 2147483648u, 47025u, 1u, 2147483648u, 61791u, 1727875005u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 7, 0, 2, 0},
    {{switch_slot_unit, 0}, 1u, 11u, {switch_slot_definition, 0}, 721364103u, 914903873u, 3u, 2147483648u, 31645u, 2u, 2147483648u, 12442u, 1u, 2147483648u, 49626u, 907352535u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 7, 3, 2, 1},
    {{switch_slot_unit, 0}, 1u, 11u, {switch_slot_definition, 0}, 1108249900u, 3421801464u, 3u, 2147483648u, 19523u, 2u, 2147483648u, 29864u, 1u, 2147483648u, 12162u, 2169319487u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 10, 0, 3, 0},
    {{switch_slot_unit, 0}, 1u, 11u, {switch_slot_definition, 0}, 3062336228u, 2239542095u, 3u, 2147483648u, 37876u, 2u, 2147483648u, 2912u, 1u, 2147483648u, 41983u, 514529624u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 10, 3, 3, 1},
    {{switch_slot_unit, 0}, 1u, 11u, {switch_slot_definition, 0}, 3338329084u, 4184514636u, 3u, 2147483648u, 40198u, 2u, 2147483648u, 41998u, 1u, 2147483648u, 6330u, 1480526117u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 13, 0, 4, 0},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 726625287u, 2265687764u, 3u, 2147483648u, 52104u, 2u, 2147483648u, 21052u, 1u, 2147483648u, 64064u, 3929876171u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 13, 3, 4, 1},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 1891893350u, 3102871987u, 3u, 2147483648u, 44491u, 2u, 2147483648u, 43437u, 1u, 2147483648u, 35669u, 436327796u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 16, 4, 5, 1},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 2351791265u, 305580751u, 3u, 2147483648u, 19554u, 2u, 2147483648u, 34965u, 1u, 2147483648u, 8868u, 256351929u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 20, 0, 6, 0},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 3943874602u, 3501801840u, 3u, 2147483648u, 61572u, 2u, 2147483648u, 17497u, 1u, 2147483648u, 58921u, 1532203931u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 0u, 65535u, 32768u, 20, 0, 6, 0},
    {{switch_slot_unit, 0}, 0u, 11u, {switch_slot_definition, 0}, 668842282u, 991077139u, 3u, 622457224u, 52951u, 2u, 2717054202u, 61128u, 1u, 1604889953u, 42730u, 7800976u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 11973u, 42077u, 3935u, 20, 0, 6, 0},
    {{switch_slot_unit, 0}, 0u, 11u, {switch_slot_definition, 0}, 1554575580u, 3974463991u, 3u, 3454822880u, 60000u, 2u, 3584741079u, 7552u, 1u, 1996737186u, 3269u, 322018907u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 62513u, 59676u, 35434u, 20, 7, 6, 2},
    {{switch_slot_unit, 0}, 0u, 11u, {switch_slot_definition, 0}, 2661948142u, 3084215730u, 3u, 1234287743u, 55205u, 2u, 849739310u, 25889u, 1u, 2215543852u, 63784u, 4275907415u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 34704u, 9769u, 31649u, 27, 8, 8, 2},
    {{switch_slot_unit, 0}, 0u, 11u, {switch_slot_definition, 0}, 4256315354u, 4124597721u, 3u, 596462719u, 6483u, 2u, 2822826137u, 54370u, 1u, 2225946319u, 514u, 2160296243u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 9584u, 49487u, 65456u, 35, 0, 10, 0},
    {{switch_slot_unit, 0}, 1u, 11u, {switch_slot_definition, 0}, 355674930u, 2841903397u, 3u, 2377859851u, 60003u, 2u, 3507752763u, 34954u, 1u, 3736174617u, 17788u, 3389725178u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 59161u, 23187u, 51319u, 35, 8, 10, 2},
    {{switch_slot_unit, 0}, 1u, 11u, {switch_slot_definition, 0}, 1690192594u, 715233424u, 3u, 2649570514u, 54698u, 2u, 3809815201u, 55120u, 1u, 3515437412u, 21239u, 724558821u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 14808u, 58030u, 61926u, 43, 0, 12, 0},
    {{switch_slot_unit, 0}, 1u, 11u, {switch_slot_definition, 0}, 3103398203u, 2029546366u, 3u, 1001575328u, 9568u, 2u, 1098139849u, 46558u, 1u, 2682209115u, 42260u, 402870001u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 42151u, 63048u, 58684u, 43, 7, 12, 2},
    {{switch_slot_unit, 0}, 1u, 11u, {switch_slot_definition, 0}, 3316001979u, 4237105764u, 3u, 1907227040u, 18798u, 2u, 1939456805u, 44659u, 1u, 3952754615u, 65331u, 857341340u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 24610u, 46276u, 30723u, 50, 0, 14, 0},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 836084998u, 1288657581u, 3u, 2213682828u, 40571u, 2u, 1037282709u, 18951u, 1u, 3158205714u, 28305u, 2762948117u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 20001u, 47067u, 55199u, 50, 8, 14, 2},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 1160378541u, 2698164189u, 3u, 1617316887u, 43646u, 2u, 2159657314u, 55137u, 1u, 1726138999u, 17389u, 1441259639u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 24637u, 57291u, 43769u, 58, 6, 16, 2},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 3106031805u, 1737407898u, 3u, 762306355u, 15001u, 2u, 1202492765u, 31022u, 1u, 131947843u, 56394u, 1027024860u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 35253u, 24723u, 3374u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 3781066365u, 311144273u, 3u, 2494033588u, 35657u, 2u, 2239668535u, 33011u, 1u, 187457407u, 2853u, 692705005u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 62229u, 43050u, 24830u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 0u, 11u, {switch_slot_definition, 0}, 371934971u, 4209407091u, 3u, 3767205578u, 58497u, 2u, 2914790873u, 2262u, 1u, 49314020u, 39344u, 3798107645u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 36055u, 53603u, 25714u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 4294967295u, 11u, {switch_slot_definition, 0}, 1511657462u, 3236104696u, 3u, 3703039702u, 12133u, 2u, 4128823349u, 64764u, 1u, 3280903365u, 19852u, 2397748649u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 40359u, 2617u, 52546u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 2798278597u, 3371166089u, 3u, 2387070422u, 50558u, 2u, 2913598123u, 11186u, 1u, 3185484139u, 13942u, 275578335u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 20415u, 52597u, 10799u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 3852209613u, 3112341983u, 3u, 925705129u, 22654u, 2u, 4139075308u, 2610u, 1u, 566025318u, 61469u, 154048496u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 21011u, 47607u, 50200u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 1u, 11u, {switch_slot_definition, 0}, 1047168761u, 1440794463u, 0u, 811438451u, 59479u, 0u, 2748724036u, 64079u, 0u, 1963016493u, 40951u, 3604312001u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 2107u, 42546u, 3328u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 1894777920u, 1098770945u, 0u, 205412159u, 19771u, 0u, 2619303057u, 62479u, 0u, 612311197u, 34530u, 3746020628u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 9662u, 37781u, 50694u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 0u, 11u, {switch_slot_definition, 0}, 2744509576u, 2013145626u, 0u, 2054835361u, 5202u, 0u, 3826287924u, 27713u, 0u, 2607633178u, 46659u, 2184944564u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 35525u, 30648u, 17378u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 4294967295u, 11u, {switch_slot_definition, 0}, 3544319481u, 2134496321u, 3u, 1256004884u, 1028u, 2u, 3508192073u, 11221u, 1u, 1707784353u, 58535u, 3205314680u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 9188u, 27852u, 59853u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 255u, 11u, {switch_slot_definition, 0}, 877930037u, 102566133u, 3u, 3378703569u, 7967u, 2u, 1938635748u, 20617u, 1u, 443915859u, 47522u, 184234441u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 16932u, 48976u, 61275u, 64, 0, 18, 0},
    {{switch_slot_unit, 0}, 2u, 11u, {switch_slot_definition, 0}, 1582223032u, 445428309u, 3u, 1860260513u, 14272u, 2u, 2709060806u, 32675u, 1u, 4182249920u, 60705u, 3973130134u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 31767u, 51091u, 2270u, 64, 7, 18, 2},
    {{switch_slot_unit, 0}, 3u, 11u, {switch_slot_definition, 0}, 2462863150u, 2825427941u, 3u, 2136506887u, 31944u, 2u, 2566955888u, 38059u, 1u, 2370370770u, 24255u, 2899647569u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 62644u, 29343u, 27213u, 71, 0, 20, 0},
    {{switch_slot_unit, 0}, 1u, 11u, {switch_slot_definition, 0}, 3635577805u, 2737511555u, 3u, 119669455u, 32388u, 2u, 3758879762u, 37705u, 1u, 3177092877u, 14646u, 3241802725u, {switch_slot_weapons, 0}, {switch_slot_weapons, 256}, {switch_slot_weapons, 512}, 20105u, 18480u, 29281u, 71, 0, 20, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SwitchSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SwitchSlotChange switch_slot_changes[] = {
    {switch_slot_unit, 32, 0x00},
    {switch_slot_unit, 33, 0x00},
    {switch_slot_unit, 208, 0xd9},
    {switch_slot_unit, 307, 0x12},
    {switch_slot_unit, 32, 0x00},
    {switch_slot_unit, 33, 0x00},
    {switch_slot_unit, 307, 0x37},
    {switch_slot_unit, 60, 0xff},
    {switch_slot_unit, 61, 0xff},
    {switch_slot_unit, 307, 0x6a},
    {switch_slot_unit, 60, 0xff},
    {switch_slot_unit, 61, 0xff},
    {switch_slot_unit, 307, 0x76},
    {switch_slot_unit, 88, 0x00},
    {switch_slot_unit, 89, 0x80},
    {switch_slot_unit, 307, 0xab},
    {switch_slot_unit, 88, 0x00},
    {switch_slot_unit, 89, 0x80},
    {switch_slot_unit, 208, 0xf3},
    {switch_slot_unit, 307, 0xb0},
    {switch_slot_unit, 32, 0x31},
    {switch_slot_unit, 33, 0xf4},
    {switch_slot_unit, 44, 0x00},
    {switch_slot_unit, 45, 0x00},
    {switch_slot_unit, 46, 0x00},
    {switch_slot_unit, 47, 0x80},
    {switch_slot_unit, 307, 0x1c},
    {switch_slot_unit, 32, 0x90},
    {switch_slot_unit, 33, 0x87},
    {switch_slot_unit, 72, 0x00},
    {switch_slot_unit, 73, 0x00},
    {switch_slot_unit, 74, 0x00},
    {switch_slot_unit, 75, 0x80},
    {switch_slot_unit, 208, 0xf2},
    {switch_slot_unit, 307, 0x1e},
    {switch_slot_unit, 16, 0x00},
    {switch_slot_unit, 17, 0x00},
    {switch_slot_unit, 18, 0x00},
    {switch_slot_unit, 19, 0x80},
    {switch_slot_unit, 60, 0x93},
    {switch_slot_unit, 61, 0x5a},
    {switch_slot_unit, 208, 0x65},
    {switch_slot_unit, 307, 0x55},
    {switch_slot_unit, 60, 0x48},
    {switch_slot_unit, 61, 0xf6},
    {switch_slot_unit, 72, 0x00},
    {switch_slot_unit, 73, 0x00},
    {switch_slot_unit, 74, 0x00},
    {switch_slot_unit, 75, 0x80},
    {switch_slot_unit, 307, 0x78},
    {switch_slot_unit, 16, 0x00},
    {switch_slot_unit, 17, 0x00},
    {switch_slot_unit, 18, 0x00},
    {switch_slot_unit, 19, 0x80},
    {switch_slot_unit, 88, 0x9f},
    {switch_slot_unit, 89, 0xd7},
    {switch_slot_unit, 208, 0xed},
    {switch_slot_unit, 307, 0xb1},
    {switch_slot_unit, 44, 0x00},
    {switch_slot_unit, 45, 0x00},
    {switch_slot_unit, 46, 0x00},
    {switch_slot_unit, 88, 0xf9},
    {switch_slot_unit, 89, 0xaa},
    {switch_slot_unit, 307, 0x85},
    {switch_slot_unit, 44, 0x00},
    {switch_slot_unit, 45, 0x00},
    {switch_slot_unit, 46, 0x00},
    {switch_slot_unit, 47, 0x80},
    {switch_slot_unit, 88, 0xde},
    {switch_slot_unit, 89, 0x08},
    {switch_slot_unit, 307, 0x9e},
};
enum SwitchSlotCalled : uint8_t { switch_slot_calls_script };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SwitchSlotCall {
    SwitchSlotCalled called{};
    uint8_t argument_count{};
    SwitchSlotRef arguments[9]{};
    SwitchSlotRef result{};
};
inline constexpr SwitchSlotCall switch_slot_calls[] = {
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {switch_slot_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases qmrsvsspwg.
// clang-format on

void check_switch() {
    for (const auto& row : switch_slot_cases) {
        World world;
        bind(world);
        auto& unit = world.units[1];
        unit.flags = row.unit_flags;
        unit.dirty_bits = row.unit_dirty;
        unit.script = row.unit_script;
        auto& def = world.defs[1];
        def.trait_flags = row.definition_traits;
        def.weapon_1 = 1;
        def.weapon_2 = 2;
        def.weapon_3 = 3;
        world.weapons.resize(4);
        world.env.weapons = {world.weapons.data(), 4};
        world.weapons[1].switch_reload_time = row.weapons_time0;
        world.weapons[2].switch_reload_time = row.weapons_time1;
        world.weapons[3].switch_reload_time = row.weapons_time2;
        const auto equip = [&](int index, oa_ref32 ref, uint32_t target, uint16_t timer) {
            auto& slot = unit.weapons[index];
            slot.weapon = ref;
            std::memcpy(slot.block_after_weapon, &target, sizeof target);
            slot.switch_reload = timer;
        };
        equip(0, row.unit_equipped0, row.unit_target0, row.unit_timer0);
        equip(1, row.unit_equipped1, row.unit_target1, row.unit_timer1);
        equip(2, row.unit_equipped2, row.unit_target2, row.unit_timer2);
        auto expected = unit;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = switch_slot_changes[row.first_change + i];
            OA_CHECK(change.buffer == switch_slot_unit);
            apply_slot_change(expected, change);
        }

        struct Calls {
            const SwitchSlotCase& row;
            uint32_t count{};
        } calls{row};

        world.env.calls.context = &calls;
        world.env.calls.run_script = [](void* context,
                                        oa_ref32 script,
                                        const char* name,
                                        int32_t callback,
                                        int32_t immediate,
                                        int32_t count,
                                        int32_t a,
                                        int32_t b,
                                        int32_t c,
                                        int32_t d) {
            auto& trace = *static_cast<Calls*>(context);
            OA_CHECK(trace.count < trace.row.call_count);
            if (trace.count >= trace.row.call_count)
                return;
            const auto& call = switch_slot_calls[trace.row.first_call + trace.count++];
            OA_CHECK(script == call.arguments[0].offset);
            const char* event =
                trace.count == trace.row.call_count ? "SwitchWeapon" : "TargetCleared";
            OA_CHECK(std::strcmp(name, event) == 0);
            const int32_t args[] = {callback, immediate, count, a, b, c, d};
            for (int i = 0; i < 7; ++i)
                OA_CHECK(args[i] == call.arguments[i + 2].offset);
        };
        sim_switch_weapon(unit, row.choice, world.env);
        OA_CHECK(calls.count == row.call_count);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

void check_fire() {
    for (const auto& row : fire_slot_cases) {
        World world;
        bind(world);
        auto& unit = world.units[1];
        unit.flags = row.unit_flags;
        unit.script = row.unit_script;
        unit.dirty_bits = row.unit_dirty;
        world.defs[1].trait_flags = row.def_traits;
        world.weapons[1].reload_time = row.weapon_time;
        world.weapons[1].flags = row.weapon_flags;
        oa::kingdoms::KingdomsWeaponSlot slot{};
        slot.weapon = 1;
        slot.flags = row.slot_flags;
        slot.switch_reload = row.slot_reload;
        world.random_state = row.thread_seed;
        auto expected_unit = unit;
        auto expected_slot = slot;
        auto expected_seed = row.thread_seed;
        constexpr uint32_t seed_offset = 20;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = fire_slot_changes[row.first_change + i];
            if (change.buffer == fire_slot_unit)
                apply_slot_change(expected_unit, change);
            else if (change.buffer == fire_slot_slot)
                apply_slot_change(expected_slot, change);
            else
                apply_slot_change(expected_seed, change, seed_offset);
        }
        oa::kingdoms::sim::combat::sim_start_fire_weapon(unit, slot, world.env);
        OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof(unit)) == 0);
        OA_CHECK(std::memcmp(&slot, &expected_slot, sizeof(slot)) == 0);
        OA_CHECK(world.random_state == expected_seed);
        OA_CHECK(world.seed_at_script == expected_seed);
        check_slot_script(world, fire_slot_calls[row.first_call + 1], "FireWeapon");
        const auto& after = fire_slot_calls[row.first_call + 2];
        OA_CHECK(world.after_count == 1);
        OA_CHECK(world.after_unit == &unit);
        OA_CHECK(world.after_slot == after.arguments[1].offset);
    }
}

void check_spawn() {
    for (const auto& row : spawn_slot_cases) {
        World world;
        bind(world);
        auto& unit = world.units[0];
        unit.seat_byte = row.units_seat;
        auto& slot = unit.weapons[2];
        slot.weapon = 1;
        slot.flags = row.units_flags;
        slot.aim_a = row.units_aim_a;
        slot.aim_b = row.units_aim_b;
        world.units[1].flags = row.units_target_flags;
        world.weapons[1].burst = row.weapon_burst;
        world.game->sim_tick = row.game_tick;
        auto& first = world.pool.shots[0];
        first.flags = row.shot_flags;
        ProjectileNotice notice{};
        notice.x = row.notice_x;
        notice.y = row.notice_y;
        notice.z = row.notice_z;
        notice.aim_a = row.notice_a;
        notice.aim_b = row.notice_b;
        notice.target = row.notice_target;
        notice.weapon_index = row.notice_index;
        const auto& claim = spawn_slot_calls[row.first_call];
        const bool full = claim.result.buffer != spawn_slot_shot;
        world.pool.count = full ? 300 : 0;
        auto expected_unit = unit;
        auto expected_shot = first;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = spawn_slot_changes[row.first_change + i];
            if (change.buffer == spawn_slot_units)
                apply_slot_change(expected_unit, change);
            else
                apply_slot_change(expected_shot, change);
        }
        if (!full) {
            OA_CHECK(expected_shot.weapon == row.units_weapon_word);
            expected_shot.weapon = 1;
            OA_CHECK(expected_shot.owner == row.game_base);
            expected_shot.owner = 1;
            if (expected_shot.target != 0) {
                OA_CHECK(expected_shot.target == row.game_base + sizeof(unit));
                expected_shot.target = 2;
            }
        }
        const auto* shot = oa::kingdoms::sim::combat::sim_spawn_shot(9, unit, notice, world.env);
        OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof(unit)) == 0);
        OA_CHECK(std::memcmp(&first, &expected_shot, sizeof(first)) == 0);
        OA_CHECK(world.pool.count == (full ? 300 : 1));
        OA_CHECK(world.spawn_count == static_cast<int>(row.call_count) - 1);
        OA_CHECK(shot == (full ? nullptr : &first));
        if (!full) {
            const auto& place = spawn_slot_calls[row.first_call + 1];
            OA_CHECK(world.spawn_behavior == 9);
            OA_CHECK(world.spawned_shot == &first);
            OA_CHECK(world.spawned_unit == &unit);
            OA_CHECK(world.spawned_slot == &slot);
            OA_CHECK(
                place.arguments[3].offset ==
                static_cast<int64_t>(
                    offsetof(oa::kingdoms::KingdomsUnit, weapons) + 2 * sizeof(slot)
                )
            );
        }
    }
}

void check_projectile() {
    for (const auto& row : notice_slot_cases) {
        World world;
        bind(world);
        world.units[0].flags = row.units_base_flags;
        world.units[0].def = 1;
        world.units[1].flags = row.units_other_flags;
        for (auto& unit : world.units)
            unit.weapons[1].weapon = 1;
        world.defs[1].weapon_2 = row.def_second.buffer == notice_slot_weapon ? 1u : 0u;
        world.weapons[1].behavior = row.weapon_behavior;
        ProjectileNotice notice{};
        notice.shooter = row.notice_shooter;
        notice.weapon_index = row.notice_index;
        oa::kingdoms::sim::combat::net_handle_projectile(row.unused, notice, world.env);
        OA_CHECK(world.spawn_count == static_cast<int>(row.call_count));
        OA_CHECK(world.pool.count == static_cast<int32_t>(row.call_count));
        if (row.call_count != 0) {
            const auto& call = notice_slot_calls[row.first_call];
            const auto index =
                static_cast<std::size_t>(call.arguments[1].offset) / sizeof(world.units[0]);
            OA_CHECK(world.spawn_behavior == call.arguments[0].offset);
            OA_CHECK(world.spawned_unit == &world.units[index]);
            OA_CHECK(world.spawned_slot == &world.units[index].weapons[1]);
            OA_CHECK(world.spawned_shot == &world.pool.shots[0]);
        }
    }
}

void check_spread() {
    World world;
    bind(world);
    SpreadSource source{};
    source.piece = 42;
    world.draw_state = 1;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 0, world.env);
    OA_CHECK(world.burst_count == 1);
    OA_CHECK(world.burst.source == 42u && world.burst.subject == 7u);
    OA_CHECK(world.burst.along == 53248);
    OA_CHECK(world.burst.across == 147456);
    OA_CHECK(world.burst.vertical == -53248);
    OA_CHECK(world.burst.reach == 900);
    OA_CHECK(world.burst.primary == 0 && world.burst.marks == 0u);
    OA_CHECK(world.spread_calls == 0);
    world.burst_count = 0;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 1u, world.env);
    OA_CHECK(world.burst.primary == 1 && world.burst.marks == 4u);
    world.burst_count = 0;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 3u, world.env);
    OA_CHECK(world.burst.marks == 36u && world.burst.primary == 1);
    world.burst_count = 0;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 0x5fu, world.env);
    OA_CHECK(world.burst.marks == 111u);
    const uint32_t alone[][2] = {{2u, 0x10u}, {4u, 8u}, {8u, 2u}, {0x10u, 1u}, {0x40u, 0x40u}};
    for (const auto& row : alone) {
        world.burst_count = 0;
        oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, row[0], world.env);
        OA_CHECK(world.burst.marks == row[1]);
        OA_CHECK(world.burst.primary == 0);
    }
    world.burst_count = 0;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 0x20u, world.env);
    OA_CHECK(world.burst_count == 0);
    const int32_t pictures[][3] = {
        {0x100, 0, 0},
        {0x200, 1, 1},
        {0x400, 2, 2},
        {0x800, 3, 2},
        {0x1000, 4, -1},
        {0x2000, 5, -1},
        {0x4000, 6, -1},
        {0x8000, 7, -1},
        {0x10000, 8, -1},
    };
    world.env.spread_extra = 1;
    int32_t elsewhere[3] = {4, 5, 6};
    world.spread_return = elsewhere;
    for (const auto& row : pictures) {
        world.emits.clear();
        world.spread_calls = 0;
        oa::kingdoms::sim::combat::cob_emit_piece_burst(
            source, 7, static_cast<uint32_t>(row[0]), world.env
        );
        OA_CHECK(world.spread_calls == 1);
        OA_CHECK(world.emits.size() == 1u);
        OA_CHECK(world.emits[0].kind == row[1] && world.emits[0].extra == row[2]);
        OA_CHECK(world.emits[0].x == 4 && world.emits[0].y == 5 && world.emits[0].z == 6);
    }
    world.env.spread_extra = 0;
    world.emits.clear();
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 0x1000u, world.env);
    OA_CHECK(world.emits.empty());
    world.spread_calls = 0;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 1u, world.env);
    OA_CHECK(world.spread_calls == 0);
}

void check_scatter_owner() {
    World world;
    bind(world);
    world.env.damage_scatter = 1;
    world.damage_value = 100;
    world.weapons[1].flags = 3;
    oa::kingdoms::KingdomsShot shot{};
    shot.weapon = 1;
    shot.live_x = 1;
    shot.live_z = 0;
    world.units[1].armor_work = 1.f;
    world.random_state = 1;
    int32_t damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 85);
    OA_CHECK(world.hit_count == 1);
    OA_CHECK(world.hit_owner_null);
    OA_CHECK(world.hit_damage == 85 && world.hit_kind == 3 && world.hit_heading == 16384);
    world.units[1].heading = 100;
    world.random_state = 1;
    world.hit_count = 0;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 85);
    OA_CHECK(world.hit_heading == 16284);
    world.damage_scale.halved = 1;
    world.random_state = 1;
    world.units[1].heading = 0;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 42);
    world.damage_value = 40;
    world.random_state = 1;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 17);
    world.damage_value = 100;
    world.damage_scale.halved = 0;
    world.damage_scale.doubled = 1;
    world.random_state = 1;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 170);
    world.damage_scale.doubled = 0;
    world.units[1].armor_work = 2.f;
    world.random_state = 1;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 43);
    world.units[1].armor_work = 0.f;
    shot.owner = 2;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.units[1].attack_work = 2.f;
    world.random_state = 1;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 170);
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE | (1u << 12);
    world.random_state = 1;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 85);
    world.env.damage_scatter = 0;
    world.hit_count = 0;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(
            shot, world.units[1], 1.f, world.env
        ) == 0
    );
    OA_CHECK(world.hit_count == 0);
}

void prepare_shot(World& world, oa::kingdoms::KingdomsShot& shot) {
    shot.weapon = 1;
    shot.owner = 2;
    shot.owner_byte = 1;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.weapons[1].velocity_divisor = 1;
    world.weapons[1].weapon_art = 3;
    world.weapons[1].shadow = 0;
    world.game->sim_tick = 5;
    shot.ready_tick = 0;
    shot.next_tick = 100;
    shot.step_component_a = 10;
    shot.live_x = 0;
    world.off_map = true;
}

void check_steps_and_handlers() {
    World world;
    bind(world);
    oa::kingdoms::KingdomsShot shot{};
    prepare_shot(world, shot);
    shot.ready_tick = 9;
    world.units[1].flags = 0;
    oa::kingdoms::sim::combat::sim_step_convert_shot(shot, world.env);
    OA_CHECK(world.release_count == 1);
    OA_CHECK(world.plot_calls == 0);
    world.release_count = 0;
    oa::kingdoms::sim::combat::sim_step_kind14_shot(shot, world.env);
    OA_CHECK(world.release_count == 1);
    world.release_count = 0;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE | (1u << 12);
    shot.ready_tick = 0;
    oa::kingdoms::sim::combat::sim_step_convert_shot(shot, world.env);
    OA_CHECK(world.release_count == 1);
    OA_CHECK(world.plot_calls == 1);
    OA_CHECK(shot.live_x == 10);
    world.release_count = 0;
    world.plot_calls = 0;
    shot.live_x = 0;
    oa::kingdoms::sim::combat::sim_step_kind14_shot(shot, world.env);
    OA_CHECK(world.release_count == 0);
    OA_CHECK(world.plot_calls == 1);
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    shot.ready_tick = 5;
    world.game->sim_tick = 5;
    world.weapons[1].shadow = 4;
    world.start_count = 0;
    world.plot_calls = 0;
    oa::kingdoms::sim::combat::sim_step_kind15_shot(shot, world.env);
    OA_CHECK(world.start_count == 2);
    OA_CHECK(world.plot_calls == 0);
    world.weapons[1].velocity_divisor = 5;
    world.shrink_steps = true;
    world.off_map = true;
    world.plot = {};
    shot.ready_tick = 0;
    world.game->sim_tick = 8;
    world.plot_calls = 0;
    shot.live_x = 0;
    oa::kingdoms::sim::combat::sim_step_convert_shot(shot, world.env);
    OA_CHECK(world.plot_calls == 1);
}

// Reference cases, generated: set ygjrvxgjzx, 43 cases. Do not edit by hand.
enum ImpactBuffer : int8_t {
    impact_shot,
    impact_other,
    impact_weapon,
    impact_behavior,
    impact_methods,
    impact_game,
    impact_units,
    impact_def,
    impact_plots,
    impact_features,
    impact_mission
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ImpactRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ImpactCase {
    const char* name{};
    ImpactRef projectile{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_step{};
    ImpactRef shot_link{};
    uint8_t shot_owner{};
    uint32_t weapon_flags{};
    uint32_t game_last_value{};
    int32_t game_count{};
    uint8_t game_sea{};
    uint32_t units_flags{};
    uint16_t plots_anchor{};
    uint16_t plots_ground{};
    uint16_t plots_air{};
    uint8_t plots_low{};
    uint16_t plots_feature{};
    uint32_t mission_water{};
    ImpactRef match{};
    int32_t result{};
    /// Index into impact_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into impact_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ImpactCase impact_cases[] = {
    {"ground 0 0",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     1u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     0,
     2,
     0,
     3},
    {"ground 0 1",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     1u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     2,
     2,
     5,
     3,
     3},
    {"ground 1 0",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     1u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     2,
     7,
     5,
     6,
     2},
    {"ground 1 1",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     1u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     2,
     12,
     5,
     8,
     2},
    {"ground 256 0",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     1u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     17,
     2,
     10,
     3},
    {"ground 256 5",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     1u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     2,
     19,
     5,
     13,
     3},
    {"anchor 3 count 2 height 5",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     3u,
     0u,
     0u,
     0u,
     65534u,
     0u,
     {impact_game, 0},
     2,
     24,
     2,
     16,
     1},
    {"anchor 3 count 4 height 5",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     4,
     0u,
     16777216u,
     3u,
     0u,
     0u,
     0u,
     65534u,
     0u,
     {impact_game, 0},
     2,
     26,
     2,
     17,
     1},
    {"anchor 3 count 2 height 11",
     {impact_shot, 0},
     0,
     720896,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     3u,
     0u,
     0u,
     0u,
     65534u,
     0u,
     {impact_game, 0},
     0,
     28,
     2,
     18,
     1},
    {"anchor 1 count 2 height 5",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     1u,
     0u,
     0u,
     0u,
     65534u,
     0u,
     {impact_game, 0},
     2,
     30,
     2,
     19,
     1},
    {"anchor 65530 count 2 height 5",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65530u,
     0u,
     0u,
     0u,
     65534u,
     0u,
     {impact_game, 0},
     0,
     32,
     2,
     20,
     1},
    {"anchor 65535 count 2 height 5",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     65534u,
     0u,
     {impact_game, 0},
     0,
     34,
     2,
     21,
     1},
    {"direct count 2",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     2u,
     0u,
     {impact_game, 0},
     0,
     36,
     2,
     22,
     1},
    {"direct count -1",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     -1,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     2u,
     0u,
     {impact_game, 0},
     0,
     38,
     2,
     23,
     1},
    {"direct count 65536",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     65536,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     2u,
     0u,
     {impact_game, 0},
     2,
     40,
     2,
     24,
     1},
    {"direct count 3",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     3,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     2u,
     0u,
     {impact_game, 0},
     2,
     42,
     2,
     25,
     1},
    {"feature top",
     {impact_shot, 0},
     0,
     917504,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     4u,
     1u,
     0u,
     {impact_game, 0},
     2,
     44,
     2,
     26,
     1},
    {"above feature",
     {impact_shot, 0},
     0,
     983040,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     4u,
     1u,
     0u,
     {impact_game, 0},
     0,
     46,
     2,
     27,
     1},
    {"ground then feature",
     {impact_shot, 0},
     0,
     917504,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     1u,
     0u,
     4u,
     1u,
     0u,
     {impact_game, 0},
     2,
     48,
     2,
     28,
     3},
    {"ground then air",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     1u,
     1u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     2,
     50,
     5,
     31,
     3},
    {"allied ground",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     2u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     1u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     55,
     2,
     34,
     1},
    {"dead ground",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     0u,
     65535u,
     1u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     57,
     2,
     35,
     1},
    {"allied air",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     2u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     1u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     59,
     2,
     36,
     1},
    {"dead air", {impact_shot, 0},
     0,          327680,
     0,          -11,
     {-1, 0},    1u,
     0u,         939636280u,
     2,          0u,
     0u,         65535u,
     0u,         1u,
     0u,         65535u,
     0u,         {impact_game, 0},
     0,          61,
     2,          37,
     1},
    {"air below",
     {impact_shot, 0},
     0,
     327679,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     1u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     63,
     2,
     38,
     1},
    {"air bottom",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     1u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     2,
     65,
     5,
     39,
     1},
    {"air top", {impact_shot, 0},
     0,         458752,
     0,         -11,
     {-1, 0},   1u,
     0u,        939636280u,
     2,         0u,
     16777216u, 65535u,
     0u,        1u,
     0u,        65535u,
     0u,        {impact_game, 0},
     2,         70,
     5,         40,
     1},
    {"air above",
     {impact_shot, 0},
     0,
     458753,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     1u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     75,
     2,
     41,
     1},
    {"units only",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     2048u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     6u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     77,
     2,
     42,
     1},
    {"surface", {impact_shot, 0},
     0,         327680,
     0,         -11,
     {-1, 0},   1u,
     0u,        939636280u,
     2,         0u,
     16777216u, 65535u,
     0u,        0u,
     5u,        65535u,
     0u,        {impact_game, 0},
     2,         79,
     2,         43,
     1},
    {"bounce",  {impact_shot, 0},
     0,         327680,
     0,         -11,
     {-1, 0},   1u,
     4096u,     939636280u,
     2,         0u,
     16777216u, 65535u,
     0u,        0u,
     5u,        65535u,
     0u,        {impact_game, 0},
     0,         81,
     6,         44,
     1},
    {"whole bounce",
     {impact_shot, 0},
     0,
     327680,
     0,
     -8,
     {-1, 0},
     1u,
     4096u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     5u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     87,
     6,
     45,
     1},
    {"rising bounce",
     {impact_shot, 0},
     0,
     327680,
     0,
     11,
     {-1, 0},
     1u,
     4096u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     5u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     93,
     6,
     46,
     1},
    {"sea surface",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     5u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     99,
     2,
     47,
     1},
    {"below sea",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     6u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     2,
     101,
     2,
     48,
     1},
    {"below sea mission",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     2,
     6u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     65535u,
     1u,
     {impact_game, 0},
     0,
     103,
     2,
     49,
     1},
    {"below sea water",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     8192u,
     939636280u,
     2,
     6u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     105,
     2,
     50,
     1},
    {"off map", {impact_shot, 0},
     0,         327680,
     0,         -11,
     {-1, 0},   1u,
     0u,        939636280u,
     2,         0u,
     16777216u, 65535u,
     0u,        0u,
     0u,        65535u,
     0u,        {impact_game, 0},
     1,         107,
     0,         51,
     1},
    {"linked near",
     {impact_shot, 0},
     0,
     327680,
     131072,
     -11,
     {impact_other, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     2,
     107,
     1,
     52,
     1},
    {"linked boundary",
     {impact_shot, 0},
     0,
     327680,
     196608,
     -11,
     {impact_other, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     108,
     2,
     53,
     1},
    {"linked horizontal boundary",
     {impact_shot, 0},
     196608,
     327680,
     0,
     -11,
     {impact_other, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     110,
     2,
     54,
     1},
    {"linked vertical boundary",
     {impact_shot, 0},
     0,
     524288,
     0,
     -11,
     {impact_other, 0},
     1u,
     0u,
     939636280u,
     2,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     65535u,
     0u,
     {impact_game, 0},
     0,
     112,
     2,
     55,
     1},
    {"first reserved word with count 65536",
     {impact_shot, 0},
     0,
     327680,
     0,
     -11,
     {-1, 0},
     1u,
     0u,
     939636280u,
     65536,
     0u,
     16777216u,
     65535u,
     0u,
     0u,
     0u,
     65530u,
     0u,
     {impact_game, 0},
     0,
     114,
     2,
     56,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ImpactChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ImpactChange impact_changes[] = {
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x38},
    {impact_shot, 129, 0xb6}, {impact_shot, 130, 0x01}, {impact_shot, 131, 0x38},
    {impact_shot, 140, 0x05}, {impact_shot, 128, 0x38}, {impact_shot, 129, 0xb6},
    {impact_shot, 130, 0x01}, {impact_shot, 131, 0x38}, {impact_shot, 140, 0x05},
    {impact_shot, 128, 0x38}, {impact_shot, 129, 0xb6}, {impact_shot, 130, 0x01},
    {impact_shot, 131, 0x38}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00},
    {impact_shot, 140, 0x05}, {impact_shot, 128, 0x38}, {impact_shot, 129, 0xb6},
    {impact_shot, 130, 0x01}, {impact_shot, 131, 0x38}, {impact_shot, 140, 0x05},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00},
    {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00},
    {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00},
    {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00},
    {impact_shot, 140, 0x07}, {impact_shot, 128, 0x00}, {impact_shot, 140, 0x07},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x07}, {impact_shot, 128, 0x38},
    {impact_shot, 129, 0xb6}, {impact_shot, 130, 0x01}, {impact_shot, 131, 0x38},
    {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00},
    {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x38},
    {impact_shot, 129, 0xb6}, {impact_shot, 130, 0x01}, {impact_shot, 131, 0x38},
    {impact_shot, 140, 0x05}, {impact_shot, 128, 0x38}, {impact_shot, 129, 0xb6},
    {impact_shot, 130, 0x01}, {impact_shot, 131, 0x38}, {impact_shot, 140, 0x05},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00},
    {impact_shot, 140, 0x08}, {impact_shot, 128, 0x00}, {impact_shot, 140, 0x08},
    {impact_shot, 32, 0x02},  {impact_shot, 33, 0x00},  {impact_shot, 34, 0x00},
    {impact_shot, 35, 0x00},  {impact_shot, 128, 0x00}, {impact_shot, 140, 0x08},
    {impact_shot, 32, 0x02},  {impact_shot, 33, 0x00},  {impact_shot, 34, 0x00},
    {impact_shot, 35, 0x00},  {impact_shot, 128, 0x00}, {impact_shot, 140, 0x08},
    {impact_shot, 32, 0xfe},  {impact_shot, 33, 0xff},  {impact_shot, 34, 0xff},
    {impact_shot, 35, 0xff},  {impact_shot, 128, 0x00}, {impact_shot, 140, 0x08},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00},
    {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00},
    {impact_shot, 140, 0x05}, {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05},
    {impact_shot, 128, 0x00}, {impact_shot, 140, 0x05},
};

enum ImpactCalled : uint8_t { impact_calls_plot, impact_calls_hits, impact_calls_inside };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ImpactCall {
    ImpactCalled called{};
    uint8_t argument_count{};
    ImpactRef arguments[2]{};
    ImpactRef result{};
};

inline constexpr ImpactCall impact_calls[] = {
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_hits, 1, {{impact_behavior, 0}}, {-1, 0}},
    {impact_calls_inside, 2, {{impact_units, 312}, {impact_shot, 4}}, {-1, 0}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_hits, 1, {{impact_behavior, 0}}, {-1, 0}},
    {impact_calls_inside, 2, {{impact_units, 312}, {impact_shot, 4}}, {-1, 1}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_hits, 1, {{impact_behavior, 0}}, {-1, 1}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_hits, 1, {{impact_behavior, 0}}, {-1, 1}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_hits, 1, {{impact_behavior, 0}}, {-1, 256}},
    {impact_calls_inside, 2, {{impact_units, 312}, {impact_shot, 4}}, {-1, 0}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_hits, 1, {{impact_behavior, 0}}, {-1, 256}},
    {impact_calls_inside, 2, {{impact_units, 312}, {impact_shot, 4}}, {-1, 5}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_hits, 1, {{impact_behavior, 0}}, {-1, 0}},
    {impact_calls_inside, 2, {{impact_units, 312}, {impact_shot, 4}}, {-1, 0}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_hits, 1, {{impact_behavior, 0}}, {-1, 0}},
    {impact_calls_inside, 2, {{impact_units, 312}, {impact_shot, 4}}, {-1, 0}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {-1, 0}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
    {impact_calls_plot, 1, {{impact_shot, 4}}, {impact_plots, 14}},
};
// End of reference cases ygjrvxgjzx.

struct ImpactTrace {
    const ImpactCase& sample;
    const oa::kingdoms::KingdomsUnit& target;
    MapPlot plots[2]{};
    uint32_t count = 0;

    ImpactCall next(ImpactCalled called, uint8_t arguments) {
        OA_CHECK(count < sample.call_count);
        if (count >= sample.call_count)
            return {};
        const ImpactCall call = impact_calls[sample.first_call + count++];
        OA_CHECK(call.called == called && call.argument_count == arguments);
        return call;
    }

    void check_live(ImpactRef argument, const int32_t* live) const {
        OA_CHECK(argument.buffer == impact_shot && argument.offset == 4);
        const int32_t point[] = {sample.shot_x, sample.shot_y, sample.shot_z};
        OA_CHECK(live != nullptr && std::memcmp(live, point, sizeof(point)) == 0);
    }

    static const MapPlot* plot_at(void* context, const int32_t* live) {
        auto& trace = *static_cast<ImpactTrace*>(context);
        const ImpactCall call = trace.next(impact_calls_plot, 1);
        trace.check_live(call.arguments[0], live);
        if (call.result.buffer == -1)
            return nullptr;
        OA_CHECK(call.result.buffer == impact_plots && call.result.offset == 14);
        return &trace.plots[1];
    }

    static int32_t hits_unit(void* context, oa_ref32 behavior) {
        auto& trace = *static_cast<ImpactTrace*>(context);
        const ImpactCall call = trace.next(impact_calls_hits, 1);
        OA_CHECK(call.arguments[0].buffer == impact_behavior && call.arguments[0].offset == 0);
        OA_CHECK(behavior == 37u);
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t
    inside(void* context, const oa::kingdoms::KingdomsUnit& unit, const int32_t* live) {
        auto& trace = *static_cast<ImpactTrace*>(context);
        const ImpactCall call = trace.next(impact_calls_inside, 2);
        OA_CHECK(call.arguments[0].buffer == impact_units && call.arguments[0].offset == 312);
        OA_CHECK(&unit == &trace.target);
        trace.check_live(call.arguments[1], live);
        return static_cast<int32_t>(call.result.offset);
    }
};

void check_shot_impact() {
    World world;
    bind(world);
    // With a full table the first reserved word would hit a tall feature
    // if the probe mistakenly treated it as a direct index.
    world.features.resize(65536);
    world.env.features = world.features.data();
    world.features[1].height = 10;
    world.features[2].height = 10;
    world.features[3].height = 10;
    world.features[0xfffa].height = world.features[2].height;
    world.game->map_tiles_x = 2;
    world.game->map_tiles_y = 1;
    world.units[1].pos_y = 4 << 16;
    world.units[1].seat_byte = 2;
    world.units[1].def = 1;
    world.defs[1].extent_min_y = 1 << 16;
    world.defs[1].extent_or_model = 3 << 16;
    world.weapons[1].behavior = 37;
    world.weapons[1].area_of_effect = 3;
    world.pool.count = 1;
    world.pool.shots[0].live_y = 5 << 16;
    world.env.calls.plot_at = ImpactTrace::plot_at;
    world.env.calls.hits_unit = ImpactTrace::hits_unit;
    world.env.calls.point_inside_unit = ImpactTrace::inside;
    for (const ImpactCase& sample : impact_cases) {
        const int before = oa::test::failed_checks();
        ImpactTrace trace{sample, world.units[1]};
        world.env.calls.context = &trace;
        trace.plots[0].feature = sample.plots_anchor;
        MapPlot& plot = trace.plots[1];
        plot.back_x = 1;
        plot.high_height = 11;
        plot.low_height = sample.plots_low;
        plot.ground_unit = sample.plots_ground;
        plot.air_unit = sample.plots_air;
        plot.feature = sample.plots_feature;
        world.env.mission_water = sample.mission_water;
        world.game->feature_def_count = sample.game_count;
        world.game->sea_level = sample.game_sea;
        world.units[1].flags = sample.units_flags;
        world.weapons[1].flags = sample.weapon_flags;
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.owner_byte = sample.shot_owner;
        shot.live_x = sample.shot_x;
        shot.live_y = sample.shot_y;
        shot.live_z = sample.shot_z;
        shot.step_y = sample.shot_step;
        shot.hit_unit = 9;
        shot.slide_link = sample.shot_link.buffer == impact_other ? 1u : 0u;
        shot.sample_height = 99;

        auto expected = shot;
        for (uint32_t i = 0; i < sample.change_count; ++i) {
            const auto& change = impact_changes[sample.first_change + i];
            OA_CHECK(change.buffer == impact_shot && change.offset < sizeof(expected));
            if (change.buffer == impact_shot && change.offset < sizeof(expected))
                reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
        }
        // The last unit in this two-unit window has the one-based reference 2.
        if (expected.hit_unit == sample.game_last_value)
            expected.hit_unit = 2;
        // Also exercise a row of real cells for the continuation cases.
        if (plot.feature == 0xfffeu && sample.call_count == 1) {
            auto mapped = shot;
            mapped.live_x = 1 << 20;
            world.env.plots = trace.plots;
            OA_CHECK(combat::sim_probe_shot_cell(mapped, world.env) == sample.result);
            OA_CHECK(mapped.sample_height == expected.sample_height);
            OA_CHECK(mapped.hit_unit == expected.hit_unit);
            world.env.plots = {};
        }
        OA_CHECK(oa::kingdoms::sim::combat::sim_probe_shot_cell(shot, world.env) == sample.result);
        OA_CHECK(trace.count == sample.call_count);
        OA_CHECK(shot.hit_unit == expected.hit_unit);
        OA_CHECK(shot.sample_height == expected.sample_height);
        OA_CHECK(shot.step_y == expected.step_y);
        OA_CHECK(std::memcmp(&shot, &expected, sizeof(shot)) == 0);
        if (before != oa::test::failed_checks())
            std::fprintf(stderr, "Shot impact case %s failed\n", sample.name);
    }
}

// Reference cases, generated: set sskyztjtmn, 3 cases. Do not edit by hand.
enum FlyMindBuffer : int8_t { fly_mind_shot, fly_mind_weapon, fly_mind_owner, fly_mind_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlyMindRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlyMindCase {
    FlyMindRef input_shot{};
    FlyMindRef shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    int16_t shot_angle[3]{};
    uint32_t shot_ready{};
    uint32_t shot_expiry{};
    FlyMindRef shot_owner{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    uint16_t weapon_spin[3]{};
    int32_t weapon_velocity{};
    uint32_t owner_flags{};
    uint32_t game_tick{};
    FlyMindRef match{};
    /// Index into fly_mind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fly_mind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FlyMindCase fly_mind_cases[] = {
    {{fly_mind_shot, 0},
     {fly_mind_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     {4, 5, 6},
     5u,
     7u,
     {fly_mind_owner, 0},
     3u,
     4u,
     {7u, 8u, 9u},
     2,
     16781312u,
     5u,
     {fly_mind_game, 0},
     0,
     0,
     0,
     3},
    {{fly_mind_shot, 0},
     {fly_mind_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     {4, 5, 6},
     5u,
     7u,
     {fly_mind_owner, 0},
     3u,
     4u,
     {7u, 8u, 9u},
     2,
     16781312u,
     7u,
     {fly_mind_game, 0},
     0,
     6,
     3,
     6},
    {{fly_mind_shot, 0},
     {fly_mind_weapon, 0},
     {2147483647, (-2147483647 - 1), -2147483647},
     {1, -1, -2},
     {32767, 32767, 32767},
     5u,
     7u,
     {fly_mind_owner, 0},
     0u,
     4u,
     {7u, 8u, 9u},
     1,
     16777216u,
     6u,
     {fly_mind_game, 0},
     6,
     18,
     9,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlyMindChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlyMindChange fly_mind_changes[] = {
    {fly_mind_shot, 4, 0x15},  {fly_mind_shot, 8, 0x2a},  {fly_mind_shot, 12, 0x3f},
    {fly_mind_shot, 52, 0x12}, {fly_mind_shot, 54, 0x15}, {fly_mind_shot, 56, 0x18},
    {fly_mind_shot, 4, 0x00},  {fly_mind_shot, 5, 0x00},  {fly_mind_shot, 6, 0x00},
    {fly_mind_shot, 7, 0x80},  {fly_mind_shot, 8, 0xff},  {fly_mind_shot, 9, 0xff},
    {fly_mind_shot, 10, 0xff}, {fly_mind_shot, 11, 0x7f}, {fly_mind_shot, 12, 0xff},
    {fly_mind_shot, 13, 0xff}, {fly_mind_shot, 14, 0xff}, {fly_mind_shot, 15, 0x7f},
    {fly_mind_shot, 52, 0x06}, {fly_mind_shot, 53, 0x80}, {fly_mind_shot, 54, 0x07},
    {fly_mind_shot, 55, 0x80}, {fly_mind_shot, 56, 0x08}, {fly_mind_shot, 57, 0x80},
};

enum FlyMindCalled : uint8_t {
    fly_mind_calls_release,
    fly_mind_calls_start,
    fly_mind_calls_impact,
    fly_mind_calls_step
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlyMindCall {
    FlyMindCalled called{};
    uint8_t argument_count{};
    FlyMindRef arguments[3]{};
    FlyMindRef result{};
};

inline constexpr FlyMindCall fly_mind_calls[] = {
    {fly_mind_calls_release, 1, {{fly_mind_shot, 0}}, {-1, 0}},
    {fly_mind_calls_start, 3, {{fly_mind_shot, 60}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {fly_mind_calls_start, 3, {{fly_mind_shot, 72}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {fly_mind_calls_release, 1, {{fly_mind_shot, 0}}, {-1, 0}},
    {fly_mind_calls_impact, 1, {{fly_mind_shot, 0}}, {-1, 1}},
    {fly_mind_calls_impact, 1, {{fly_mind_shot, 0}}, {-1, 1}},
    {fly_mind_calls_release, 1, {{fly_mind_shot, 0}}, {-1, 0}},
    {fly_mind_calls_step, 1, {{fly_mind_shot, 60}}, {-1, 0}},
    {fly_mind_calls_step, 1, {{fly_mind_shot, 72}}, {-1, 0}},
    {fly_mind_calls_impact, 1, {{fly_mind_shot, 0}}, {-1, 1}},
    {fly_mind_calls_step, 1, {{fly_mind_shot, 72}}, {-1, 0}},
};

// End of reference cases sskyztjtmn.
// Reference cases, generated: set njktrjswhg, 3 cases. Do not edit by hand.
enum FlyStoneBuffer : int8_t { fly_stone_shot, fly_stone_weapon, fly_stone_owner, fly_stone_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlyStoneRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlyStoneCase {
    FlyStoneRef input_shot{};
    FlyStoneRef shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    int16_t shot_angle[3]{};
    uint32_t shot_ready{};
    uint32_t shot_expiry{};
    FlyStoneRef shot_owner{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    uint16_t weapon_spin[3]{};
    int32_t weapon_velocity{};
    uint32_t owner_flags{};
    uint32_t game_tick{};
    FlyStoneRef match{};
    /// Index into fly_stone_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fly_stone_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FlyStoneCase fly_stone_cases[] = {
    {{fly_stone_shot, 0},
     {fly_stone_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     {4, 5, 6},
     5u,
     7u,
     {fly_stone_owner, 0},
     3u,
     4u,
     {7u, 8u, 9u},
     2,
     16781312u,
     5u,
     {fly_stone_game, 0},
     0,
     0,
     0,
     3},
    {{fly_stone_shot, 0},
     {fly_stone_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     {4, 5, 6},
     5u,
     7u,
     {fly_stone_owner, 0},
     3u,
     4u,
     {7u, 8u, 9u},
     2,
     16781312u,
     7u,
     {fly_stone_game, 0},
     0,
     6,
     3,
     5},
    {{fly_stone_shot, 0},
     {fly_stone_weapon, 0},
     {2147483647, (-2147483647 - 1), -2147483647},
     {1, -1, -2},
     {32767, 32767, 32767},
     5u,
     7u,
     {fly_stone_owner, 0},
     0u,
     4u,
     {7u, 8u, 9u},
     1,
     16777216u,
     6u,
     {fly_stone_game, 0},
     6,
     18,
     8,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlyStoneChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlyStoneChange fly_stone_changes[] = {
    {fly_stone_shot, 4, 0x15},  {fly_stone_shot, 8, 0x2a},  {fly_stone_shot, 12, 0x3f},
    {fly_stone_shot, 52, 0x12}, {fly_stone_shot, 54, 0x15}, {fly_stone_shot, 56, 0x18},
    {fly_stone_shot, 4, 0x00},  {fly_stone_shot, 5, 0x00},  {fly_stone_shot, 6, 0x00},
    {fly_stone_shot, 7, 0x80},  {fly_stone_shot, 8, 0xff},  {fly_stone_shot, 9, 0xff},
    {fly_stone_shot, 10, 0xff}, {fly_stone_shot, 11, 0x7f}, {fly_stone_shot, 12, 0xff},
    {fly_stone_shot, 13, 0xff}, {fly_stone_shot, 14, 0xff}, {fly_stone_shot, 15, 0x7f},
    {fly_stone_shot, 52, 0x06}, {fly_stone_shot, 53, 0x80}, {fly_stone_shot, 54, 0x07},
    {fly_stone_shot, 55, 0x80}, {fly_stone_shot, 56, 0x08}, {fly_stone_shot, 57, 0x80},
};

enum FlyStoneCalled : uint8_t {
    fly_stone_calls_release,
    fly_stone_calls_start,
    fly_stone_calls_impact,
    fly_stone_calls_step
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlyStoneCall {
    FlyStoneCalled called{};
    uint8_t argument_count{};
    FlyStoneRef arguments[3]{};
    FlyStoneRef result{};
};

inline constexpr FlyStoneCall fly_stone_calls[] = {
    {fly_stone_calls_release, 1, {{fly_stone_shot, 0}}, {-1, 0}},
    {fly_stone_calls_start, 3, {{fly_stone_shot, 60}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {fly_stone_calls_start, 3, {{fly_stone_shot, 72}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {fly_stone_calls_impact, 1, {{fly_stone_shot, 0}}, {-1, 1}},
    {fly_stone_calls_impact, 1, {{fly_stone_shot, 0}}, {-1, 1}},
    {fly_stone_calls_release, 1, {{fly_stone_shot, 0}}, {-1, 0}},
    {fly_stone_calls_step, 1, {{fly_stone_shot, 60}}, {-1, 0}},
    {fly_stone_calls_step, 1, {{fly_stone_shot, 72}}, {-1, 0}},
    {fly_stone_calls_impact, 1, {{fly_stone_shot, 0}}, {-1, 1}},
    {fly_stone_calls_step, 1, {{fly_stone_shot, 72}}, {-1, 0}},
};

// End of reference cases njktrjswhg.
// Reference cases, generated: set zwytnpmstg, 3 cases. Do not edit by hand.
enum FlyFreezeBuffer : int8_t {
    fly_freeze_shot,
    fly_freeze_weapon,
    fly_freeze_owner,
    fly_freeze_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlyFreezeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlyFreezeCase {
    FlyFreezeRef input_shot{};
    FlyFreezeRef shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    int16_t shot_angle[3]{};
    uint32_t shot_ready{};
    uint32_t shot_expiry{};
    FlyFreezeRef shot_owner{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    uint16_t weapon_spin[3]{};
    int32_t weapon_velocity{};
    uint32_t owner_flags{};
    uint32_t game_tick{};
    FlyFreezeRef match{};
    /// Index into fly_freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fly_freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FlyFreezeCase fly_freeze_cases[] = {
    {{fly_freeze_shot, 0},
     {fly_freeze_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     {4, 5, 6},
     5u,
     7u,
     {fly_freeze_owner, 0},
     3u,
     4u,
     {7u, 8u, 9u},
     2,
     16781312u,
     5u,
     {fly_freeze_game, 0},
     0,
     0,
     0,
     3},
    {{fly_freeze_shot, 0},
     {fly_freeze_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     {4, 5, 6},
     5u,
     7u,
     {fly_freeze_owner, 0},
     3u,
     4u,
     {7u, 8u, 9u},
     2,
     16781312u,
     7u,
     {fly_freeze_game, 0},
     0,
     6,
     3,
     5},
    {{fly_freeze_shot, 0},
     {fly_freeze_weapon, 0},
     {2147483647, (-2147483647 - 1), -2147483647},
     {1, -1, -2},
     {32767, 32767, 32767},
     5u,
     7u,
     {fly_freeze_owner, 0},
     0u,
     4u,
     {7u, 8u, 9u},
     1,
     16777216u,
     6u,
     {fly_freeze_game, 0},
     6,
     18,
     8,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlyFreezeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlyFreezeChange fly_freeze_changes[] = {
    {fly_freeze_shot, 4, 0x15},  {fly_freeze_shot, 8, 0x2a},  {fly_freeze_shot, 12, 0x3f},
    {fly_freeze_shot, 52, 0x12}, {fly_freeze_shot, 54, 0x15}, {fly_freeze_shot, 56, 0x18},
    {fly_freeze_shot, 4, 0x00},  {fly_freeze_shot, 5, 0x00},  {fly_freeze_shot, 6, 0x00},
    {fly_freeze_shot, 7, 0x80},  {fly_freeze_shot, 8, 0xff},  {fly_freeze_shot, 9, 0xff},
    {fly_freeze_shot, 10, 0xff}, {fly_freeze_shot, 11, 0x7f}, {fly_freeze_shot, 12, 0xff},
    {fly_freeze_shot, 13, 0xff}, {fly_freeze_shot, 14, 0xff}, {fly_freeze_shot, 15, 0x7f},
    {fly_freeze_shot, 52, 0x06}, {fly_freeze_shot, 53, 0x80}, {fly_freeze_shot, 54, 0x07},
    {fly_freeze_shot, 55, 0x80}, {fly_freeze_shot, 56, 0x08}, {fly_freeze_shot, 57, 0x80},
};

enum FlyFreezeCalled : uint8_t {
    fly_freeze_calls_release,
    fly_freeze_calls_start,
    fly_freeze_calls_impact,
    fly_freeze_calls_step
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlyFreezeCall {
    FlyFreezeCalled called{};
    uint8_t argument_count{};
    FlyFreezeRef arguments[3]{};
    FlyFreezeRef result{};
};

inline constexpr FlyFreezeCall fly_freeze_calls[] = {
    {fly_freeze_calls_release, 1, {{fly_freeze_shot, 0}}, {-1, 0}},
    {fly_freeze_calls_start, 3, {{fly_freeze_shot, 60}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {fly_freeze_calls_start, 3, {{fly_freeze_shot, 72}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {fly_freeze_calls_impact, 1, {{fly_freeze_shot, 0}}, {-1, 1}},
    {fly_freeze_calls_impact, 1, {{fly_freeze_shot, 0}}, {-1, 1}},
    {fly_freeze_calls_release, 1, {{fly_freeze_shot, 0}}, {-1, 0}},
    {fly_freeze_calls_step, 1, {{fly_freeze_shot, 60}}, {-1, 0}},
    {fly_freeze_calls_step, 1, {{fly_freeze_shot, 72}}, {-1, 0}},
    {fly_freeze_calls_impact, 1, {{fly_freeze_shot, 0}}, {-1, 1}},
    {fly_freeze_calls_step, 1, {{fly_freeze_shot, 72}}, {-1, 0}},
};

// End of reference cases zwytnpmstg.
// Reference cases, generated: set svgxjjmrxs, 3 cases. Do not edit by hand.
enum RollMindBuffer : int8_t {
    roll_mind_shot,
    roll_mind_weapon,
    roll_mind_owner,
    roll_mind_unit,
    roll_mind_definition,
    roll_mind_game,
    roll_mind_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RollMindRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RollMindCase {
    RollMindRef input_shot{};
    RollMindRef input_unit{};
    /// Bit pattern.
    uint32_t scale{};
    RollMindRef shot_weapon{};
    RollMindRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint32_t unit_motion{};
    int32_t unit_xyz[3]{};
    RollMindRef unit_def{};
    uint8_t unit_seat{};
    uint32_t runtime_seed{};
    RollMindRef match{};
    int32_t result{};
    /// Index into roll_mind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into roll_mind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RollMindCase roll_mind_cases[] = {
    {{roll_mind_shot, 0},
     {roll_mind_unit, 0},
     0x3f800000u,
     {roll_mind_weapon, 0},
     {roll_mind_owner, 0},
     3u,
     6,
     8,
     1u,
     {3, 4, 5},
     {roll_mind_definition, 0},
     2u,
     1u,
     {roll_mind_game, 0},
     2,
     0,
     3,
     0,
     4},
    {{roll_mind_shot, 0},
     {roll_mind_unit, 0},
     0x7fc00000u,
     {roll_mind_weapon, 0},
     {roll_mind_owner, 0},
     3u,
     6,
     8,
     1u,
     {3, 4, 5},
     {roll_mind_definition, 0},
     2u,
     1u,
     {roll_mind_game, 0},
     1,
     3,
     3,
     4,
     2},
    {{roll_mind_shot, 0},
     {roll_mind_unit, 0},
     0x4c64e1c0u,
     {roll_mind_weapon, 0},
     {roll_mind_owner, 0},
     3u,
     6,
     8,
     1u,
     {3, 4, 5},
     {roll_mind_definition, 0},
     2u,
     8016u,
     {roll_mind_game, 0},
     2,
     6,
     4,
     6,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RollMindChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RollMindChange roll_mind_changes[] = {
    {roll_mind_runtime, 20, 0xc0},
    {roll_mind_runtime, 21, 0xe2},
    {roll_mind_runtime, 22, 0x29},
    {roll_mind_runtime, 20, 0xc0},
    {roll_mind_runtime, 21, 0xe2},
    {roll_mind_runtime, 22, 0x29},
    {roll_mind_runtime, 20, 0xd3},
    {roll_mind_runtime, 21, 0x80},
    {roll_mind_runtime, 22, 0x67},
    {roll_mind_runtime, 23, 0x66},
};

enum RollMindCalled : uint8_t {
    roll_mind_calls_level,
    roll_mind_calls_state,
    roll_mind_calls_take,
    roll_mind_calls_hit,
    roll_mind_calls_emit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RollMindCall {
    RollMindCalled called{};
    uint8_t argument_count{};
    RollMindRef arguments[3]{};
    RollMindRef result{};
};

inline constexpr RollMindCall roll_mind_calls[] = {
    {roll_mind_calls_level, 1, {{roll_mind_unit, 0}}, {-1, 0}},
    {roll_mind_calls_state, 0, {}, {roll_mind_runtime, 0}},
    {roll_mind_calls_take, 3, {{roll_mind_unit, 0}, {roll_mind_game, 10036}, {-1, 0}}, {-1, 0}},
    {roll_mind_calls_emit, 3, {{roll_mind_unit, 104}, {-1, 6}, {-1, 8}}, {-1, 0}},
    {roll_mind_calls_level, 1, {{roll_mind_unit, 0}}, {-1, 0}},
    {roll_mind_calls_state, 0, {}, {roll_mind_runtime, 0}},
    {roll_mind_calls_level, 1, {{roll_mind_unit, 0}}, {-1, 0}},
    {roll_mind_calls_state, 0, {}, {roll_mind_runtime, 0}},
    {roll_mind_calls_take, 3, {{roll_mind_unit, 0}, {roll_mind_game, 10036}, {-1, 0}}, {-1, 0}},
    {roll_mind_calls_emit, 3, {{roll_mind_unit, 104}, {-1, 6}, {-1, 8}}, {-1, 0}},
};

// End of reference cases svgxjjmrxs.
// Reference cases, generated: set vmwyzjhkhs, 3 cases. Do not edit by hand.
enum RollStoneBuffer : int8_t {
    roll_stone_shot,
    roll_stone_weapon,
    roll_stone_owner,
    roll_stone_unit,
    roll_stone_definition,
    roll_stone_game,
    roll_stone_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RollStoneRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RollStoneCase {
    RollStoneRef input_shot{};
    RollStoneRef input_unit{};
    /// Bit pattern.
    uint32_t scale{};
    RollStoneRef shot_weapon{};
    RollStoneRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint32_t unit_motion{};
    int32_t unit_xyz[3]{};
    RollStoneRef unit_def{};
    uint8_t unit_seat{};
    uint32_t runtime_seed{};
    RollStoneRef match{};
    int32_t result{};
    /// Index into roll_stone_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into roll_stone_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RollStoneCase roll_stone_cases[] = {
    {{roll_stone_shot, 0},
     {roll_stone_unit, 0},
     0x3f800000u,
     {roll_stone_weapon, 0},
     {roll_stone_owner, 0},
     3u,
     6,
     8,
     1u,
     {3, 4, 5},
     {roll_stone_definition, 0},
     2u,
     1u,
     {roll_stone_game, 0},
     2,
     0,
     3,
     0,
     4},
    {{roll_stone_shot, 0},
     {roll_stone_unit, 0},
     0x7fc00000u,
     {roll_stone_weapon, 0},
     {roll_stone_owner, 0},
     3u,
     6,
     8,
     1u,
     {3, 4, 5},
     {roll_stone_definition, 0},
     2u,
     1u,
     {roll_stone_game, 0},
     1,
     3,
     3,
     4,
     2},
    {{roll_stone_shot, 0},
     {roll_stone_unit, 0},
     0x4c64e1c0u,
     {roll_stone_weapon, 0},
     {roll_stone_owner, 0},
     3u,
     6,
     8,
     1u,
     {3, 4, 5},
     {roll_stone_definition, 0},
     2u,
     8016u,
     {roll_stone_game, 0},
     2,
     6,
     4,
     6,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RollStoneChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RollStoneChange roll_stone_changes[] = {
    {roll_stone_runtime, 20, 0xc0},
    {roll_stone_runtime, 21, 0xe2},
    {roll_stone_runtime, 22, 0x29},
    {roll_stone_runtime, 20, 0xc0},
    {roll_stone_runtime, 21, 0xe2},
    {roll_stone_runtime, 22, 0x29},
    {roll_stone_runtime, 20, 0xd3},
    {roll_stone_runtime, 21, 0x80},
    {roll_stone_runtime, 22, 0x67},
    {roll_stone_runtime, 23, 0x66},
};

enum RollStoneCalled : uint8_t {
    roll_stone_calls_level,
    roll_stone_calls_state,
    roll_stone_calls_take,
    roll_stone_calls_hit,
    roll_stone_calls_emit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RollStoneCall {
    RollStoneCalled called{};
    uint8_t argument_count{};
    RollStoneRef arguments[5]{};
    RollStoneRef result{};
};

inline constexpr RollStoneCall roll_stone_calls[] = {
    {roll_stone_calls_level, 1, {{roll_stone_unit, 0}}, {-1, 0}},
    {roll_stone_calls_state, 0, {}, {roll_stone_runtime, 0}},
    {roll_stone_calls_hit,
     5,
     {{roll_stone_owner, 0}, {roll_stone_unit, 0}, {-1, 1}, {-1, 14}, {-1, 0}},
     {-1, 0}},
    {roll_stone_calls_emit, 3, {{roll_stone_unit, 104}, {-1, 6}, {-1, 8}}, {-1, 0}},
    {roll_stone_calls_level, 1, {{roll_stone_unit, 0}}, {-1, 0}},
    {roll_stone_calls_state, 0, {}, {roll_stone_runtime, 0}},
    {roll_stone_calls_level, 1, {{roll_stone_unit, 0}}, {-1, 0}},
    {roll_stone_calls_state, 0, {}, {roll_stone_runtime, 0}},
    {roll_stone_calls_hit,
     5,
     {{roll_stone_owner, 0}, {roll_stone_unit, 0}, {-1, 1}, {-1, 14}, {-1, 0}},
     {-1, 0}},
    {roll_stone_calls_emit, 3, {{roll_stone_unit, 104}, {-1, 6}, {-1, 8}}, {-1, 0}},
};

// End of reference cases vmwyzjhkhs.
// Reference cases, generated: set jvpzrrzxys, 3 cases. Do not edit by hand.
enum RollFreezeBuffer : int8_t {
    roll_freeze_shot,
    roll_freeze_weapon,
    roll_freeze_owner,
    roll_freeze_unit,
    roll_freeze_definition,
    roll_freeze_game,
    roll_freeze_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RollFreezeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RollFreezeCase {
    RollFreezeRef input_shot{};
    RollFreezeRef input_unit{};
    /// Bit pattern.
    uint32_t scale{};
    RollFreezeRef shot_weapon{};
    RollFreezeRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint32_t unit_motion{};
    int32_t unit_xyz[3]{};
    RollFreezeRef unit_def{};
    uint8_t unit_seat{};
    uint32_t runtime_seed{};
    RollFreezeRef match{};
    int32_t result{};
    /// Index into roll_freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into roll_freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RollFreezeCase roll_freeze_cases[] = {
    {{roll_freeze_shot, 0},
     {roll_freeze_unit, 0},
     0x3f800000u,
     {roll_freeze_weapon, 0},
     {roll_freeze_owner, 0},
     3u,
     6,
     8,
     1u,
     {3, 4, 5},
     {roll_freeze_definition, 0},
     2u,
     1u,
     {roll_freeze_game, 0},
     2,
     0,
     3,
     0,
     4},
    {{roll_freeze_shot, 0},
     {roll_freeze_unit, 0},
     0x7fc00000u,
     {roll_freeze_weapon, 0},
     {roll_freeze_owner, 0},
     3u,
     6,
     8,
     1u,
     {3, 4, 5},
     {roll_freeze_definition, 0},
     2u,
     1u,
     {roll_freeze_game, 0},
     1,
     3,
     3,
     4,
     2},
    {{roll_freeze_shot, 0},
     {roll_freeze_unit, 0},
     0x4c64e1c0u,
     {roll_freeze_weapon, 0},
     {roll_freeze_owner, 0},
     3u,
     6,
     8,
     1u,
     {3, 4, 5},
     {roll_freeze_definition, 0},
     2u,
     8016u,
     {roll_freeze_game, 0},
     2,
     6,
     4,
     6,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RollFreezeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RollFreezeChange roll_freeze_changes[] = {
    {roll_freeze_runtime, 20, 0xc0},
    {roll_freeze_runtime, 21, 0xe2},
    {roll_freeze_runtime, 22, 0x29},
    {roll_freeze_runtime, 20, 0xc0},
    {roll_freeze_runtime, 21, 0xe2},
    {roll_freeze_runtime, 22, 0x29},
    {roll_freeze_runtime, 20, 0xd3},
    {roll_freeze_runtime, 21, 0x80},
    {roll_freeze_runtime, 22, 0x67},
    {roll_freeze_runtime, 23, 0x66},
};

enum RollFreezeCalled : uint8_t {
    roll_freeze_calls_level,
    roll_freeze_calls_state,
    roll_freeze_calls_take,
    roll_freeze_calls_hit,
    roll_freeze_calls_emit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RollFreezeCall {
    RollFreezeCalled called{};
    uint8_t argument_count{};
    RollFreezeRef arguments[5]{};
    RollFreezeRef result{};
};

inline constexpr RollFreezeCall roll_freeze_calls[] = {
    {roll_freeze_calls_level, 1, {{roll_freeze_unit, 0}}, {-1, 0}},
    {roll_freeze_calls_state, 0, {}, {roll_freeze_runtime, 0}},
    {roll_freeze_calls_hit,
     5,
     {{roll_freeze_owner, 0}, {roll_freeze_unit, 0}, {-1, 1}, {-1, 15}, {-1, 0}},
     {-1, 0}},
    {roll_freeze_calls_emit, 3, {{roll_freeze_unit, 104}, {-1, 6}, {-1, 8}}, {-1, 0}},
    {roll_freeze_calls_level, 1, {{roll_freeze_unit, 0}}, {-1, 0}},
    {roll_freeze_calls_state, 0, {}, {roll_freeze_runtime, 0}},
    {roll_freeze_calls_level, 1, {{roll_freeze_unit, 0}}, {-1, 0}},
    {roll_freeze_calls_state, 0, {}, {roll_freeze_runtime, 0}},
    {roll_freeze_calls_hit,
     5,
     {{roll_freeze_owner, 0}, {roll_freeze_unit, 0}, {-1, 1}, {-1, 15}, {-1, 0}},
     {-1, 0}},
    {roll_freeze_calls_emit, 3, {{roll_freeze_unit, 104}, {-1, 6}, {-1, 8}}, {-1, 0}},
};
// End of reference cases jvpzrrzxys.

template <typename Cases, typename Changes, typename Calls, typename Step>
void check_flight(const Cases& cases, const Changes& changes, const Calls& calls, Step advance) {
    using Shot = oa::kingdoms::KingdomsShot;
    for (const auto& row : cases) {
        World world;
        bind(world);
        world.off_map = true;
        world.game->sim_tick = row.game_tick;
        world.units[0].flags = row.owner_flags;
        auto& weapon = world.weapons[1];
        weapon.weapon_art = row.weapon_art;
        weapon.shadow = row.weapon_shadow;
        weapon.spin_roll = row.weapon_spin[0];
        weapon.spin_heading = row.weapon_spin[1];
        weapon.spin_pitch = row.weapon_spin[2];
        weapon.velocity_divisor = row.weapon_velocity;
        Shot shot{};
        shot.weapon = 1;
        shot.owner = 1;
        shot.ready_tick = row.shot_ready;
        shot.next_tick = row.shot_expiry;
        shot.live_x = row.shot_live[0];
        shot.live_y = row.shot_live[1];
        shot.live_z = row.shot_live[2];
        shot.step_component_a = row.shot_delta[0];
        shot.step_y = row.shot_delta[1];
        shot.step_component_b = row.shot_delta[2];
        shot.roll = row.shot_angle[0];
        shot.spray_base = row.shot_angle[1];
        shot.spray_heading = row.shot_angle[2];
        unsigned char expected[sizeof shot];
        std::memcpy(expected, &shot, sizeof shot);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            OA_CHECK(change.buffer == row.input_shot.buffer);
            expected[change.offset] = change.value;
        }
        advance(shot, world.env);
        OA_CHECK(std::memcmp(&shot, expected, sizeof shot) == 0);
        OA_CHECK(world.flight_calls.size() == row.call_count);
        int steps = 0;
        int starts = 0;
        for (uint32_t i = 0; i < row.call_count && i < world.flight_calls.size(); ++i) {
            const auto& actual = world.flight_calls[i];
            const auto& call = calls[row.first_call + i];
            const auto& args = call.arguments;
            OA_CHECK(args[0].buffer == row.input_shot.buffer);
            switch (static_cast<FlyMindCalled>(call.called)) {
            case fly_mind_calls_release:
                OA_CHECK(actual.action == FlightAction::release && actual.shot == &shot);
                break;
            case fly_mind_calls_impact:
                OA_CHECK(actual.action == FlightAction::impact && call.result.offset == 1);
                break;
            case fly_mind_calls_start:
            case fly_mind_calls_step:
                if (call.argument_count == 3) {
                    ++starts;
                    OA_CHECK(actual.action == FlightAction::start);
                    OA_CHECK(actual.art == args[1].offset && actual.frame == args[2].offset);
                } else {
                    ++steps;
                    OA_CHECK(actual.action == FlightAction::step);
                }
                if (args[0].offset == offsetof(Shot, weapon_art_state)) {
                    OA_CHECK(actual.state == shot.weapon_art_state);
                } else {
                    OA_CHECK(args[0].offset == offsetof(Shot, weapon_shadow_state));
                    OA_CHECK(actual.state == shot.weapon_shadow_state);
                }
                break;
            }
        }
        OA_CHECK(world.step_count == steps);
        OA_CHECK(world.start_count == starts);
    }
}

template <typename Cases, typename Changes, typename Calls>
void check_rolls(
    const Cases& cases,
    const Changes& changes,
    const Calls& calls,
    oa::kingdoms::sim::combat::ShotHandler apply
) {
    for (const auto& row : cases) {
        World world;
        bind(world);
        world.random_state = row.runtime_seed;
        world.weapons[1].explosion_class = row.weapon_picture;
        world.weapons[1].lightmap = row.weapon_extra;
        auto& unit = world.units[1];
        unit.seat_byte = row.unit_seat;
        unit.motion = row.unit_motion;
        unit.pos_x = row.unit_xyz[0];
        unit.pos_y = row.unit_xyz[1];
        unit.pos_z = row.unit_xyz[2];
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.owner = 1;
        shot.owner_byte = row.shot_seat;
        const auto before = shot;
        const auto victim = unit;
        const auto result = apply(shot, &unit, std::bit_cast<float>(row.scale), world.env);
        OA_CHECK(result == row.result);
        OA_CHECK(std::memcmp(&shot, &before, sizeof shot) == 0);
        OA_CHECK(std::memcmp(&unit, &victim, sizeof unit) == 0);
        const auto& draw = calls[row.first_call + 1];
        OA_CHECK(static_cast<RollMindCalled>(draw.called) == roll_mind_calls_state);
        constexpr uint32_t seed_offset = 20;
        uint32_t seed = row.runtime_seed;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            OA_CHECK(change.buffer == draw.result.buffer);
            reinterpret_cast<unsigned char*>(&seed)[change.offset - seed_offset] = change.value;
        }
        OA_CHECK(world.random_state == seed);
        OA_CHECK(world.roll_calls.size() + 1 == row.call_count);
        for (uint32_t i = 0; i < world.roll_calls.size() && i + 1 < row.call_count; ++i) {
            const auto& event = world.roll_calls[i];
            const auto& call = calls[row.first_call + (i == 0 ? 0 : i + 1)];
            const auto& args = call.arguments;
            OA_CHECK(event.random_state == (i == 0 ? row.runtime_seed : seed));
            switch (static_cast<RollMindCalled>(call.called)) {
            case roll_mind_calls_level:
                OA_CHECK(event.action == RollAction::level && world.level_unit == &unit);
                OA_CHECK(world.level == call.result.offset);
                break;
            case roll_mind_calls_take:
                OA_CHECK(event.action == RollAction::take && world.take_unit == &unit);
                OA_CHECK(world.take_seat == &world.game->players[row.shot_seat]);
                OA_CHECK(
                    args[1].offset == static_cast<int64_t>(
                                          offsetof(oa::kingdoms::KingdomsGame, players) +
                                          row.shot_seat * sizeof(oa::kingdoms::KingdomsPlayer)
                                      )
                );
                OA_CHECK(world.take_mode == args[2].offset);
                break;
            case roll_mind_calls_hit:
                OA_CHECK(event.action == RollAction::hit);
                OA_CHECK(world.hit_owner == &world.units[0] && world.hit_victim == &unit);
                OA_CHECK(
                    args[0].buffer == row.shot_owner.buffer &&
                    args[1].buffer == row.input_unit.buffer
                );
                if constexpr (sizeof(args) == 5 * sizeof(args[0])) {
                    OA_CHECK(world.hit_damage == args[2].offset);
                    OA_CHECK(world.hit_kind == args[3].offset);
                    OA_CHECK(world.hit_heading == args[4].offset);
                }
                break;
            case roll_mind_calls_emit:
                OA_CHECK(event.action == RollAction::emit && world.emits.size() == 1);
                if (!world.emits.empty()) {
                    const auto& picture = world.emits.front();
                    OA_CHECK(
                        picture.x == row.unit_xyz[0] && picture.y == row.unit_xyz[1] &&
                        picture.z == row.unit_xyz[2]
                    );
                    OA_CHECK(picture.kind == args[1].offset && picture.extra == args[2].offset);
                }
                break;
            case roll_mind_calls_state:
                OA_CHECK(false);
                break;
            }
        }
    }
}

// Reference cases, generated: set jrspkpjqzv, 2 cases. Do not edit by hand.
enum LandFreezeBuffer : int8_t {
    land_freeze_shot,
    land_freeze_weapon,
    land_freeze_units,
    land_freeze_definition,
    land_freeze_game,
    land_freeze_plots,
    land_freeze_mission,
    land_freeze_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LandFreezeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LandFreezeCase {
    const char* name{};
    LandFreezeRef projectile{};
    LandFreezeRef shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    LandFreezeRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    LandFreezeRef units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    LandFreezeRef units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    LandFreezeRef game_first{};
    LandFreezeRef game_last{};
    uint32_t game_last_value{};
    LandFreezeRef game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    LandFreezeRef game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint32_t runtime_seed{};
    LandFreezeRef match{};
    /// Index into land_freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into land_freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LandFreezeCase land_freeze_cases[] = {
    {"unit",
     {land_freeze_shot, 0},
     {land_freeze_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     5u,
     {land_freeze_units, 0},
     3u,
     6,
     8,
     16u,
     42u,
     -1,
     1u,
     {land_freeze_game, 10036},
     8u,
     16777216u,
     1u,
     {3, 4, 5},
     {land_freeze_definition, 0},
     2u,
     16777216u,
     18,
     {land_freeze_units, 0},
     {land_freeze_units, 312},
     939529016u,
     {land_freeze_mission, 0},
     1,
     1,
     {land_freeze_plots, 0},
     6u,
     1u,
     9u,
     3u,
     1u,
     {land_freeze_game, 0},
     0,
     11,
     0,
     6},
    {"wide",
     {land_freeze_shot, 0},
     {land_freeze_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     5u,
     {land_freeze_units, 0},
     3u,
     6,
     8,
     17u,
     42u,
     -1,
     1u,
     {land_freeze_game, 10036},
     8u,
     16777216u,
     1u,
     {3, 4, 5},
     {land_freeze_definition, 0},
     2u,
     16777216u,
     18,
     {land_freeze_units, 0},
     {land_freeze_units, 312},
     939529016u,
     {land_freeze_mission, 0},
     1,
     1,
     {land_freeze_plots, 0},
     6u,
     1u,
     9u,
     3u,
     1u,
     {land_freeze_game, 0},
     11,
     7,
     6,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LandFreezeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LandFreezeChange land_freeze_changes[] = {
    {land_freeze_shot, 4, 0x0b},
    {land_freeze_shot, 8, 0x16},
    {land_freeze_shot, 12, 0x21},
    {land_freeze_shot, 128, 0x38},
    {land_freeze_shot, 129, 0x13},
    {land_freeze_shot, 131, 0x38},
    {land_freeze_shot, 140, 0x06},
    {land_freeze_units, 211, 0x01},
    {land_freeze_runtime, 20, 0xc0},
    {land_freeze_runtime, 21, 0xe2},
    {land_freeze_runtime, 22, 0x29},
    {land_freeze_shot, 4, 0x0b},
    {land_freeze_shot, 8, 0x16},
    {land_freeze_shot, 12, 0x21},
    {land_freeze_shot, 128, 0x38},
    {land_freeze_shot, 129, 0x13},
    {land_freeze_shot, 131, 0x38},
    {land_freeze_shot, 140, 0x06},
};

enum LandFreezeCalled : uint8_t {
    land_freeze_calls_release,
    land_freeze_calls_sound,
    land_freeze_calls_level,
    land_freeze_calls_state,
    land_freeze_calls_take,
    land_freeze_calls_hit,
    land_freeze_calls_emit,
    land_freeze_calls_wide
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LandFreezeCall {
    LandFreezeCalled called{};
    uint8_t argument_count{};
    LandFreezeRef arguments[5]{};
    LandFreezeRef result{};
};

inline constexpr LandFreezeCall land_freeze_calls[] = {
    {land_freeze_calls_release, 1, {{land_freeze_shot, 0}}, {-1, 0}},
    {land_freeze_calls_sound, 3, {{-1, 42}, {-1, 4}, {land_freeze_shot, 4}}, {-1, 0}},
    {land_freeze_calls_level, 1, {{land_freeze_units, 312}}, {-1, 0}},
    {land_freeze_calls_state, 0, {}, {land_freeze_runtime, 0}},
    {land_freeze_calls_hit,
     5,
     {{land_freeze_units, 0}, {land_freeze_units, 312}, {-1, 1}, {-1, 15}, {-1, 0}},
     {-1, 0}},
    {land_freeze_calls_emit, 3, {{land_freeze_units, 416}, {-1, 6}, {-1, 8}}, {-1, 0}},
    {land_freeze_calls_release, 1, {{land_freeze_shot, 0}}, {-1, 0}},
    {land_freeze_calls_sound, 3, {{-1, 42}, {-1, 4}, {land_freeze_shot, 4}}, {-1, 0}},
    {land_freeze_calls_wide, 2, {{land_freeze_shot, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases jrspkpjqzv.

// Reference cases, generated: set rshqsvgkmz, 2 cases. Do not edit by hand.
enum LandMindBuffer : int8_t {
    land_mind_shot,
    land_mind_weapon,
    land_mind_units,
    land_mind_definition,
    land_mind_game,
    land_mind_plots,
    land_mind_mission,
    land_mind_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LandMindRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LandMindCase {
    const char* name{};
    LandMindRef projectile{};
    LandMindRef shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    LandMindRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    LandMindRef units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    LandMindRef units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    LandMindRef game_first{};
    LandMindRef game_last{};
    uint32_t game_last_value{};
    LandMindRef game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    LandMindRef game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint32_t runtime_seed{};
    LandMindRef match{};
    /// Index into land_mind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into land_mind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LandMindCase land_mind_cases[] = {
    {"unit",
     {land_mind_shot, 0},
     {land_mind_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     5u,
     {land_mind_units, 0},
     3u,
     6,
     8,
     16u,
     42u,
     -1,
     1u,
     {land_mind_game, 10036},
     8u,
     16777216u,
     1u,
     {3, 4, 5},
     {land_mind_definition, 0},
     2u,
     16777216u,
     18,
     {land_mind_units, 0},
     {land_mind_units, 312},
     939529016u,
     {land_mind_mission, 0},
     1,
     1,
     {land_mind_plots, 0},
     6u,
     1u,
     9u,
     3u,
     1u,
     {land_mind_game, 0},
     0,
     11,
     0,
     6},
    {"wide",
     {land_mind_shot, 0},
     {land_mind_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     5u,
     {land_mind_units, 0},
     3u,
     6,
     8,
     17u,
     42u,
     -1,
     1u,
     {land_mind_game, 10036},
     8u,
     16777216u,
     1u,
     {3, 4, 5},
     {land_mind_definition, 0},
     2u,
     16777216u,
     18,
     {land_mind_units, 0},
     {land_mind_units, 312},
     939529016u,
     {land_mind_mission, 0},
     1,
     1,
     {land_mind_plots, 0},
     6u,
     1u,
     9u,
     3u,
     1u,
     {land_mind_game, 0},
     11,
     7,
     6,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LandMindChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LandMindChange land_mind_changes[] = {
    {land_mind_shot, 4, 0x0b},
    {land_mind_shot, 8, 0x16},
    {land_mind_shot, 12, 0x21},
    {land_mind_shot, 128, 0x38},
    {land_mind_shot, 129, 0x13},
    {land_mind_shot, 131, 0x38},
    {land_mind_shot, 140, 0x06},
    {land_mind_units, 211, 0x01},
    {land_mind_runtime, 20, 0xc0},
    {land_mind_runtime, 21, 0xe2},
    {land_mind_runtime, 22, 0x29},
    {land_mind_shot, 4, 0x0b},
    {land_mind_shot, 8, 0x16},
    {land_mind_shot, 12, 0x21},
    {land_mind_shot, 128, 0x38},
    {land_mind_shot, 129, 0x13},
    {land_mind_shot, 131, 0x38},
    {land_mind_shot, 140, 0x06},
};

enum LandMindCalled : uint8_t {
    land_mind_calls_release,
    land_mind_calls_sound,
    land_mind_calls_level,
    land_mind_calls_state,
    land_mind_calls_take,
    land_mind_calls_hit,
    land_mind_calls_emit,
    land_mind_calls_wide
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LandMindCall {
    LandMindCalled called{};
    uint8_t argument_count{};
    LandMindRef arguments[3]{};
    LandMindRef result{};
};

inline constexpr LandMindCall land_mind_calls[] = {
    {land_mind_calls_release, 1, {{land_mind_shot, 0}}, {-1, 0}},
    {land_mind_calls_sound, 3, {{-1, 42}, {-1, 4}, {land_mind_shot, 4}}, {-1, 0}},
    {land_mind_calls_level, 1, {{land_mind_units, 312}}, {-1, 0}},
    {land_mind_calls_state, 0, {}, {land_mind_runtime, 0}},
    {land_mind_calls_take, 3, {{land_mind_units, 312}, {land_mind_game, 10036}, {-1, 0}}, {-1, 0}},
    {land_mind_calls_emit, 3, {{land_mind_units, 416}, {-1, 6}, {-1, 8}}, {-1, 0}},
    {land_mind_calls_release, 1, {{land_mind_shot, 0}}, {-1, 0}},
    {land_mind_calls_sound, 3, {{-1, 42}, {-1, 4}, {land_mind_shot, 4}}, {-1, 0}},
    {land_mind_calls_wide, 2, {{land_mind_shot, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases rshqsvgkmz.

// Reference cases, generated: set spzsrghmpz, 3 cases. Do not edit by hand.
enum LandStoneBuffer : int8_t {
    land_stone_shot,
    land_stone_weapon,
    land_stone_units,
    land_stone_definition,
    land_stone_game,
    land_stone_plots,
    land_stone_mission,
    land_stone_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LandStoneRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LandStoneCase {
    const char* name{};
    LandStoneRef projectile{};
    LandStoneRef shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    LandStoneRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    LandStoneRef units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    LandStoneRef units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    LandStoneRef game_first{};
    LandStoneRef game_last{};
    uint32_t game_last_value{};
    LandStoneRef game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    LandStoneRef game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint32_t runtime_seed{};
    LandStoneRef match{};
    /// Index into land_stone_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into land_stone_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LandStoneCase land_stone_cases[] = {
    {"unit",
     {land_stone_shot, 0},
     {land_stone_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     5u,
     {land_stone_units, 0},
     3u,
     6,
     8,
     16u,
     42u,
     -1,
     1u,
     {land_stone_game, 10036},
     8u,
     16777216u,
     1u,
     {3, 4, 5},
     {land_stone_definition, 0},
     2u,
     16777216u,
     18,
     {land_stone_units, 0},
     {land_stone_units, 312},
     939529016u,
     {land_stone_mission, 0},
     1,
     1,
     {land_stone_plots, 0},
     6u,
     1u,
     9u,
     3u,
     1u,
     {land_stone_game, 0},
     0,
     11,
     0,
     6},
    {"wide",
     {land_stone_shot, 0},
     {land_stone_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     5u,
     {land_stone_units, 0},
     3u,
     6,
     8,
     17u,
     42u,
     -1,
     1u,
     {land_stone_game, 10036},
     8u,
     16777216u,
     1u,
     {3, 4, 5},
     {land_stone_definition, 0},
     2u,
     16777216u,
     18,
     {land_stone_units, 0},
     {land_stone_units, 312},
     939529016u,
     {land_stone_mission, 0},
     1,
     1,
     {land_stone_plots, 0},
     6u,
     1u,
     9u,
     3u,
     1u,
     {land_stone_game, 0},
     11,
     7,
     6,
     3},
    {"class",
     {land_stone_shot, 0},
     {land_stone_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     5u,
     {land_stone_units, 0},
     3u,
     6,
     8,
     16u,
     42u,
     4,
     1u,
     {land_stone_game, 10036},
     8u,
     16777216u,
     1u,
     {3, 4, 5},
     {land_stone_definition, 0},
     2u,
     16777216u,
     18,
     {land_stone_units, 0},
     {land_stone_units, 312},
     939529016u,
     {land_stone_mission, 0},
     1,
     1,
     {land_stone_plots, 0},
     6u,
     1u,
     9u,
     3u,
     1u,
     {land_stone_game, 0},
     18,
     11,
     9,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LandStoneChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LandStoneChange land_stone_changes[] = {
    {land_stone_shot, 4, 0x0b},     {land_stone_shot, 8, 0x16},     {land_stone_shot, 12, 0x21},
    {land_stone_shot, 128, 0x38},   {land_stone_shot, 129, 0x13},   {land_stone_shot, 131, 0x38},
    {land_stone_shot, 140, 0x06},   {land_stone_units, 211, 0x01},  {land_stone_runtime, 20, 0xc0},
    {land_stone_runtime, 21, 0xe2}, {land_stone_runtime, 22, 0x29}, {land_stone_shot, 4, 0x0b},
    {land_stone_shot, 8, 0x16},     {land_stone_shot, 12, 0x21},    {land_stone_shot, 128, 0x38},
    {land_stone_shot, 129, 0x13},   {land_stone_shot, 131, 0x38},   {land_stone_shot, 140, 0x06},
    {land_stone_shot, 4, 0x0b},     {land_stone_shot, 8, 0x16},     {land_stone_shot, 12, 0x21},
    {land_stone_shot, 128, 0x38},   {land_stone_shot, 129, 0x13},   {land_stone_shot, 131, 0x38},
    {land_stone_shot, 140, 0x06},   {land_stone_units, 211, 0x01},  {land_stone_runtime, 20, 0xc0},
    {land_stone_runtime, 21, 0xe2}, {land_stone_runtime, 22, 0x29},
};

enum LandStoneCalled : uint8_t {
    land_stone_calls_release,
    land_stone_calls_sound,
    land_stone_calls_level,
    land_stone_calls_state,
    land_stone_calls_take,
    land_stone_calls_hit,
    land_stone_calls_emit,
    land_stone_calls_wide,
    land_stone_calls_class_sound
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LandStoneCall {
    LandStoneCalled called{};
    uint8_t argument_count{};
    LandStoneRef arguments[5]{};
    LandStoneRef result{};
};

inline constexpr LandStoneCall land_stone_calls[] = {
    {land_stone_calls_release, 1, {{land_stone_shot, 0}}, {-1, 0}},
    {land_stone_calls_sound, 3, {{-1, 42}, {-1, 4}, {land_stone_shot, 4}}, {-1, 0}},
    {land_stone_calls_level, 1, {{land_stone_units, 312}}, {-1, 0}},
    {land_stone_calls_state, 0, {}, {land_stone_runtime, 0}},
    {land_stone_calls_hit,
     5,
     {{land_stone_units, 0}, {land_stone_units, 312}, {-1, 1}, {-1, 14}, {-1, 0}},
     {-1, 0}},
    {land_stone_calls_emit, 3, {{land_stone_units, 416}, {-1, 6}, {-1, 8}}, {-1, 0}},
    {land_stone_calls_release, 1, {{land_stone_shot, 0}}, {-1, 0}},
    {land_stone_calls_sound, 3, {{-1, 42}, {-1, 4}, {land_stone_shot, 4}}, {-1, 0}},
    {land_stone_calls_wide, 2, {{land_stone_shot, 0}, {-3, 0}}, {-1, 0}},
    {land_stone_calls_release, 1, {{land_stone_shot, 0}}, {-1, 0}},
    {land_stone_calls_class_sound,
     4,
     {{-1, 4}, {land_stone_definition, 632}, {-1, 4}, {land_stone_shot, 4}},
     {-1, 0}},
    {land_stone_calls_level, 1, {{land_stone_units, 312}}, {-1, 0}},
    {land_stone_calls_state, 0, {}, {land_stone_runtime, 0}},
    {land_stone_calls_hit,
     5,
     {{land_stone_units, 0}, {land_stone_units, 312}, {-1, 1}, {-1, 14}, {-1, 0}},
     {-1, 0}},
    {land_stone_calls_emit, 3, {{land_stone_units, 416}, {-1, 6}, {-1, 8}}, {-1, 0}},
};
// End of reference cases spzsrghmpz.

// Reference cases, generated: set vzgyyygqgt, 1 case. Do not edit by hand.
enum WideFreezeBuffer : int8_t {
    wide_freeze_shot,
    wide_freeze_weapon,
    wide_freeze_units,
    wide_freeze_definition,
    wide_freeze_game,
    wide_freeze_plots,
    wide_freeze_mission,
    wide_freeze_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WideFreezeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WideFreezeCase {
    const char* name{};
    WideFreezeRef projectile{};
    WideFreezeRef shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    WideFreezeRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    WideFreezeRef units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    WideFreezeRef units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    WideFreezeRef game_first{};
    WideFreezeRef game_last{};
    uint32_t game_last_value{};
    WideFreezeRef game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    WideFreezeRef game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint16_t plots_feature{};
    uint32_t runtime_seed{};
    WideFreezeRef match{};
    /// Index into wide_freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wide_freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WideFreezeCase wide_freeze_cases[] = {
    {"wide",
     {wide_freeze_shot, 0},
     {wide_freeze_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     5u,
     {wide_freeze_units, 0},
     3u,
     6,
     8,
     17u,
     42u,
     -1,
     1u,
     {wide_freeze_game, 10036},
     8u,
     16777216u,
     1u,
     {3, 4, 5},
     {wide_freeze_definition, 0},
     2u,
     16777216u,
     18,
     {wide_freeze_units, 0},
     {wide_freeze_units, 312},
     939529016u,
     {wide_freeze_mission, 0},
     1,
     1,
     {wide_freeze_plots, 0},
     6u,
     1u,
     9u,
     3u,
     65535u,
     1u,
     {wide_freeze_game, 0},
     0,
     11,
     0,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WideFreezeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WideFreezeChange wide_freeze_changes[] = {
    {wide_freeze_shot, 4, 0x0b},
    {wide_freeze_shot, 8, 0x16},
    {wide_freeze_shot, 12, 0x21},
    {wide_freeze_shot, 128, 0x38},
    {wide_freeze_shot, 129, 0x13},
    {wide_freeze_shot, 131, 0x38},
    {wide_freeze_shot, 140, 0x06},
    {wide_freeze_units, 211, 0x01},
    {wide_freeze_runtime, 20, 0xc0},
    {wide_freeze_runtime, 21, 0xe2},
    {wide_freeze_runtime, 22, 0x29},
};

enum WideFreezeCalled : uint8_t {
    wide_freeze_calls_release,
    wide_freeze_calls_sound,
    wide_freeze_calls_level,
    wide_freeze_calls_state,
    wide_freeze_calls_take,
    wide_freeze_calls_hit,
    wide_freeze_calls_emit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WideFreezeCall {
    WideFreezeCalled called{};
    uint8_t argument_count{};
    WideFreezeRef arguments[5]{};
    WideFreezeRef result{};
};

inline constexpr WideFreezeCall wide_freeze_calls[] = {
    {wide_freeze_calls_release, 1, {{wide_freeze_shot, 0}}, {-1, 0}},
    {wide_freeze_calls_sound, 3, {{-1, 42}, {-1, 4}, {wide_freeze_shot, 4}}, {-1, 0}},
    {wide_freeze_calls_level, 1, {{wide_freeze_units, 312}}, {-1, 0}},
    {wide_freeze_calls_state, 0, {}, {wide_freeze_runtime, 0}},
    {wide_freeze_calls_hit,
     5,
     {{wide_freeze_units, 0}, {wide_freeze_units, 312}, {-1, 1}, {-1, 15}, {-1, 0}},
     {-1, 0}},
    {wide_freeze_calls_emit, 3, {{wide_freeze_units, 416}, {-1, 6}, {-1, 8}}, {-1, 0}},
};
// End of reference cases vzgyyygqgt.

// Reference cases, generated: set hvjqrpwshh, 1 case. Do not edit by hand.
enum WideMindBuffer : int8_t {
    wide_mind_shot,
    wide_mind_weapon,
    wide_mind_units,
    wide_mind_definition,
    wide_mind_game,
    wide_mind_plots,
    wide_mind_mission,
    wide_mind_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WideMindRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WideMindCase {
    const char* name{};
    WideMindRef projectile{};
    WideMindRef shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    WideMindRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    WideMindRef units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    WideMindRef units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    WideMindRef game_first{};
    WideMindRef game_last{};
    uint32_t game_last_value{};
    WideMindRef game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    WideMindRef game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint16_t plots_feature{};
    uint32_t runtime_seed{};
    WideMindRef match{};
    /// Index into wide_mind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wide_mind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WideMindCase wide_mind_cases[] = {
    {"wide",
     {wide_mind_shot, 0},
     {wide_mind_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     5u,
     {wide_mind_units, 0},
     3u,
     6,
     8,
     17u,
     42u,
     -1,
     1u,
     {wide_mind_game, 10036},
     8u,
     16777216u,
     1u,
     {3, 4, 5},
     {wide_mind_definition, 0},
     2u,
     16777216u,
     18,
     {wide_mind_units, 0},
     {wide_mind_units, 312},
     939529016u,
     {wide_mind_mission, 0},
     1,
     1,
     {wide_mind_plots, 0},
     6u,
     1u,
     9u,
     3u,
     65535u,
     1u,
     {wide_mind_game, 0},
     0,
     11,
     0,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WideMindChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WideMindChange wide_mind_changes[] = {
    {wide_mind_shot, 4, 0x0b},
    {wide_mind_shot, 8, 0x16},
    {wide_mind_shot, 12, 0x21},
    {wide_mind_shot, 128, 0x38},
    {wide_mind_shot, 129, 0x13},
    {wide_mind_shot, 131, 0x38},
    {wide_mind_shot, 140, 0x06},
    {wide_mind_units, 211, 0x01},
    {wide_mind_runtime, 20, 0xc0},
    {wide_mind_runtime, 21, 0xe2},
    {wide_mind_runtime, 22, 0x29},
};

enum WideMindCalled : uint8_t {
    wide_mind_calls_release,
    wide_mind_calls_sound,
    wide_mind_calls_level,
    wide_mind_calls_state,
    wide_mind_calls_take,
    wide_mind_calls_hit,
    wide_mind_calls_emit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WideMindCall {
    WideMindCalled called{};
    uint8_t argument_count{};
    WideMindRef arguments[3]{};
    WideMindRef result{};
};

inline constexpr WideMindCall wide_mind_calls[] = {
    {wide_mind_calls_release, 1, {{wide_mind_shot, 0}}, {-1, 0}},
    {wide_mind_calls_sound, 3, {{-1, 42}, {-1, 4}, {wide_mind_shot, 4}}, {-1, 0}},
    {wide_mind_calls_level, 1, {{wide_mind_units, 312}}, {-1, 0}},
    {wide_mind_calls_state, 0, {}, {wide_mind_runtime, 0}},
    {wide_mind_calls_take, 3, {{wide_mind_units, 312}, {wide_mind_game, 10036}, {-1, 0}}, {-1, 0}},
    {wide_mind_calls_emit, 3, {{wide_mind_units, 416}, {-1, 6}, {-1, 8}}, {-1, 0}},
};
// End of reference cases hvjqrpwshh.

// Reference cases, generated: set ggvzwygshs, 1 case. Do not edit by hand.
enum WideStoneBuffer : int8_t {
    wide_stone_shot,
    wide_stone_weapon,
    wide_stone_units,
    wide_stone_definition,
    wide_stone_game,
    wide_stone_plots,
    wide_stone_mission,
    wide_stone_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WideStoneRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WideStoneCase {
    const char* name{};
    WideStoneRef projectile{};
    WideStoneRef shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    WideStoneRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    WideStoneRef units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    WideStoneRef units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    WideStoneRef game_first{};
    WideStoneRef game_last{};
    uint32_t game_last_value{};
    WideStoneRef game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    WideStoneRef game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint16_t plots_feature{};
    uint32_t runtime_seed{};
    WideStoneRef match{};
    /// Index into wide_stone_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wide_stone_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WideStoneCase wide_stone_cases[] = {
    {"wide",
     {wide_stone_shot, 0},
     {wide_stone_weapon, 0},
     {1, 2, 3},
     {10, 20, 30},
     5u,
     {wide_stone_units, 0},
     3u,
     6,
     8,
     17u,
     42u,
     -1,
     1u,
     {wide_stone_game, 10036},
     8u,
     16777216u,
     1u,
     {3, 4, 5},
     {wide_stone_definition, 0},
     2u,
     16777216u,
     18,
     {wide_stone_units, 0},
     {wide_stone_units, 312},
     939529016u,
     {wide_stone_mission, 0},
     1,
     1,
     {wide_stone_plots, 0},
     6u,
     1u,
     9u,
     3u,
     65535u,
     1u,
     {wide_stone_game, 0},
     0,
     11,
     0,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WideStoneChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WideStoneChange wide_stone_changes[] = {
    {wide_stone_shot, 4, 0x0b},
    {wide_stone_shot, 8, 0x16},
    {wide_stone_shot, 12, 0x21},
    {wide_stone_shot, 128, 0x38},
    {wide_stone_shot, 129, 0x13},
    {wide_stone_shot, 131, 0x38},
    {wide_stone_shot, 140, 0x06},
    {wide_stone_units, 211, 0x01},
    {wide_stone_runtime, 20, 0xc0},
    {wide_stone_runtime, 21, 0xe2},
    {wide_stone_runtime, 22, 0x29},
};

enum WideStoneCalled : uint8_t {
    wide_stone_calls_release,
    wide_stone_calls_sound,
    wide_stone_calls_level,
    wide_stone_calls_state,
    wide_stone_calls_take,
    wide_stone_calls_hit,
    wide_stone_calls_emit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WideStoneCall {
    WideStoneCalled called{};
    uint8_t argument_count{};
    WideStoneRef arguments[5]{};
    WideStoneRef result{};
};

inline constexpr WideStoneCall wide_stone_calls[] = {
    {wide_stone_calls_release, 1, {{wide_stone_shot, 0}}, {-1, 0}},
    {wide_stone_calls_sound, 3, {{-1, 42}, {-1, 4}, {wide_stone_shot, 4}}, {-1, 0}},
    {wide_stone_calls_level, 1, {{wide_stone_units, 312}}, {-1, 0}},
    {wide_stone_calls_state, 0, {}, {wide_stone_runtime, 0}},
    {wide_stone_calls_hit,
     5,
     {{wide_stone_units, 0}, {wide_stone_units, 312}, {-1, 1}, {-1, 14}, {-1, 0}},
     {-1, 0}},
    {wide_stone_calls_emit, 3, {{wide_stone_units, 416}, {-1, 6}, {-1, 8}}, {-1, 0}},
};
// End of reference cases ggvzwygshs.

// Each flight uses a real cell. At the area boundary the first recording
// stops at the area walk. The second follows its one unit through scoring.
template <typename Cases, typename Changes, typename Calls, typename Step>
void check_landing(const Cases& cases, const Changes& changes, const Calls& calls, Step advance) {
    for (const auto& row : cases) {
        World world;
        bind(world);
        auto& game = *world.game;
        game.map_tiles_x = row.game_width;
        game.map_tiles_y = row.game_height;
        game.sim_tick = row.game_tick;
        world.plot.air_unit = row.plots_air;
        world.plot.high_height = row.plots_high;
        world.plot.low_height = row.plots_low;
        if constexpr (requires { row.plots_feature; }) {
            world.plot.feature = row.plots_feature;
            world.visit_wide_unit = true;
        }
        world.env.plots = {&world.plot, 1};
        world.env.calls.plot_at = nullptr;
        world.random_state = row.runtime_seed;
        auto& owner = world.units[0];
        auto& unit = world.units[1];
        owner.flags = row.units_owner_flags;
        owner.dirty_bits = row.units_dirty;
        owner.seat_byte = row.shot_seat;
        unit.flags = row.units_flags;
        unit.motion = row.units_motion;
        unit.pos_x = row.units_xyz[0];
        unit.pos_y = row.units_xyz[1];
        unit.pos_z = row.units_xyz[2];
        unit.seat_byte = row.units_seat;
        world.defs[1].extent_or_model = row.definition_top;
        auto& weapon = world.weapons[1];
        weapon.area_of_effect = row.weapon_area;
        weapon.velocity_divisor = row.weapon_velocity;
        weapon.sound_hit = row.weapon_sound;
        weapon.sound_hit_class = static_cast<uint32_t>(row.weapon_hit_class);
        weapon.explosion_class = row.weapon_picture;
        weapon.lightmap = row.weapon_extra;
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.live_x = row.shot_live[0];
        shot.live_y = row.shot_live[1];
        shot.live_z = row.shot_live[2];
        shot.step_component_a = row.shot_delta[0];
        shot.step_y = row.shot_delta[1];
        shot.step_component_b = row.shot_delta[2];
        shot.owner = combat::ref_of(world.env.units, &owner);
        shot.owner_byte = row.shot_seat;
        shot.ready_tick = row.shot_ready;

        auto expected = shot;
        auto expected_owner = owner;
        const auto before = unit;
        uint32_t seed = row.runtime_seed;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            if (change.buffer == row.projectile.buffer) {
                OA_CHECK(change.offset < sizeof expected);
                if (change.offset < sizeof expected)
                    reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
            } else if (change.buffer == row.shot_owner.buffer) {
                OA_CHECK(change.offset < sizeof expected_owner);
                if (change.offset < sizeof expected_owner)
                    reinterpret_cast<unsigned char*>(&expected_owner)[change.offset] = change.value;
            } else {
                const auto offset = change.offset - 20u;
                OA_CHECK(change.buffer == land_mind_runtime && offset < sizeof seed);
                if (offset < sizeof seed)
                    reinterpret_cast<unsigned char*>(&seed)[offset] = change.value;
            }
        }
        OA_CHECK(expected.hit_unit == row.game_last_value);
        expected.hit_unit = combat::ref_of(world.env.units, &unit);
        advance(shot, world.env);
        OA_CHECK(std::memcmp(&shot, &expected, sizeof shot) == 0);
        OA_CHECK(std::memcmp(&owner, &expected_owner, sizeof owner) == 0);
        OA_CHECK(std::memcmp(&unit, &before, sizeof unit) == 0);
        OA_CHECK(world.random_state == seed);
        OA_CHECK(world.plot_calls == 0 && world.step_count == 0);
        OA_CHECK(world.flight_calls.size() == 1 && world.flight_calls[0].shot == &shot);
        OA_CHECK(
            world.wide_shot ==
            (world.visit_wide_unit || std::strcmp(row.name, "wide") == 0 ? &shot : nullptr)
        );

        // The runtime state read is internal to the shared generator.
        std::size_t seen = 0;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = calls[row.first_call + i];
            const auto& args = call.arguments;
            const auto action = static_cast<unsigned>(call.called);
            if (action == land_mind_calls_state) {
                OA_CHECK(call.result.buffer == land_mind_runtime);
                continue;
            }
            OA_CHECK(seen < world.roll_calls.size());
            if (seen >= world.roll_calls.size())
                break;
            const auto actual = world.roll_calls[seen++];
            switch (action) {
            case land_mind_calls_release:
                OA_CHECK(
                    actual.action == RollAction::release && args[0].buffer == row.projectile.buffer
                );
                break;
            case land_mind_calls_sound:
                OA_CHECK(
                    actual.action == RollAction::sound && world.sound == args[0].offset &&
                    world.channel == args[1].offset
                );
                OA_CHECK(args[2].buffer == row.projectile.buffer && args[2].offset == 4);
                OA_CHECK(
                    world.sound_position.x == expected.live_x &&
                    world.sound_position.y == expected.live_y &&
                    world.sound_position.z == expected.live_z
                );
                break;
            case land_stone_calls_class_sound:
                if constexpr (sizeof args / sizeof args[0] >= 4) {
                    OA_CHECK(
                        actual.action == RollAction::class_sound &&
                        world.sound_class == args[0].offset && world.channel == args[2].offset
                    );
                    OA_CHECK(
                        args[1].buffer == row.units_def.buffer &&
                        args[1].offset == offsetof(oa::kingdoms::KingdomsUnitDef, body_type)
                    );
                    OA_CHECK(args[3].buffer == row.projectile.buffer && args[3].offset == 4);
                    OA_CHECK(
                        world.sound_position.x == expected.live_x &&
                        world.sound_position.y == expected.live_y &&
                        world.sound_position.z == expected.live_z
                    );
                } else {
                    OA_CHECK(false);
                }
                break;
            case land_mind_calls_wide:
                OA_CHECK(
                    actual.action == RollAction::wide && args[0].buffer == row.projectile.buffer &&
                    args[1].buffer == -3
                );
                break;
            case land_mind_calls_level:
                OA_CHECK(
                    actual.action == RollAction::level && world.level_unit == &unit &&
                    actual.random_state == row.runtime_seed
                );
                OA_CHECK(
                    args[0].offset == row.game_last.offset && world.level == call.result.offset
                );
                break;
            case land_mind_calls_take:
                OA_CHECK(
                    actual.action == RollAction::take && world.take_unit == &unit &&
                    actual.random_state == seed
                );
                OA_CHECK(
                    world.take_seat == &game.players[row.shot_seat] &&
                    world.take_mode == args[2].offset
                );
                OA_CHECK(
                    args[0].offset == row.game_last.offset &&
                    args[1].offset == row.units_player.offset
                );
                break;
            case land_mind_calls_hit:
                if constexpr (sizeof args / sizeof args[0] == 5) {
                    OA_CHECK(
                        actual.action == RollAction::hit && world.hit_owner == &owner &&
                        world.hit_victim == &unit && actual.random_state == seed
                    );
                    OA_CHECK(
                        args[0].offset == row.shot_owner.offset &&
                        args[1].offset == row.game_last.offset
                    );
                    OA_CHECK(
                        world.hit_damage == args[2].offset && world.hit_kind == args[3].offset &&
                        world.hit_heading == args[4].offset
                    );
                } else {
                    OA_CHECK(false);
                }
                break;
            case land_mind_calls_emit:
                OA_CHECK(
                    actual.action == RollAction::emit && actual.random_state == seed &&
                    world.emits.size() == 1
                );
                if (!world.emits.empty()) {
                    const auto& effect = world.emits.front();
                    OA_CHECK(
                        effect.x == unit.pos_x && effect.y == unit.pos_y && effect.z == unit.pos_z
                    );
                    OA_CHECK(effect.kind == args[1].offset && effect.extra == args[2].offset);
                }
                break;
            default:
                OA_CHECK(false);
            }
        }
        OA_CHECK(seen == world.roll_calls.size());
    }
}

void check_recorded_special_shots() {
    check_landing(
        land_mind_cases, land_mind_changes, land_mind_calls, combat::sim_step_convert_shot
    );
    check_landing(
        land_stone_cases, land_stone_changes, land_stone_calls, combat::sim_step_kind14_shot
    );
    check_landing(
        land_freeze_cases, land_freeze_changes, land_freeze_calls, combat::sim_step_kind15_shot
    );
    check_landing(
        wide_mind_cases, wide_mind_changes, wide_mind_calls, combat::sim_step_convert_shot
    );
    check_landing(
        wide_stone_cases, wide_stone_changes, wide_stone_calls, combat::sim_step_kind14_shot
    );
    check_landing(
        wide_freeze_cases, wide_freeze_changes, wide_freeze_calls, combat::sim_step_kind15_shot
    );
    using namespace oa::kingdoms::sim::combat;
    check_flight(fly_mind_cases, fly_mind_changes, fly_mind_calls, sim_step_convert_shot);
    check_flight(fly_stone_cases, fly_stone_changes, fly_stone_calls, sim_step_kind14_shot);
    check_flight(fly_freeze_cases, fly_freeze_changes, fly_freeze_calls, sim_step_kind15_shot);
    check_rolls(roll_mind_cases, roll_mind_changes, roll_mind_calls, sim_roll_convert_target);
    check_rolls(roll_stone_cases, roll_stone_changes, roll_stone_calls, sim_roll_kind14_damage);
    check_rolls(roll_freeze_cases, roll_freeze_changes, roll_freeze_calls, sim_roll_kind15_damage);
}

void check_apply() {
    World world;
    bind(world);
    oa::kingdoms::KingdomsShot shot{};
    shot.owner_byte = 1;
    shot.weapon = 1;
    world.weapons[1].explosion_class = 6;
    world.weapons[1].lightmap = 8;
    world.units[1].pos_x = 3;
    world.units[1].pos_y = 4;
    world.units[1].pos_z = 5;
    world.level = 0;
    world.random_state = 1;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, nullptr, 1.f, world.env) == 0
    );
    world.units[1].seat_byte = 1;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.units[1].seat_byte = 2;
    world.units[1].motion = 0;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind14_damage(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.units[1].motion = 1;
    world.defs[1].capability_flags = OA_KINGDOMS_CAP_COMMANDER;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind15_damage(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.defs[1].capability_flags = 0;
    world.defs[1].special_flags = OA_KINGDOMS_SPECIAL_CANT_STONE;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind14_damage(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        2
    );
    world.defs[1].special_flags = OA_KINGDOMS_SPECIAL_CANT_FREEZE;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind15_damage(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.defs[1].special_flags = 0;
    world.units[1].build_remaining = 1.f;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind14_damage(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.units[1].build_remaining = 0.f;
    world.units[1].carrier = 4;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.random_state = 1;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind14_damage(shot, &world.units[1], 1.f, world.env) ==
        2
    );
    OA_CHECK(world.hit_damage == 1 && world.hit_kind == 14 && world.hit_heading == 0);
    world.units[1].carrier = 0;
    world.defs[1].capability_flags = OA_KINGDOMS_CAP_CANT_CAPTURE;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.defs[1].capability_flags = 0;
    world.random_state = 8016;
    world.take_count = 0;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        1
    );
    OA_CHECK(world.take_count == 0);
    world.random_state = 7916;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind15_damage(shot, &world.units[1], 1.f, world.env) ==
        2
    );
    OA_CHECK(world.hit_kind == 15);
    world.level = 100;
    world.random_state = 9923;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        1
    );
    world.level = 0;
    world.random_state = 88;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(
            shot, &world.units[1], 0.02f, world.env
        ) == 2
    );
    world.random_state = 20694252;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind14_damage(
            shot, &world.units[1], 0.425f, world.env
        ) == 2
    );
    OA_CHECK(world.emits.back().kind == 6 && world.emits.back().extra == 8);
    OA_CHECK(world.emits.back().x == 3 && world.emits.back().y == 4 && world.emits.back().z == 5);
}

void check_missing_calls() {
#ifndef _WIN32
    uint8_t flag = 0;
    EffectLabels labels{{"command", "fire", "joy", "frozen", nullptr}, 5};
    expect_abort("command_token", [&] { combat::sim_command_bluefire_reload(labels, flag); });
    labels.entry[1] = nullptr;
    expect_abort("command_token", [&] { combat::sim_command_bluefire_reload(labels, flag); });
    World world;
    bind(world);
    world.units[1].flags = OA_KINGDOMS_UNIT_ARMED;
    oa::kingdoms::sim::orders::OrderPiece piece{};
    world.env.calls.fire_armed = nullptr;
    expect_abort("fire_armed", [&] {
        combat::sim_order_weapon_wait(world.units[1], piece, 0, world.env);
    });
    world.env.calls.fire_armed = on_fire_armed;
    expect_abort("sim_tick", [&] {
        world.env.game = nullptr;
        combat::sim_order_weapon_wait(world.units[1], piece, 0, world.env);
    });
    expect_abort("walk", [&] {
        combat::sim_experience_at_least_one(world.units[1], world.units[1], 1, world.env);
    });
    world.env.calls.experience_scale = nullptr;
    expect_abort("experience_scale", [&] {
        oa::kingdoms::sim::combat::sim_experience_at_least_one(
            world.units[1], world.units[1], 1, world.env
        );
    });
    world.env.calls.emit_burst = nullptr;
    SpreadSource source{};
    expect_abort("emit_burst", [&] {
        oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 0, 0, world.env);
    });
    world.env.damage_scatter = 1;
    world.env.calls.weapon_damage = nullptr;
    oa::kingdoms::KingdomsShot shot{};
    shot.weapon = 1;
    expect_abort("weapon_damage", [&] {
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    });
    world.env.calls.weapon_damage = on_damage;
    expect_abort("damage_scale", [&] {
        world.env.damage_scale = nullptr;
        combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    });
    expect_abort("shot_pool", [&] {
        world.env.pool = nullptr;
        combat::sim_probe_shot_cell(shot, world.env);
    });
    expect_abort("game", [&] {
        world.env.game = nullptr;
        combat::sim_probe_shot_cell(shot, world.env);
    });
    expect_abort("features", [&] {
        world.env.features = nullptr;
        combat::sim_probe_shot_cell(shot, world.env);
    });
    expect_abort("sim_tick", [&] {
        prepare_shot(world, shot);
        world.env.calls.plot_at = [](void* context, const int32_t*) -> const MapPlot* {
            from(context).env.game = nullptr;
            return nullptr;
        };
        combat::sim_step_kind15_shot(shot, world.env);
    });
    world.env.calls.plot_at = nullptr;
    expect_abort("plot_at", [&] {
        oa::kingdoms::sim::combat::sim_probe_shot_cell(shot, world.env);
    });
    world.env.pool = nullptr;
    expect_abort("shot_pool", [&] { oa::kingdoms::sim::combat::sim_compact_shots(world.env); });
    world.env.pool = &world.pool;
    expect_abort("release_attachment", [&] {
        shot.object_a = static_cast<oa_ref32>(retire_shot_cases[0].shots_a.offset);
        combat::render_release_focus_object(shot, world.env);
    });
    expect_abort("render_destroy_effect", [&] {
        shot.effect = static_cast<oa_ref32>(retire_shot_cases[0].shots_effect.offset);
        combat::render_release_focus_object(shot, world.env);
    });
    world.env.calls.run_script = nullptr;
    expect_abort("run_script", [&] {
        oa::kingdoms::sim::combat::sim_init_weapon_slots(world.units[1], world.env);
    });
    world.units[1].flags = 0;
    shot.owner = 2;
    shot.ready_tick = 9;
    world.game->sim_tick = 1;
    world.env.calls.release_shot = nullptr;
    expect_abort("release_shot", [&] {
        oa::kingdoms::sim::combat::sim_step_convert_shot(shot, world.env);
    });
    world.env.calls.veteran_level = nullptr;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.units[1].motion = 1;
    world.units[1].seat_byte = 2;
    shot.owner_byte = 1;
    expect_abort("veteran_level", [&] {
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env);
    });
    world.env.calls.run_script = on_script;
    world.env.calls.after_fire = nullptr;
    world.weapons[1].flags = 0;
    oa::kingdoms::KingdomsWeaponSlot slot{};
    slot.weapon = 1;
    expect_abort("after_fire", [&] {
        oa::kingdoms::sim::combat::sim_start_fire_weapon(world.units[1], slot, world.env);
    });
    oa::kingdoms::sim::combat::sim_alloc_weapon_array(world.pool);
    world.env.calls.on_spawn = nullptr;
    ProjectileNotice notice{};
    notice.weapon_index = 0;
    world.units[1].weapons[0].weapon = 1;
    expect_abort("on_spawn", [&] {
        oa::kingdoms::sim::combat::sim_spawn_shot(1, world.units[1], notice, world.env);
    });
    world.weapons[1].flags = OA_KINGDOMS_WEAPON_SMOKE_TRAIL;
    world.game->sim_tick = 1;
    shot.smoke_due = 0;
    shot.weapon = 1;
    world.env.calls.emit_smoke = nullptr;
    expect_abort("emit_smoke", [&] {
        oa::kingdoms::sim::combat::sim_pulse_weapon_effect(shot, world.env);
    });
#endif
}

// Reference cases, generated: set yqykkxprrg, 6 cases. Do not edit by hand.
enum SpellRangeBuffer : int8_t { spell_range_caster, spell_range_spells };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpellRangeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpellRangeCase {
    SpellRangeRef unit{};
    uint32_t slot{};
    SpellRangeRef caster_spell0{};
    SpellRangeRef caster_spell1{};
    SpellRangeRef caster_spell2{};
    int32_t spells_range0{};
    int32_t spells_range1{};
    int32_t spells_range2{};
    int32_t result{};
};

inline constexpr SpellRangeCase spell_range_cases[] = {
    {{spell_range_caster, 0},
     0u,
     {spell_range_spells, 216},
     {spell_range_spells, 432},
     {spell_range_spells, 0},
     320,
     163840,
     2147483647,
     163840},
    {{spell_range_caster, 0},
     1u,
     {spell_range_spells, 216},
     {spell_range_spells, 432},
     {spell_range_spells, 0},
     320,
     163840,
     2147483647,
     2147483647},
    {{spell_range_caster, 0},
     2u,
     {spell_range_spells, 216},
     {spell_range_spells, 432},
     {spell_range_spells, 0},
     320,
     163840,
     2147483647,
     320},
    {{spell_range_caster, 0},
     256u,
     {spell_range_spells, 432},
     {spell_range_spells, 0},
     {spell_range_spells, 216},
     320,
     163840,
     2147483647,
     2147483647},
    {{spell_range_caster, 0},
     1192961u,
     {spell_range_spells, 432},
     {spell_range_spells, 0},
     {spell_range_spells, 216},
     320,
     163840,
     2147483647,
     320},
    {{spell_range_caster, 0},
     4294967042u,
     {spell_range_spells, 432},
     {spell_range_spells, 0},
     {spell_range_spells, 216},
     320,
     163840,
     2147483647,
     163840},
};
// End of reference cases yqykkxprrg.

// Reference cases, generated: set mtjzjthnxy, 6 cases. Do not edit by hand.
enum SpellMinimumBuffer : int8_t { spell_minimum_caster, spell_minimum_spells };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpellMinimumRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpellMinimumCase {
    SpellMinimumRef unit{};
    uint32_t slot{};
    SpellMinimumRef caster_spell0{};
    SpellMinimumRef caster_spell1{};
    SpellMinimumRef caster_spell2{};
    int32_t spells_range0{};
    int32_t spells_range1{};
    int32_t spells_range2{};
    int32_t result{};
};

inline constexpr SpellMinimumCase spell_minimum_cases[] = {
    {{spell_minimum_caster, 0},
     0u,
     {spell_minimum_spells, 216},
     {spell_minimum_spells, 432},
     {spell_minimum_spells, 0},
     0,
     125,
     -17,
     125},
    {{spell_minimum_caster, 0},
     1u,
     {spell_minimum_spells, 216},
     {spell_minimum_spells, 432},
     {spell_minimum_spells, 0},
     0,
     125,
     -17,
     -17},
    {{spell_minimum_caster, 0},
     2u,
     {spell_minimum_spells, 216},
     {spell_minimum_spells, 432},
     {spell_minimum_spells, 0},
     0,
     125,
     -17,
     0},
    {{spell_minimum_caster, 0},
     256u,
     {spell_minimum_spells, 432},
     {spell_minimum_spells, 0},
     {spell_minimum_spells, 216},
     0,
     125,
     -17,
     -17},
    {{spell_minimum_caster, 0},
     1192961u,
     {spell_minimum_spells, 432},
     {spell_minimum_spells, 0},
     {spell_minimum_spells, 216},
     0,
     125,
     -17,
     0},
    {{spell_minimum_caster, 0},
     4294967042u,
     {spell_minimum_spells, 432},
     {spell_minimum_spells, 0},
     {spell_minimum_spells, 216},
     0,
     125,
     -17,
     125},
};
// End of reference cases mtjzjthnxy.

void check_spell_range(
    const auto& cases,
    int8_t buffer,
    oa::kingdoms::sim::combat::SpellRange bound,
    int32_t oa::kingdoms::KingdomsWeapon::* field
) {
    using oa::kingdoms::KingdomsUnit;
    using oa::kingdoms::KingdomsWeapon;
    for (const auto& c : cases) {
        KingdomsWeapon spells[4]{};
        spells[1].*field = c.spells_range0;
        spells[2].*field = c.spells_range1;
        spells[3].*field = c.spells_range2;
        KingdomsUnit caster{};
        const decltype(c.caster_spell0) slots[] = {
            c.caster_spell0, c.caster_spell1, c.caster_spell2
        };
        for (size_t i = 0; i < std::size(slots); ++i) {
            OA_CHECK(slots[i].buffer == buffer);
            caster.weapons[i].weapon =
                1 + static_cast<oa_ref32>(slots[i].offset) / sizeof(KingdomsWeapon);
        }
        const WeaponTable table{spells, 4};
        OA_CHECK(
            oa::kingdoms::sim::combat::sim_spell_range(table, caster, c.slot, bound) == c.result
        );
    }
}

} // namespace

int main() {
    using oa::kingdoms::sim::combat::SpellRange;
    using oa::kingdoms::KingdomsWeapon;
    check_spell_range(
        spell_range_cases, spell_range_spells, SpellRange::maximum, &KingdomsWeapon::range
    );
    check_spell_range(
        spell_minimum_cases, spell_minimum_spells, SpellRange::minimum, &KingdomsWeapon::min_range
    );
    check_mark();
    check_range();
    check_claim_and_clear();
    for (const auto& row : retire_shot_cases) {
        check_retirement(row, false);
        check_retirement(row, true);
    }
    check_compact();
    check_arm_and_labels();
    check_veteran();
    check_spread();
    check_spread_trace();
    check_scatter_owner();
    check_scatter();
    check_attach();
    check_switch();
    check_fire();
    check_spawn();
    check_projectile();
    check_smoke();
    check_shot_impact();
    check_steps_and_handlers();
    check_recorded_special_shots();
    check_apply();
    check_missing_calls();
    return oa::test::check_exit_status();
}

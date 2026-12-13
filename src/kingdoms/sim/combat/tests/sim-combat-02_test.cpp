// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Claiming a shot, firing it, and stepping a mind, stone or freeze shot.
// Expected numbers are written out in full.

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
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

struct EmitAt {
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;
    int32_t kind = 0;
    int32_t extra = 0;
};

struct World {
    std::vector<oa::kingdoms::KingdomsUnit> units;
    std::vector<oa::kingdoms::KingdomsUnitDef> defs;
    std::vector<oa::kingdoms::KingdomsWeapon> weapons;
    std::vector<oa::kingdoms::KingdomsFeature> features;
    ShotPool pool;
    std::unique_ptr<oa::kingdoms::KingdomsGame> game = std::make_unique<oa::kingdoms::KingdomsGame>();
    uint32_t random_state = 1;
    uint32_t draw_state = 1;
    DamageScale damage_scale{};
    ShotEnv env{};
    MapPlot plot{};
    bool off_map = false;
    bool shrink_steps = false;
    int32_t spread_xyz[3] = {9, 8, 7};
    int32_t* spread_return = nullptr;
    int fire_armed_count = 0;
    int32_t arm_delay = -1;
    int label_calls = 0;
    int32_t label_index = -1;
    const char* label_fallback = nullptr;
    bool generous_labels = false;
    float experience = 1.f;
    int32_t level = 0;
    const char* script_name = nullptr;
    int32_t script_integer = -1;
    oa_ref32 script_ref = 0;
    int32_t after_slot = -1;
    int32_t damage_value = 0;
    int hit_count = 0;
    int32_t hit_damage = 0;
    int32_t hit_kind = 0;
    int32_t hit_heading = 0;
    bool hit_owner_null = false;
    std::vector<EmitAt> emits;
    int smoke_count = 0;
    int spawn_count = 0;
    oa_ref32 spawn_behavior = 0;
    uint8_t hits_byte = 0;
    int32_t blocks = 1;
    int plot_calls = 0;
    int release_count = 0;
    int dispatch_count = 0;
    int32_t dispatch_mode = -1;
    int32_t dispatch_extra = -1;
    oa::kingdoms::sim::combat::ShotHandler dispatch_handler = nullptr;
    bool dispatch_hit_null = false;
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

void on_fire_armed(void* context, oa::kingdoms::KingdomsUnit&) {
    ++from(context).fire_armed_count;
}

void on_arm_deadline(void* context, void*, int32_t delay) {
    from(context).arm_delay = delay;
}

const char* on_label(void* context, const EffectLabels&, int32_t index, const char* fallback) {
    World& world = from(context);
    ++world.label_calls;
    world.label_index = index;
    world.label_fallback = fallback;
    static const char* words[] = {"fire", "joy", "frozen", "bluefire", "reloadtime"};
    if (world.generous_labels && index >= 1 && index <= 5)
        return words[index - 1];
    if (index < 0 || index >= 5)
        return fallback;
    return words[index - 1];
}

float on_experience(void* context, const oa::kingdoms::KingdomsUnit&) {
    return from(context).experience;
}

int32_t on_level(void* context, const oa::kingdoms::KingdomsUnit&) {
    return from(context).level;
}

void on_script(
    void* context, oa_ref32 script, const char* name, int32_t, int32_t, int32_t, int32_t integer,
    int32_t, int32_t, int32_t
) {
    World& world = from(context);
    world.script_ref = script;
    world.script_name = name;
    world.script_integer = integer;
}

void on_after(void* context, oa::kingdoms::KingdomsUnit&, int32_t slot_index) {
    from(context).after_slot = slot_index;
}

int32_t on_damage(void* context, const oa::kingdoms::KingdomsWeapon&, const oa::kingdoms::KingdomsUnit&) {
    return from(context).damage_value;
}

void on_hit(
    void* context, oa::kingdoms::KingdomsUnit* owner, oa::kingdoms::KingdomsUnit&, int32_t damage,
    int32_t kind, int32_t heading
) {
    World& world = from(context);
    ++world.hit_count;
    world.hit_owner_null = owner == nullptr;
    world.hit_damage = damage;
    world.hit_kind = kind;
    world.hit_heading = heading;
}

void on_smoke(void* context, int32_t*, int32_t) {
    ++from(context).smoke_count;
}

void on_emit_at(void* context, const int32_t* position, int32_t kind, int32_t extra) {
    EmitAt row;
    row.x = position[0];
    row.y = position[1];
    row.z = position[2];
    row.kind = kind;
    row.extra = extra;
    from(context).emits.push_back(row);
}

void on_spawn(
    void* context, oa_ref32 behavior, oa::kingdoms::KingdomsShot&, oa::kingdoms::KingdomsUnit&,
    oa::kingdoms::KingdomsWeaponSlot&
) {
    World& world = from(context);
    ++world.spawn_count;
    world.spawn_behavior = behavior;
}

uint8_t on_hits(void* context, oa_ref32) {
    return from(context).hits_byte;
}

int32_t on_blocks(void* context, const oa::kingdoms::KingdomsUnit&, const int32_t*) {
    return from(context).blocks;
}

const MapPlot* on_plot(void* context, const int32_t*) {
    World& world = from(context);
    ++world.plot_calls;
    if (world.shrink_steps && !world.weapons.empty())
        world.weapons[1].velocity_divisor = 0;
    if (world.off_map)
        return nullptr;
    return &world.plot;
}

void on_release(void* context, oa::kingdoms::KingdomsShot&) {
    ++from(context).release_count;
}

void on_dispatch(
    void* context, oa::kingdoms::KingdomsShot&, oa::kingdoms::KingdomsUnit* hit, int32_t mode,
    int32_t extra, oa::kingdoms::sim::combat::ShotHandler handler
) {
    World& world = from(context);
    ++world.dispatch_count;
    world.dispatch_hit_null = hit == nullptr;
    world.dispatch_mode = mode;
    world.dispatch_extra = extra;
    world.dispatch_handler = handler;
}

void on_start(void* context, uint8_t*, oa_ref32, int32_t) {
    ++from(context).start_count;
}

void on_step_art(void* context, uint8_t*) {
    ++from(context).step_count;
}

int32_t* on_spread(void* context, int32_t out[3], oa_ref32, oa_ref32) {
    World& world = from(context);
    ++world.spread_calls;
    out[0] = world.spread_xyz[0];
    out[1] = world.spread_xyz[1];
    out[2] = world.spread_xyz[2];
    return world.spread_return != nullptr ? world.spread_return : out;
}

void on_burst(void* context, const SpreadBurst& burst) {
    World& world = from(context);
    ++world.burst_count;
    world.burst = burst;
}

void on_take(void* context, oa::kingdoms::KingdomsUnit&, oa::kingdoms::KingdomsPlayer&, int32_t) {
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
    world.env.calls.arm_deadline = on_arm_deadline;
    world.env.calls.experience_scale = on_experience;
    world.env.calls.veteran_level = on_level;
    world.env.calls.run_script = on_script;
    world.env.calls.after_fire = on_after;
    world.env.calls.weapon_damage = on_damage;
    world.env.calls.submit_hit = on_hit;
    world.env.calls.emit_smoke = on_smoke;
    world.env.calls.emit_at = on_emit_at;
    world.env.calls.on_spawn = on_spawn;
    world.env.calls.hits_unit = on_hits;
    world.env.calls.unit_blocks = on_blocks;
    world.env.calls.plot_at = on_plot;
    world.env.calls.release_shot = on_release;
    world.env.calls.dispatch_impact = on_dispatch;
    world.env.calls.start_art = on_start;
    world.env.calls.step_art = on_step_art;
    world.env.calls.spread_position = on_spread;
    world.env.calls.emit_burst = on_burst;
    world.env.calls.take_mind = on_take;
    world.env.calls.label_at = on_label;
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

void check_mark() {
    World world;
    bind(world);
    oa::kingdoms::KingdomsShot shot{};
    shot.owner = 2;
    world.units[1].dirty_bits = 1;
    OA_CHECK(oa::kingdoms::sim::combat::mark_weapon_bits(shot, 10, 4, world.env) == &world.units[1]);
    OA_CHECK(world.units[1].dirty_bits == 0x1000001u);
    world.units[1].dirty_bits = 0;
    shot.flags = 0;
    oa::kingdoms::sim::combat::mark_weapon_bits(shot, 8, 4, world.env);
    OA_CHECK(world.units[1].dirty_bits == 0x200000u);
    world.units[1].dirty_bits = 0;
    oa::kingdoms::sim::combat::mark_weapon_bits(shot, 0, 0, world.env);
    OA_CHECK(world.units[1].dirty_bits == 0x200000u);
    world.units[1].dirty_bits = 0;
    shot.flags = 4;
    oa::kingdoms::sim::combat::mark_weapon_bits(shot, 7, 4, world.env);
    OA_CHECK(world.units[1].dirty_bits == 0x400000u);
    world.units[1].dirty_bits = 0;
    shot.flags = 8;
    oa::kingdoms::sim::combat::mark_weapon_bits(shot, 7, 4, world.env);
    OA_CHECK(world.units[1].dirty_bits == 0x800000u);
    world.units[1].dirty_bits = 0;
    shot.flags = 12;
    oa::kingdoms::sim::combat::mark_weapon_bits(shot, 7, 4, world.env);
    OA_CHECK(world.units[1].dirty_bits == 0x800000u);
    world.units[1].dirty_bits = 0;
    shot.flags = 0;
    oa::kingdoms::sim::combat::mark_weapon_bits(shot, 100, 0, world.env);
    OA_CHECK(world.units[1].dirty_bits == 0x1000000u);
    world.units[1].dirty_bits = 0;
    oa::kingdoms::sim::combat::mark_weapon_bits(shot, -1, 1, world.env);
    OA_CHECK(world.units[1].dirty_bits == 0x200000u);
    shot.owner = 0;
    world.units[1].dirty_bits = 5;
    OA_CHECK(oa::kingdoms::sim::combat::mark_weapon_bits(shot, 10, 4, world.env) == nullptr);
    OA_CHECK(world.units[1].dirty_bits == 5u);
}

void check_range() {
    oa::kingdoms::KingdomsUnit unit{};
    oa::kingdoms::KingdomsUnit target{};
    oa::kingdoms::KingdomsWeapon weapon{};
    const int32_t cases[][6] = {
        {0, 0, 0, 0, 0, 1},
        {0, 0, 0, 0, 10, 1},
        {0, 0, 65536, 0, 1, 1},
        {0, 0, 65536, 0, 2, 1},
        {0, 0, 0x100000, 0, 16, 1},
        {100, 200, 100, 200, 5, 1},
        {0, 0, -65536, 65536, 2, 1},
        {0, 0, 0x7fffffff, 0, 100, 0},
        {0, 0, 0, 0, -1, 1},
    };
    for (const auto& row : cases) {
        unit.pos_x = row[0];
        unit.pos_z = row[1];
        const int32_t point[3] = {row[2], 99, row[3]};
        weapon.range = row[4];
        const int32_t got = oa::kingdoms::sim::combat::point_in_weapon_range(unit, point, weapon);
        OA_CHECK(got == row[5]);
        OA_CHECK(oa::kingdoms::sim::combat::point_in_dropped_range(unit, point, weapon) == row[5]);
    }
    const int32_t aimed[][8] = {
        {0, 0, 0, 0, 0, 0, 0, 1},
        {0, 0, 0, 0, 10, 0, 1, 1},
        {0, 0, 65536, 0, 1, 0, 1, 1},
        {0, 0, 0, 0, 10, 0x4000, 1, 0},
        {0, 0, 0, 0, 10, 0x4000, 2, 1},
        {0, 0, 0, 0, 10, 0x8000, 2, 0},
        {0, 0, 0, 0, 10, 0x8000, 1, 1},
        {0, 0, 0, 0, 10, 0xc000, 2, 0},
        {0, 0, 0, 0, 0, 0x4000, 1, 0},
    };
    for (const auto& row : aimed) {
        unit.pos_x = row[0];
        unit.pos_z = row[1];
        target.pos_x = row[2];
        target.pos_z = row[3];
        weapon.range = row[4];
        weapon.flags = static_cast<uint32_t>(row[5]);
        target.flags = static_cast<uint32_t>(row[6]);
        const int32_t got =
            oa::kingdoms::sim::combat::target_in_weapon_range(unit, target, weapon);
        OA_CHECK(got == row[7]);
        OA_CHECK(oa::kingdoms::sim::combat::target_in_dropped_range(unit, target, weapon) == row[7]);
    }
}

void check_claim_and_clear() {
    ShotPool pool;
    oa::kingdoms::sim::combat::clear_shot_pool(pool);
    OA_CHECK(ShotPool::capacity == 300);
    OA_CHECK(pool.count == 0);
    pool.shots[0].flags = 0xffffffffu;
    pool.shots[0].live_x = 99;
    pool.shots[0].target = 4;
    pool.shots[0].effect = 5;
    pool.shots[0].object_a = 6;
    pool.shots[0].object_b = 7;
    pool.shots[0].object_c = 8;
    pool.shots[0].cleared[0] = 9;
    oa::kingdoms::KingdomsShot* shot = oa::kingdoms::sim::combat::claim_shot(pool);
    OA_CHECK(shot == &pool.shots[0]);
    OA_CHECK(pool.count == 1);
    OA_CHECK(shot->flags == 0xfffffffdu);
    OA_CHECK(shot->live_x == 99);
    OA_CHECK(shot->target == 0u && shot->effect == 0u);
    OA_CHECK(shot->object_a == 0u && shot->object_b == 0u && shot->object_c == 0u);
    OA_CHECK(shot->cleared[0] == 0 && shot->cleared[3] == 0);
    pool.count = 299;
    pool.shots[299].flags = 0xffffffffu;
    shot = oa::kingdoms::sim::combat::claim_shot(pool);
    OA_CHECK(shot == &pool.shots[299]);
    OA_CHECK(pool.count == 300);
    OA_CHECK(shot->flags == 0xfffffffdu);
    OA_CHECK(oa::kingdoms::sim::combat::claim_shot(pool) == nullptr);
    OA_CHECK(pool.count == 300);
    pool.count = -1;
    OA_CHECK(oa::kingdoms::sim::combat::claim_shot(pool) == nullptr);
    OA_CHECK(pool.count == -1);
    pool.count = 1;
    pool.shots[0].flags = OA_KINGDOMS_SHOT_DEAD;
    oa::kingdoms::sim::combat::ShotEnv env;
    env.pool = &pool;
    oa::kingdoms::sim::combat::compact_shots(env);
    OA_CHECK(pool.count == 0);
}

void check_compact() {
    World world;
    bind(world);
    world.pool.count = 3;
    world.pool.shots[0].flags = OA_KINGDOMS_SHOT_DEAD;
    world.pool.shots[0].live_x = 1;
    world.pool.shots[1].live_x = 2;
    world.pool.shots[1].slide_link = 3;
    world.pool.shots[2].live_x = 3;
    oa::kingdoms::KingdomsShot* focus = &world.pool.shots[1];
    world.env.focus = &focus;
    oa::kingdoms::sim::combat::compact_shots(world.env);
    OA_CHECK(world.pool.count == 2);
    OA_CHECK(focus == &world.pool.shots[0]);
    OA_CHECK(world.pool.shots[0].live_x == 2);
    OA_CHECK(world.pool.shots[0].slide_link == 2u);
    OA_CHECK(world.pool.shots[1].live_x == 3);
    OA_CHECK(world.pool.shots[1].link_index == 2u);
}

void check_arm_and_labels() {
    World world;
    bind(world);
    world.draw_state = 3;
    world.units[1].flags = OA_KINGDOMS_UNIT_ARMED;
    int deadline = 0;
    OA_CHECK(oa::kingdoms::sim::combat::arm_weapon_cooldown(world.units[1], &deadline, 0, world.env) == 6);
    OA_CHECK(world.fire_armed_count == 1);
    OA_CHECK(world.arm_delay == 13);
    world.units[1].flags = 0;
    world.fire_armed_count = 0;
    OA_CHECK(oa::kingdoms::sim::combat::arm_weapon_cooldown(world.units[1], &deadline, 0, world.env) == 6);
    OA_CHECK(world.fire_armed_count == 0);

    EffectLabels labels;
    labels.count = 5;
    uint8_t flag = 9;
    oa::kingdoms::sim::combat::match_effect_labels(labels, flag, world.env);
    OA_CHECK(flag == 0);
    OA_CHECK(world.label_calls == 5);
    OA_CHECK(world.label_index == 5);
    OA_CHECK(world.label_fallback != nullptr && std::strcmp(world.label_fallback, "") == 0);
    world.generous_labels = true;
    world.label_calls = 0;
    oa::kingdoms::sim::combat::match_effect_labels(labels, flag, world.env);
    OA_CHECK(flag == 1);
    labels.count = 4;
    flag = 9;
    world.label_calls = 0;
    oa::kingdoms::sim::combat::match_effect_labels(labels, flag, world.env);
    OA_CHECK(flag == 0);
    OA_CHECK(world.label_calls == 0);
}

void check_veteran_and_spread() {
    World world;
    bind(world);
    world.defs[1].max_damage = 1718;
    world.defs[1].worker_time = 1.f;
    world.experience = 1.f;
    OA_CHECK(oa::kingdoms::sim::combat::scale_veteran_damage(world.units[1], world.units[1], 5, world.env) == 3282);
    world.defs[1].max_damage = 1;
    OA_CHECK(oa::kingdoms::sim::combat::scale_veteran_damage(world.units[1], world.units[1], 1, world.env) == 1);

    SpreadSource source{};
    source.piece = 42;
    world.draw_state = 1;
    oa::kingdoms::sim::combat::emit_spread_shot(source, 7, 0, world.env);
    OA_CHECK(world.burst_count == 1);
    OA_CHECK(world.burst.source == 42u && world.burst.subject == 7u);
    OA_CHECK(world.burst.along == 53248);
    OA_CHECK(world.burst.across == 147456);
    OA_CHECK(world.burst.vertical == -53248);
    OA_CHECK(world.burst.reach == 900);
    OA_CHECK(world.burst.primary == 0 && world.burst.marks == 0u);
    OA_CHECK(world.spread_calls == 0);
    world.burst_count = 0;
    oa::kingdoms::sim::combat::emit_spread_shot(source, 7, 1u, world.env);
    OA_CHECK(world.burst.primary == 1 && world.burst.marks == 4u);
    world.burst_count = 0;
    oa::kingdoms::sim::combat::emit_spread_shot(source, 7, 3u, world.env);
    OA_CHECK(world.burst.marks == 36u && world.burst.primary == 1);
    world.burst_count = 0;
    oa::kingdoms::sim::combat::emit_spread_shot(source, 7, 0x5fu, world.env);
    OA_CHECK(world.burst.marks == 111u);
    const uint32_t alone[][2] = {{2u, 0x10u}, {4u, 8u}, {8u, 2u}, {0x10u, 1u}, {0x40u, 0x40u}};
    for (const auto& row : alone) {
        world.burst_count = 0;
        oa::kingdoms::sim::combat::emit_spread_shot(source, 7, row[0], world.env);
        OA_CHECK(world.burst.marks == row[1]);
        OA_CHECK(world.burst.primary == 0);
    }
    world.burst_count = 0;
    oa::kingdoms::sim::combat::emit_spread_shot(source, 7, 0x20u, world.env);
    OA_CHECK(world.burst_count == 0);
    const int32_t pictures[][3] = {
        {0x100, 0, 0}, {0x200, 1, 1}, {0x400, 2, 2}, {0x800, 3, 2},
        {0x1000, 4, -1}, {0x2000, 5, -1}, {0x4000, 6, -1}, {0x8000, 7, -1}, {0x10000, 8, -1},
    };
    world.env.spread_extra = 1;
    int32_t elsewhere[3] = {4, 5, 6};
    world.spread_return = elsewhere;
    for (const auto& row : pictures) {
        world.emits.clear();
        world.spread_calls = 0;
        oa::kingdoms::sim::combat::emit_spread_shot(source, 7, static_cast<uint32_t>(row[0]), world.env);
        OA_CHECK(world.spread_calls == 1);
        OA_CHECK(world.emits.size() == 1u);
        OA_CHECK(world.emits[0].kind == row[1] && world.emits[0].extra == row[2]);
        OA_CHECK(world.emits[0].x == 4 && world.emits[0].y == 5 && world.emits[0].z == 6);
    }
    world.env.spread_extra = 0;
    world.emits.clear();
    oa::kingdoms::sim::combat::emit_spread_shot(source, 7, 0x1000u, world.env);
    OA_CHECK(world.emits.empty());
    world.spread_calls = 0;
    oa::kingdoms::sim::combat::emit_spread_shot(source, 7, 1u, world.env);
    OA_CHECK(world.spread_calls == 0);
}

void check_scatter_and_fire() {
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
    int32_t damage = oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 85);
    OA_CHECK(world.hit_count == 1);
    OA_CHECK(world.hit_owner_null);
    OA_CHECK(world.hit_damage == 85 && world.hit_kind == 3 && world.hit_heading == 16384);
    world.units[1].heading = 100;
    world.random_state = 1;
    world.hit_count = 0;
    damage = oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 85);
    OA_CHECK(world.hit_heading == 16284);
    world.damage_scale.halved = 1;
    world.random_state = 1;
    world.units[1].heading = 0;
    damage = oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 42);
    world.damage_value = 40;
    world.random_state = 1;
    damage = oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 17);
    world.damage_value = 100;
    world.damage_scale.halved = 0;
    world.damage_scale.doubled = 1;
    world.random_state = 1;
    damage = oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 170);
    world.damage_scale.doubled = 0;
    world.units[1].armor_work = 2.f;
    world.random_state = 1;
    damage = oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 43);
    world.units[1].armor_work = 0.f;
    shot.owner = 2;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.units[1].attack_work = 2.f;
    world.random_state = 1;
    damage = oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 170);
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE | (1u << 12);
    world.random_state = 1;
    damage = oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 85);
    world.env.damage_scatter = 0;
    world.hit_count = 0;
    OA_CHECK(oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], 1.f, world.env) == 0);
    OA_CHECK(world.hit_count == 0);
    world.env.damage_scatter = 1;
    world.damage_value = 0;
    world.units[1].armor_work = 0.f;
    shot.owner = 0;
    world.random_state = 1;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    damage = oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], nan, world.env);
    OA_CHECK(damage == static_cast<int32_t>(0x80000000u));

    world.weapons[1].reload_time = 100;
    world.weapons[1].flags = OA_KINGDOMS_WEAPON_COMMAND_FIRE;
    world.random_state = 1;
    world.units[1].def = 1;
    world.units[1].dirty_bits = 0;
    oa::kingdoms::KingdomsWeaponSlot slot{};
    slot.weapon = 1;
    slot.flags = 1;
    world.units[1].script = 11;
    oa::kingdoms::sim::combat::fire_weapon(world.units[1], slot, world.env);
    OA_CHECK(slot.switch_reload == 80);
    OA_CHECK(world.units[1].dirty_bits == 0x40000u);
    OA_CHECK(world.script_ref == 11u);
    OA_CHECK(std::strcmp(world.script_name, "FireWeapon") == 0);
    OA_CHECK(world.script_integer == 1);
    OA_CHECK(world.after_slot == 1);
    world.random_state = 11026;
    world.units[1].dirty_bits = 0;
    oa::kingdoms::sim::combat::fire_weapon(world.units[1], slot, world.env);
    OA_CHECK(slot.switch_reload == 83);
    world.weapons[1].reload_time = 5;
    world.random_state = 1;
    oa::kingdoms::sim::combat::fire_weapon(world.units[1], slot, world.env);
    OA_CHECK(slot.switch_reload == 4);
    world.weapons[1].flags = 0;
    world.weapons[1].reload_time = 100;
    world.defs[1].trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    world.units[1].flags = 0;
    world.units[1].dirty_bits = 0;
    world.random_state = 1;
    oa::kingdoms::sim::combat::fire_weapon(world.units[1], slot, world.env);
    OA_CHECK(world.units[1].dirty_bits == 0x10000u);
    world.units[1].flags = OA_KINGDOMS_UNIT_WEAPON_SELECT;
    world.defs[1].trait_flags = 0;
    slot.flags = 0;
    world.units[1].dirty_bits = 0;
    oa::kingdoms::sim::combat::fire_weapon(world.units[1], slot, world.env);
    OA_CHECK(world.units[1].dirty_bits == 0x10000u);
    slot.flags = 1;
    world.units[1].dirty_bits = 0;
    oa::kingdoms::sim::combat::fire_weapon(world.units[1], slot, world.env);
    OA_CHECK(world.units[1].dirty_bits == 0x20000u);
}

void check_attach_spawn_net_smoke() {
    World world;
    bind(world);
    world.units[1].script = 15;
    world.units[1].node_list = 0x11111111u;
    world.defs[1].weapon_1 = 1;
    world.defs[1].weapon_2 = 1;
    world.defs[1].weapon_3 = 0;
    world.weapons[1].reload_time = 40;
    for (int i = 0; i < 3; ++i)
        world.units[1].weapons[i].flags = 0xffffu;
    oa::kingdoms::sim::combat::attach_weapon_slots(world.units[1], world.env);
    OA_CHECK(world.units[1].weapons[0].flags == 0xff04u);
    OA_CHECK(world.units[1].weapons[1].flags == 0xff05u);
    OA_CHECK(world.units[1].weapons[2].flags == 0xff06u);
    OA_CHECK(world.units[1].weapons[0].weapon == 1u);
    OA_CHECK(world.units[1].weapons[2].weapon == 0u);
    OA_CHECK(world.units[1].weapons[0].switch_reload == 0);
    OA_CHECK(world.units[1].node_list == 0x11111111u);
    OA_CHECK(std::strcmp(world.script_name, "SetMaxReloadTime") == 0);
    OA_CHECK(world.script_integer == 1333);
    OA_CHECK(world.script_ref == 15u);
    world.defs[1].weapon_1 = 0;
    world.defs[1].weapon_2 = 0;
    world.script_name = nullptr;
    oa::kingdoms::sim::combat::attach_weapon_slots(world.units[1], world.env);
    OA_CHECK(world.script_integer == 0);
    OA_CHECK(world.script_name != nullptr);

    oa::kingdoms::sim::combat::clear_shot_pool(world.pool);
    world.game->sim_tick = 50;
    world.units[1].seat_byte = 3;
    world.weapons[1].burst = 4;
    world.weapons[1].behavior = 9;
    world.units[1].weapons[0].weapon = 1;
    world.units[1].weapons[0].flags = 1;
    ProjectileNotice notice{};
    notice.x = -2;
    notice.y = 3;
    notice.z = 4;
    notice.aim_a = 0x12;
    notice.aim_b = 0x34;
    notice.target = 1;
    notice.weapon_index = 0;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    oa::kingdoms::KingdomsShot* shot =
        oa::kingdoms::sim::combat::spawn_shot(9, world.units[1], notice, world.env);
    OA_CHECK(shot != nullptr);
    OA_CHECK(shot->weapon == 1u);
    OA_CHECK(shot->owner == 2u);
    OA_CHECK(shot->tick == 50u);
    OA_CHECK(shot->owner_byte == 3);
    OA_CHECK(shot->burst_left == 4);
    OA_CHECK((shot->flags & 12u) == 4u);
    OA_CHECK(shot->target == 2u);
    OA_CHECK(world.units[1].weapons[0].aim_a == 0x1200u);
    OA_CHECK(world.units[1].weapons[0].aim_b == 0x3400u);
    OA_CHECK(shot->pos_a == -131072);
    OA_CHECK(shot->pos_b == 196608);
    OA_CHECK(shot->pos_c == 262144);
    OA_CHECK(shot != nullptr && world.spawn_count == 1 && world.spawn_behavior == 9u);
    if (shot == nullptr)
        return;
    notice.weapon_index = 3;
    OA_CHECK(oa::kingdoms::sim::combat::spawn_shot(9, world.units[1], notice, world.env) == nullptr);

    notice.weapon_index = 0;
    notice.shooter = 0;
    world.spawn_count = 0;
    oa::kingdoms::sim::combat::net_handle_projectile(0xdeadu, notice, world.env);
    OA_CHECK(world.spawn_count == 0);
    notice.shooter = 1;
    world.defs[1].weapon_1 = 1;
    oa::kingdoms::sim::combat::net_handle_projectile(0, notice, world.env);
    OA_CHECK(world.spawn_count == 1);
    notice.weapon_index = 3;
    world.spawn_count = 0;
    oa::kingdoms::sim::combat::net_handle_projectile(0, notice, world.env);
    OA_CHECK(world.spawn_count == 0);

    world.weapons[1].flags = OA_KINGDOMS_WEAPON_SMOKE_TRAIL;
    world.weapons[1].smoke_delay = 5;
    shot->weapon = 1;
    shot->smoke_due = 10;
    world.game->sim_tick = 10;
    oa::kingdoms::sim::combat::emit_smoke_trail(*shot, world.env);
    OA_CHECK(world.smoke_count == 1);
    OA_CHECK(shot->smoke_due == 15);
    world.game->sim_tick = 9;
    shot->smoke_due = 10;
    world.smoke_count = 0;
    oa::kingdoms::sim::combat::emit_smoke_trail(*shot, world.env);
    OA_CHECK(world.smoke_count == 0);
    world.game->sim_tick = 0xffffffffu;
    shot->smoke_due = 0;
    oa::kingdoms::sim::combat::emit_smoke_trail(*shot, world.env);
    OA_CHECK(world.smoke_count == 0);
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
    oa::kingdoms::sim::combat::step_mind_control_shot(shot, world.env);
    OA_CHECK(world.release_count == 1);
    OA_CHECK(world.plot_calls == 0);
    world.release_count = 0;
    oa::kingdoms::sim::combat::step_stone_shot(shot, world.env);
    OA_CHECK(world.release_count == 1);
    world.release_count = 0;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE | (1u << 12);
    shot.ready_tick = 0;
    oa::kingdoms::sim::combat::step_mind_control_shot(shot, world.env);
    OA_CHECK(world.release_count == 1);
    OA_CHECK(world.plot_calls == 1);
    OA_CHECK(shot.live_x == 10);
    world.release_count = 0;
    world.plot_calls = 0;
    shot.live_x = 0;
    oa::kingdoms::sim::combat::step_stone_shot(shot, world.env);
    OA_CHECK(world.release_count == 0);
    OA_CHECK(world.plot_calls == 1);
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    shot.ready_tick = 5;
    world.game->sim_tick = 5;
    world.weapons[1].shadow = 4;
    world.start_count = 0;
    world.plot_calls = 0;
    oa::kingdoms::sim::combat::step_freeze_shot(shot, world.env);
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
    oa::kingdoms::sim::combat::step_mind_control_shot(shot, world.env);
    OA_CHECK(world.plot_calls == 1);

    world.shrink_steps = false;
    world.weapons[1].velocity_divisor = 1;
    world.off_map = false;
    world.plot.ground_unit = 1;
    world.hits_byte = 1;
    world.units[1].seat_byte = 4;
    shot.owner_byte = 1;
    world.dispatch_count = 0;
    oa::kingdoms::sim::combat::step_mind_control_shot(shot, world.env);
    OA_CHECK(world.dispatch_count == 1);
    OA_CHECK(world.dispatch_mode == 1 && world.dispatch_extra == 0);
    OA_CHECK(world.dispatch_handler == oa::kingdoms::sim::combat::apply_mind_control);
    OA_CHECK(!world.dispatch_hit_null);
    world.dispatch_count = 0;
    oa::kingdoms::sim::combat::step_stone_shot(shot, world.env);
    OA_CHECK(world.dispatch_handler == oa::kingdoms::sim::combat::apply_stone);
    oa::kingdoms::sim::combat::step_freeze_shot(shot, world.env);
    OA_CHECK(world.dispatch_handler == oa::kingdoms::sim::combat::apply_freeze);

    shot.hit_unit = 9;
    shot.sample_height = 99;
    world.off_map = true;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 1);
    OA_CHECK(shot.hit_unit == 9u);
    world.off_map = false;
    world.plot = {};
    world.plot.high_height = 10;
    world.plot.low_height = 4;
    world.pool.count = 2;
    shot.slide_link = 1;
    shot.live_x = 5;
    world.pool.shots[0].live_x = 5;
    world.weapons[1].area_of_effect = 1;
    shot.weapon = 1;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 2);
    OA_CHECK(shot.hit_unit == 0u);
    OA_CHECK(shot.sample_height == 99);
    shot.slide_link = 0;
    world.weapons[1].flags = OA_KINGDOMS_WEAPON_UNITS_ONLY;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 0);
    OA_CHECK(shot.sample_height == 7);
    world.plot.ground_unit = 1;
    world.hits_byte = 0;
    world.blocks = 0;
    world.units[1].seat_byte = 9;
    shot.owner_byte = 1;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 2);
    OA_CHECK(shot.hit_unit == 2u);
    world.hits_byte = 1;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 2);
    world.plot.ground_unit = 0;
    world.plot.air_unit = 1;
    world.defs[1].extent_min_y = 0;
    world.defs[1].extent_or_model = 100;
    shot.live_y = 50;
    world.units[1].pos_y = 0;
    world.weapons[1].flags = 0;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 2);
    shot.live_y = 200;
    world.plot.air_unit = 0;
    world.plot.feature = 1;
    world.features[1].height = 10;
    world.plot.low_height = 0;
    shot.live_y = 5 << 16;
    world.plot.air_unit = 0;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 2);
    world.weapons[1].flags = OA_KINGDOMS_WEAPON_UNITS_ONLY;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 0);
    world.weapons[1].flags = OA_KINGDOMS_WEAPON_GROUND_BOUNCE;
    world.plot.feature = oa::kingdoms::sim::map::feature_none;
    shot.live_y = 0;
    world.plot.low_height = 5;
    shot.step_y = -8;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 0);
    OA_CHECK(shot.step_y == 2);
    world.weapons[1].flags = OA_KINGDOMS_WEAPON_WATER;
    shot.live_y = 3 << 16;
    world.plot.low_height = 0;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 0);
    world.weapons[1].flags = 0;
    world.game->sea_level = 2;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 0);
    shot.live_y = 3 << 16;
    world.env.mission_water = 1;
    world.game->sea_level = 20;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 0);
    world.env.mission_water = 0;
    OA_CHECK(oa::kingdoms::sim::combat::shot_impact(shot, world.env) == 2);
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
    OA_CHECK(oa::kingdoms::sim::combat::apply_mind_control(shot, nullptr, 1.f, world.env) == 0);
    world.units[1].seat_byte = 1;
    OA_CHECK(oa::kingdoms::sim::combat::apply_mind_control(shot, &world.units[1], 1.f, world.env) == 0);
    world.units[1].seat_byte = 2;
    world.units[1].motion = 0;
    OA_CHECK(oa::kingdoms::sim::combat::apply_stone(shot, &world.units[1], 1.f, world.env) == 0);
    world.units[1].motion = 1;
    world.defs[1].capability_flags = OA_KINGDOMS_CAP_COMMANDER;
    OA_CHECK(oa::kingdoms::sim::combat::apply_freeze(shot, &world.units[1], 1.f, world.env) == 0);
    world.defs[1].capability_flags = 0;
    world.defs[1].special_flags = OA_KINGDOMS_SPECIAL_CANT_STONE;
    OA_CHECK(oa::kingdoms::sim::combat::apply_stone(shot, &world.units[1], 1.f, world.env) == 0);
    OA_CHECK(oa::kingdoms::sim::combat::apply_mind_control(shot, &world.units[1], 1.f, world.env) == 2);
    world.defs[1].special_flags = OA_KINGDOMS_SPECIAL_CANT_FREEZE;
    OA_CHECK(oa::kingdoms::sim::combat::apply_freeze(shot, &world.units[1], 1.f, world.env) == 0);
    world.defs[1].special_flags = 0;
    world.units[1].build_remaining = 1.f;
    OA_CHECK(oa::kingdoms::sim::combat::apply_stone(shot, &world.units[1], 1.f, world.env) == 0);
    world.units[1].build_remaining = 0.f;
    world.units[1].carrier = 4;
    OA_CHECK(oa::kingdoms::sim::combat::apply_mind_control(shot, &world.units[1], 1.f, world.env) == 0);
    world.random_state = 1;
    OA_CHECK(oa::kingdoms::sim::combat::apply_stone(shot, &world.units[1], 1.f, world.env) == 2);
    OA_CHECK(world.hit_damage == 1 && world.hit_kind == 14 && world.hit_heading == 0);
    world.units[1].carrier = 0;
    world.defs[1].capability_flags = OA_KINGDOMS_CAP_CANT_CAPTURE;
    OA_CHECK(oa::kingdoms::sim::combat::apply_mind_control(shot, &world.units[1], 1.f, world.env) == 0);
    world.defs[1].capability_flags = 0;
    world.random_state = 8016;
    world.take_count = 0;
    OA_CHECK(oa::kingdoms::sim::combat::apply_mind_control(shot, &world.units[1], 1.f, world.env) == 1);
    OA_CHECK(world.take_count == 0);
    world.random_state = 7916;
    OA_CHECK(oa::kingdoms::sim::combat::apply_freeze(shot, &world.units[1], 1.f, world.env) == 2);
    OA_CHECK(world.hit_kind == 15);
    world.level = 100;
    world.random_state = 9923;
    OA_CHECK(oa::kingdoms::sim::combat::apply_mind_control(shot, &world.units[1], 1.f, world.env) == 1);
    world.level = 0;
    world.random_state = 88;
    OA_CHECK(oa::kingdoms::sim::combat::apply_mind_control(shot, &world.units[1], 0.02f, world.env) == 2);
    world.random_state = 20694252;
    OA_CHECK(oa::kingdoms::sim::combat::apply_stone(shot, &world.units[1], 0.425f, world.env) == 2);
    OA_CHECK(world.emits.back().kind == 6 && world.emits.back().extra == 8);
    OA_CHECK(world.emits.back().x == 3 && world.emits.back().y == 4 && world.emits.back().z == 5);
}

void check_missing_calls() {
#ifndef _WIN32
    World world;
    bind(world);
    world.units[1].flags = OA_KINGDOMS_UNIT_ARMED;
    world.env.calls.fire_armed = nullptr;
    expect_abort("fire_armed", [&] { oa::kingdoms::sim::combat::arm_weapon_cooldown(world.units[1], nullptr, 0, world.env); });
    world.env.calls.fire_armed = on_fire_armed;
    world.env.calls.arm_deadline = nullptr;
    expect_abort("arm_deadline", [&] { oa::kingdoms::sim::combat::arm_weapon_cooldown(world.units[1], nullptr, 0, world.env); });
    EffectLabels labels;
    labels.count = 5;
    uint8_t flag = 0;
    world.env.calls.label_at = nullptr;
    expect_abort("label_at", [&] { oa::kingdoms::sim::combat::match_effect_labels(labels, flag, world.env); });
    world.env.calls.experience_scale = nullptr;
    expect_abort("experience_scale", [&] {
        oa::kingdoms::sim::combat::scale_veteran_damage(world.units[1], world.units[1], 1, world.env);
    });
    world.env.calls.emit_burst = nullptr;
    SpreadSource source{};
    expect_abort("emit_burst", [&] { oa::kingdoms::sim::combat::emit_spread_shot(source, 0, 0, world.env); });
    world.env.damage_scatter = 1;
    world.env.calls.weapon_damage = nullptr;
    oa::kingdoms::KingdomsShot shot{};
    shot.weapon = 1;
    expect_abort("weapon_damage", [&] {
        oa::kingdoms::sim::combat::scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    });
    world.env.calls.plot_at = nullptr;
    expect_abort("plot_at", [&] { oa::kingdoms::sim::combat::shot_impact(shot, world.env); });
    world.env.pool = nullptr;
    expect_abort("shot_pool", [&] { oa::kingdoms::sim::combat::compact_shots(world.env); });
    world.env.pool = &world.pool;
    world.env.calls.run_script = nullptr;
    expect_abort("run_script", [&] { oa::kingdoms::sim::combat::attach_weapon_slots(world.units[1], world.env); });
    world.units[1].flags = 0;
    shot.owner = 2;
    shot.ready_tick = 9;
    world.game->sim_tick = 1;
    world.env.calls.release_shot = nullptr;
    expect_abort("release_shot", [&] { oa::kingdoms::sim::combat::step_mind_control_shot(shot, world.env); });
    world.env.calls.veteran_level = nullptr;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.units[1].motion = 1;
    world.units[1].seat_byte = 2;
    shot.owner_byte = 1;
    expect_abort("veteran_level", [&] {
        oa::kingdoms::sim::combat::apply_mind_control(shot, &world.units[1], 1.f, world.env);
    });
    world.env.calls.run_script = on_script;
    world.env.calls.after_fire = nullptr;
    world.weapons[1].flags = 0;
    oa::kingdoms::KingdomsWeaponSlot slot{};
    slot.weapon = 1;
    expect_abort("after_fire", [&] { oa::kingdoms::sim::combat::fire_weapon(world.units[1], slot, world.env); });
    oa::kingdoms::sim::combat::clear_shot_pool(world.pool);
    world.env.calls.on_spawn = nullptr;
    ProjectileNotice notice{};
    notice.weapon_index = 0;
    world.units[1].weapons[0].weapon = 1;
    expect_abort("on_spawn", [&] { oa::kingdoms::sim::combat::spawn_shot(1, world.units[1], notice, world.env); });
    world.weapons[1].flags = OA_KINGDOMS_WEAPON_SMOKE_TRAIL;
    world.game->sim_tick = 1;
    shot.smoke_due = 0;
    shot.weapon = 1;
    world.env.calls.emit_smoke = nullptr;
    expect_abort("emit_smoke", [&] { oa::kingdoms::sim::combat::emit_smoke_trail(shot, world.env); });
#endif
}

} // namespace

int main() {
    check_mark();
    check_range();
    check_claim_and_clear();
    check_compact();
    check_arm_and_labels();
    check_veteran_and_spread();
    check_scatter_and_fire();
    check_attach_spawn_net_smoke();
    check_steps_and_handlers();
    check_apply();
    check_missing_calls();
    return oa::test::check_exit_status();
}

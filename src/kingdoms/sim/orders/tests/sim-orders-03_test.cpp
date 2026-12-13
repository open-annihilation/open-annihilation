// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reclaim, resurrect, mine, standby, special attack, and pickup seek.

#include "oa/kingdoms/sim/orders/reclaim_orders.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::features::FeatureAnimation;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::orders::OrderBuild;
using oa::kingdoms::sim::orders::ReclaimEnv;
using oa::kingdoms::sim::orders::UnitOrder;
using oa::kingdoms::sim::orders::sim_order_attack_special;
using oa::kingdoms::sim::orders::sim_order_move_seek_pickup;
using oa::kingdoms::sim::orders::sim_order_reclaim;
using oa::kingdoms::sim::orders::sim_order_resurrect;
using oa::kingdoms::sim::orders::sim_order_standby_mine;
using oa::kingdoms::sim::orders::sim_step_off_formation;

struct Rig {
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnit other{};
    KingdomsUnit credit{};
    KingdomsUnitDef def{};
    KingdomsUnitDef other_def{};
    UnitOrder order{};
    UnitOrder made{};
    UnitOrder current{};
    KingdomsFeature feature{};
    KingdomsPlayer seat{};
    KingdomsPlayer other_seat{};
    MapPlot plots[4]{};
    FeatureAnimation anim{};
    uint32_t random_state = 1;
    uint32_t bad_words[4]{};
    uint32_t none_words[4]{};
    int32_t found[3]{};
    int32_t ground = 0;
    int32_t within_mode = 0;
    int32_t within_limit = 0;
    int32_t within = 0;
    int32_t reach = 0;
    int32_t nearest = 1;
    int32_t link_a = 0;
    int32_t link_b = 0;
    int32_t weapon_blocked = 0;
    int32_t weapon_clear = 1;
    uint32_t hold = 0;
    uint16_t feature_index = 1;
    uint16_t motion_mode = 0;
    uint32_t cell = 0;
    uint32_t footprint = 0;
    uint8_t ready = 1;
    uint8_t script_byte = 1;
    uint8_t help_byte = 6;
    uint8_t repair_byte = 9;
    int32_t gate = 2;
    bool null_alloc = false;
    int32_t alloc_bytes = 0;
    uint8_t act_mask = 0;
    uint32_t act_enable = 0;
    uint8_t busy = 0;
    int32_t sleep_ticks = 0;
    int32_t aim_bound = 0;
    int32_t aim[3]{};
    int32_t place_b = 0;
    int32_t place_c = 0;
    int32_t height_seen_x = 0;
    int32_t height_seen_y = 0;
    int32_t height_seen_z = 0;
    uint32_t choose_code = 0;
    uint32_t stored_time = 0;
    uint32_t bind_cell = 0;
    uint32_t bind_foot = 0;
    const char* chatter = nullptr;
    const char* started = nullptr;
    int plot_calls = 0;
    int weapon_units = 0;
    int notes = 0;
    int bursts = 0;
    bool cleared = false;
    bool sent = false;
    OrderBuild build{};
    int n = 0;
    const char* names[64]{};
};

Rig* g = nullptr;

void note(const char* name) {
    if (g->n < 64)
        g->names[g->n++] = name;
}

int named(const char* name) {
    int count = 0;
    for (int i = 0; i < g->n; ++i) {
        if (std::strcmp(g->names[i], name) == 0)
            ++count;
    }
    return count;
}

void reset() {
    const uint32_t state = g->random_state;
    *g = Rig{};
    g->random_state = state;
    g->bad_words[1] = 1;
    g->weapon_clear = 1;
    g->ready = 1;
    g->script_byte = 1;
    g->help_byte = 6;
    g->repair_byte = 9;
    g->gate = 2;
    g->nearest = 1;
    g->feature_index = 1;
}

KingdomsUnit* unit_at(void*, uint32_t ref) {
    note("unit");
    if (ref == 1)
        return &g->unit;
    if (ref == 2)
        return &g->other;
    if (ref == 3)
        return &g->credit;
    return nullptr;
}

UnitOrder* order_at(void*, uint32_t ref) {
    note("order");
    if (ref == 11)
        return &g->current;
    return nullptr;
}

const KingdomsUnitDef* definition_of(void*, const KingdomsUnit& unit) {
    note("definition");
    if (&unit == &g->other)
        return &g->other_def;
    return &g->def;
}

KingdomsPlayer* player_of(void*, const KingdomsUnit& unit) {
    note("seat");
    if (&unit == &g->unit)
        return &g->seat;
    return &g->other_seat;
}

const uint32_t* category_words(void*, uint32_t stored) {
    note("category");
    if (stored == 1)
        return g->bad_words;
    return g->none_words;
}

UnitOrder* allocate_order(void*, uint32_t bytes) {
    note("allocate");
    g->alloc_bytes = static_cast<int32_t>(bytes);
    if (g->null_alloc)
        return nullptr;
    g->made = UnitOrder{};
    return &g->made;
}

UnitOrder* construct_order(void*, UnitOrder& order, const OrderBuild& build) {
    note("construct");
    order.kind = build.kind;
    g->build = build;
    return &order;
}

void destroy_order(void*, UnitOrder&) {
    note("destroy");
}

void release_order(void*, UnitOrder*) {
    note("release");
}

void queue_order(void*, KingdomsUnit&, UnitOrder*) {
    note("queue");
}

void sleep_order(void*, UnitOrder&, int32_t ticks) {
    note("sleep");
    g->sleep_ticks = ticks;
}

void aim_order(void*, UnitOrder&, const int32_t* point, int32_t bound) {
    note("aim");
    g->aim_bound = bound;
    g->aim[0] = point[0];
    g->aim[1] = point[1];
    g->aim[2] = point[2];
}

void place_order(void*, UnitOrder&, const int32_t*, int32_t second, int32_t third) {
    note("place");
    g->place_b = second;
    g->place_c = third;
}

void prepare_follow(void*, UnitOrder&, int32_t) {
    note("prepare");
}

void bind_script(void*, UnitOrder&, uint8_t) {
    note("bind-script");
}

void bind_feature(void*, UnitOrder&, uint32_t cell, uint32_t footprint) {
    note("bind-feature");
    g->bind_cell = cell;
    g->bind_foot = footprint;
}

int32_t gate_order(void*, KingdomsUnit&, UnitOrder&, uint32_t value) {
    note("gate");
    g->within_mode = static_cast<int32_t>(value);
    return g->gate;
}

uint8_t
choose_script(void*, uint32_t code, KingdomsUnit&, KingdomsUnit*, const int32_t*, uint32_t) {
    note("choose");
    g->choose_code = code;
    return g->script_byte;
}

uint8_t script_index(void*, const char* name) {
    note("script");
    if (std::strcmp(name, "HelpBuild") == 0)
        return g->help_byte;
    if (std::strcmp(name, "RepairUnit") == 0)
        return g->repair_byte;
    if (std::strcmp(name, "MobileBuild") == 0)
        return 4;
    if (std::strcmp(name, "BuildingBuild") == 0)
        return 5;
    return g->script_byte;
}

void start_script(void*, uint32_t, const char* name) {
    note("start");
    g->started = name;
}

void set_activity(void*, KingdomsUnit&, uint8_t mask, uint32_t enable) {
    note("activity");
    g->act_mask = mask;
    g->act_enable = enable;
}

void unit_chatter(void*, KingdomsUnit&, const char* key) {
    note("chatter");
    g->chatter = key;
}

void emit_burst(void*, uint32_t, int32_t, int32_t) {
    note("burst");
    ++g->bursts;
}

void send_feature(void*, KingdomsUnit&, const int32_t*) {
    note("send");
    g->sent = true;
}

void clear_weapon_busy(void*, KingdomsUnit&, uint8_t which) {
    note("clear-busy");
    g->busy = which;
}

void set_weapon_busy(void*, KingdomsUnit&, uint8_t which) {
    note("busy");
    g->busy = which;
}

void apply_heading(void*, KingdomsUnit&, UnitOrder&, int32_t) {
    note("heading");
}

uint16_t feature_at(void*, const int32_t*, uint32_t* cell, uint32_t* footprint) {
    note("feature");
    *cell = g->cell;
    *footprint = g->footprint;
    return g->feature_index;
}

const MapPlot* plot_at(void*, const int32_t*) {
    note("plot");
    ++g->plot_calls;
    if (g->plots[0].feature == 0 && g->plot_calls == 1 && g->feature_index == 0)
        return nullptr;
    // Two occupied plots are two cells. A back-link stays on the first plot so
    // the hold walks it. Every other call sees the armed plot.
    const bool split =
        g->plots[0].feature != 0 && g->plots[2].feature != 0 && g->plots[2].feature != 0xfffe;
    if (split && g->plot_calls != 1)
        return &g->plots[0];
    return &g->plots[2];
}

uint8_t feature_ready(void*, const MapPlot*) {
    note("ready");
    return g->ready;
}

int32_t ground_height(void*, const int32_t* point) {
    note("height");
    g->height_seen_x = point[0];
    g->height_seen_y = point[1];
    g->height_seen_z = point[2];
    return g->ground;
}

const KingdomsFeature* feature_def(void*, uint32_t) {
    note("feature-def");
    return &g->feature;
}

FeatureAnimation* feature_animation(void*, uint32_t index) {
    note("anim");
    g->bind_cell = index;
    return &g->anim;
}

void store_decompose_time(void*, FeatureAnimation&, uint32_t time) {
    note("decompose");
    g->stored_time = time;
}

int32_t nearest_reclaim(void*, KingdomsUnit&, const int32_t*, const int32_t*, int32_t* out) {
    note("nearest");
    out[0] = g->found[0];
    out[1] = g->found[1];
    out[2] = g->found[2];
    return g->nearest;
}

int32_t within_span(void*, KingdomsUnit&, int32_t mode, int32_t limit) {
    note("span");
    g->within_mode = mode;
    g->within_limit = limit;
    return g->within;
}

void step_motion(void*, uint32_t) {
    note("step");
}

uint16_t motion_word(void*, uint32_t) {
    note("motion");
    return g->motion_mode;
}

KingdomsUnit* find_subject(void*, KingdomsUnit&) {
    note("find");
    if (g->reach < 0)
        return nullptr;
    return &g->other;
}

int32_t
reach_subject(void*, KingdomsUnit&, KingdomsUnit*, int32_t, const int32_t*, int32_t, int32_t) {
    note("reach");
    return g->reach;
}

void rewrite_squad(void*, KingdomsUnit&) {
    note("rewrite");
}

void delay_pair(void*, KingdomsUnit&, int32_t) {
    note("delay");
}

int32_t order_link_a(void*, KingdomsUnit&, KingdomsUnit* other) {
    note("link-a");
    if (other == &g->credit)
        return g->link_a;
    return 0;
}

int32_t order_link_b(void*, KingdomsUnit&, KingdomsUnit*) {
    note("link-b");
    return g->link_b;
}

KingdomsUnit* weapon_unit(void*, KingdomsUnit&, uint32_t) {
    note("weapon-unit");
    ++g->weapon_units;
    return &g->other;
}

int32_t weapon_blocked(void*, KingdomsUnit&, KingdomsUnit&, uint32_t) {
    note("blocked");
    return g->weapon_blocked;
}

int32_t weapon_clear(void*, KingdomsUnit&, KingdomsUnit&, uint32_t) {
    note("clear");
    return g->weapon_clear;
}

void weapon_note(void*, KingdomsUnit&, KingdomsUnit&, uint32_t) {
    note("note");
    ++g->notes;
}

uint32_t weapon_hold(void*, uint32_t ref) {
    note("hold");
    if (ref == 2)
        return g->hold;
    return 0;
}

void clear_area(void*, uint8_t*, int32_t) {
    note("clear-area");
    g->cleared = true;
}

void bind(ReclaimEnv& env) {
    auto& hooks = env.hooks;
    hooks.allocate_order = allocate_order;
    hooks.construct_order = construct_order;
    hooks.destroy_order = destroy_order;
    hooks.release_order = release_order;
    hooks.queue_order = queue_order;
    hooks.sleep_order = sleep_order;
    hooks.aim_order = aim_order;
    hooks.place_order = place_order;
    hooks.prepare_follow = prepare_follow;
    hooks.bind_script = bind_script;
    hooks.bind_feature = bind_feature;
    hooks.gate_order = gate_order;
    hooks.choose_script = choose_script;
    hooks.script_index = script_index;
    hooks.start_script = start_script;
    hooks.set_activity = set_activity;
    hooks.unit_chatter = unit_chatter;
    hooks.emit_burst = emit_burst;
    hooks.send_feature = send_feature;
    hooks.clear_weapon_busy = clear_weapon_busy;
    hooks.set_weapon_busy = set_weapon_busy;
    hooks.apply_heading = apply_heading;
    hooks.feature_at = feature_at;
    hooks.plot_at = plot_at;
    hooks.feature_ready = feature_ready;
    hooks.ground_height = ground_height;
    hooks.feature_def = feature_def;
    hooks.feature_animation = feature_animation;
    hooks.store_decompose_time = store_decompose_time;
    hooks.nearest_reclaim = nearest_reclaim;
    hooks.within_span = within_span;
    hooks.step_motion = step_motion;
    hooks.motion_word = motion_word;
    hooks.find_subject = find_subject;
    hooks.reach_subject = reach_subject;
    hooks.rewrite_squad = rewrite_squad;
    hooks.delay_pair = delay_pair;
    hooks.order_link_a = order_link_a;
    hooks.order_link_b = order_link_b;
    hooks.weapon_unit = weapon_unit;
    hooks.weapon_blocked = weapon_blocked;
    hooks.weapon_clear = weapon_clear;
    hooks.weapon_note = weapon_note;
    hooks.weapon_hold = weapon_hold;
    hooks.clear_area = clear_area;
    hooks.unit_at = unit_at;
    hooks.order_at = order_at;
    hooks.definition_of = definition_of;
    hooks.player_of = player_of;
    hooks.category_words = category_words;
    env.random_state = &g->random_state;
}

ReclaimEnv env_of() {
    ReclaimEnv env{};
    bind(env);
    return env;
}

/// Alive, ready, and order bits of KingdomsUnit::flags. Ready and order are
/// not named on the unit record.
constexpr uint32_t alive_bit = 0x01000000u;
constexpr uint32_t ready_bit = 0x20u;
constexpr uint32_t order_bit = 0x1000u;

void arm_reclaim() {
    g->unit.motion = 1;
    g->def.capability_flags = 0x800;
}

void arm_alive(KingdomsUnit& unit) {
    unit.flags |= alive_bit;
}

#ifndef _WIN32
void expect_abort(const char* name, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    char text[128] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_feature() {
    ReclaimEnv env{};
    g->order.pos_x = 1;
    sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0);
}

void abort_random() {
    ReclaimEnv env{};
    env.hooks.within_span = within_span;
    env.hooks.find_subject = find_subject;
    g->reach = -1;
    g->order.state = 1;
    sim_step_off_formation(env, g->unit, g->order, 0);
}

void abort_null_order() {
    ReclaimEnv env{};
    env.hooks.within_span = within_span;
    env.hooks.allocate_order = allocate_order;
    env.hooks.script_index = script_index;
    g->within = 1;
    g->null_alloc = true;
    sim_step_off_formation(env, g->unit, g->order, 0);
}
#endif

void test_resurrect() {
    std::printf("resurrect\n");
    reset();
    ReclaimEnv env = env_of();
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 2) == 5);
    OA_CHECK(g->act_mask == 8);
    OA_CHECK(g->act_enable == 0);
    OA_CHECK(named("feature") == 0);

    reset();
    env = env_of();
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 8);
    OA_CHECK(g->chatter == nullptr);
    OA_CHECK(g->act_mask == 8);

    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->feature_index = 0xffff;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 8);
    OA_CHECK(std::strcmp(g->chatter, "UNITCHATTER_RECLAIMFAILED") == 0);

    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->order.state = 6;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 7);

    reset();
    env = env_of();
    arm_reclaim();
    g->order.pos_x = 1;
    g->cell = 0x00020001;
    g->footprint = 0x00040003;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->order.pieces == 0x700u);
    OA_CHECK(std::strcmp(g->started, "MaybeBuilding") == 0);
    OA_CHECK(g->bind_cell == 0x00020001u);
    OA_CHECK(g->bind_foot == 0x00040003u);

    reset();
    env = env_of();
    arm_reclaim();
    g->order.pos_x = 1;
    g->order.state = 1;
    g->feature.energy = 1.0f;
    g->ground = 3;
    g->unit.pos_z = 1;
    g->unit.motion = 1;
    g->cell = 0x00010001;
    g->footprint = 0x00020003;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->order.count == 16);
    OA_CHECK(g->height_seen_x == 2621440);
    OA_CHECK(g->height_seen_y == 0);
    OA_CHECK(g->height_seen_z == 2097152);
    OA_CHECK(g->busy == 3);
    OA_CHECK(named("queue") == 0);

    reset();
    env = env_of();
    arm_reclaim();
    g->order.pos_x = 1;
    g->order.state = 1;
    g->feature.energy = 1.0f;
    g->unit.pos_z = 1;
    g->unit.motion = 1;
    g->motion_mode = 0x800;
    g->def.turn_in_place_rate = 32768;
    g->def.road_multiplier = 131072;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(named("queue") == 0);

    reset();
    env = env_of();
    arm_reclaim();
    g->order.pos_x = 1;
    g->order.state = 1;
    g->unit.pos_z = 1;
    g->unit.motion = 1;
    g->def.turn_in_place_rate = 1;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(named("queue") == 1);
    OA_CHECK(g->alloc_bytes == 0x72);
    OA_CHECK(g->build.count == 0);
    OA_CHECK(g->build.kind == 1);

    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->order.state = 1;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0x200) == 8);
    OA_CHECK(named("activity") == 0);

    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->order.state = 2;
    g->gate = 1;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->within_mode == 2);
    OA_CHECK(g->act_enable == 1);
    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->order.state = 2;
    g->gate = 2;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(named("activity") == 0);

    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->order.state = 3;
    g->order.count = 2;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->order.count == 0);
    OA_CHECK(g->order.pieces == 2u);
    OA_CHECK(g->sleep_ticks == 2);
    OA_CHECK(g->plot_calls == 1);

    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->order.state = 3;
    g->order.count = 18;
    g->game.sim_tick = 10;
    g->game.feature_def_count = 4;
    g->feature.decompose_time = 99;
    g->plots[2].feature = 1;
    g->plots[2].marks = 0x800;
    g->plots[2].back_z = 3;
    g->plots[2].back_x = 4;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(g->order.count == 16);
    OA_CHECK(g->unit.callback_cleared == 10u + 0x12c);
    OA_CHECK(g->bursts == 1);
    OA_CHECK(g->plot_calls == 2);
    OA_CHECK(g->stored_time == 99u);
    OA_CHECK(g->bind_cell == (3u | (4u << 8)));

    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->order.state = 4;
    g->order.count = 17;
    g->game.feature_def_count = 4;
    g->plots[2].feature = 1;
    g->plots[2].marks = 0x800;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(g->order.count == 15);
    OA_CHECK(g->bursts == 0);
    OA_CHECK(g->stored_time == 0u);
    OA_CHECK(named("decompose") == 1);

    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->order.state = 3;
    g->order.count = 20;
    g->game.map_tiles_x = 2;
    g->game.feature_def_count = 8;
    g->feature.decompose_time = 40;
    g->plots[2].feature = 0xfffe;
    g->plots[2].back_z = 1;
    g->plots[2].back_x = 0;
    g->plots[0].feature = 2;
    g->plots[0].marks = 0x800;
    g->plots[0].back_z = 7;
    g->plots[0].back_x = 1;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(g->stored_time == 40u);
    OA_CHECK(g->bind_cell == (7u | (1u << 8)));

    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->order.state = 3;
    g->order.count = 20;
    g->game.feature_def_count = 0x10000;
    g->plots[2].feature = 0xfffa;
    g->plots[2].marks = 0x800;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(named("decompose") == 0);

    reset();
    env = env_of();
    g->order.pos_x = 1;
    g->order.state = 5;
    OA_CHECK(sim_order_resurrect(env, g->game, g->unit, g->def, g->order, 0) == 5);
    OA_CHECK(g->sent);
    OA_CHECK(g->act_enable == 0);
}

void test_reclaim() {
    std::printf("reclaim\n");
    reset();
    ReclaimEnv env = env_of();
    g->order.target = 1;
    OA_CHECK(sim_order_reclaim(env, g->unit, g->def, g->order, 0) == 7);

    reset();
    env = env_of();
    arm_reclaim();
    g->order.span_a = 1;
    OA_CHECK(sim_order_reclaim(env, g->unit, g->def, g->order, 0) == 7);

    reset();
    env = env_of();
    arm_reclaim();
    g->order.span_a = 5;
    g->order.span_b = 6;
    g->order.span_c = 7;
    g->order.span_d = 4;
    g->order.span_e = 1;
    g->order.span_f = 8;
    OA_CHECK(sim_order_reclaim(env, g->unit, g->def, g->order, 0) == 7);

    reset();
    env = env_of();
    arm_reclaim();
    g->unit.pos_x = 11;
    g->unit.pos_y = 12;
    g->unit.pos_z = 13;
    g->order.span_a = 1;
    g->order.span_c = 2;
    g->order.span_d = 3;
    g->order.span_f = 4;
    OA_CHECK(sim_order_reclaim(env, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->order.pos_x == 11);
    OA_CHECK(g->order.pos_y == 12);
    OA_CHECK(g->order.pos_z == 13);
    OA_CHECK(g->sleep_ticks == 1);

    reset();
    env = env_of();
    g->order.state = 1;
    g->order.span_a = 10;
    g->order.span_d = 20;
    g->order.span_c = -4;
    g->order.span_f = 8;
    g->order.span_b = -5;
    g->order.span_e = -2;
    g->unit.pos_x = 5;
    g->unit.pos_z = 100;
    OA_CHECK(sim_order_reclaim(env, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->aim[0] == 10);
    OA_CHECK(g->aim[2] == 8);
    OA_CHECK(g->aim[1] == -3);
    OA_CHECK(g->aim_bound == 4);
    OA_CHECK(g->order.pieces == 0x700u);

    reset();
    env = env_of();
    g->order.state = 2;
    g->nearest = 0;
    OA_CHECK(sim_order_reclaim(env, g->unit, g->def, g->order, 0) == 5);

    reset();
    env = env_of();
    g->order.state = 2;
    g->order.pos_x = 1;
    g->found[0] = 0x100005;
    g->found[2] = -5;
    g->plot_calls = 0;
    OA_CHECK(sim_order_reclaim(env, g->unit, g->def, g->order, 0) == 8);

    reset();
    env = env_of();
    g->order.state = 2;
    g->order.pos_x = 1;
    g->found[0] = 0x100005;
    g->found[1] = 9;
    g->found[2] = 0x100003;
    g->plots[0].feature = 1;
    g->plots[2].feature = 2;
    g->script_byte = 3;
    OA_CHECK(sim_order_reclaim(env, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(g->order.pos_x == 0x100000);
    OA_CHECK(g->order.pos_y == 0);
    OA_CHECK(g->order.pos_z == 0x100000);
    OA_CHECK(g->choose_code == 0xc);
    OA_CHECK(g->order.state == 1);
    OA_CHECK(g->sleep_ticks == 1);
    OA_CHECK(g->build.kind == 3);
    OA_CHECK(named("queue") == 1);
}

void test_step() {
    std::printf("step\n");
    reset();
    ReclaimEnv env = env_of();
    g->within = 1;
    OA_CHECK(sim_step_off_formation(env, g->unit, g->order, 0) == 0);
    OA_CHECK(g->within_mode == 1);
    OA_CHECK(g->within_limit == 2);
    OA_CHECK(g->build.extra == -1);
    OA_CHECK(g->build.limit == -1);
    OA_CHECK(g->alloc_bytes == 0x72);
    OA_CHECK(named("queue") == 1);

    reset();
    env = env_of();
    g->within = 1;
    g->script_byte = 0;
    OA_CHECK(sim_step_off_formation(env, g->unit, g->order, 0) == 7);
    OA_CHECK(named("destroy") == 1);
    OA_CHECK(named("queue") == 0);

    reset();
    env = env_of();
    g->unit.motion = 1;
    OA_CHECK(sim_step_off_formation(env, g->unit, g->order, 0) == 1);
    OA_CHECK(named("step") == 1);
    OA_CHECK(g->busy == 3);
    OA_CHECK((g->order.pieces & 0x20u) == 0x20u);
    OA_CHECK(g->sleep_ticks == 1);

    reset();
    env = env_of();
    g->order.state = 1;
    g->reach = 1;
    OA_CHECK(sim_step_off_formation(env, g->unit, g->order, 0) == 5);

    reset();
    env = env_of();
    g->order.state = 1;
    g->reach = -1;
    g->random_state = 11;
    OA_CHECK(sim_step_off_formation(env, g->unit, g->order, 0) == 2);
    OA_CHECK(g->sleep_ticks == 7);
}

void test_standby() {
    std::printf("standby\n");
    reset();
    ReclaimEnv env = env_of();
    g->unit.motion = 1;
    g->unit.pos_x = 0x00040000;
    g->unit.pos_z = static_cast<int32_t>(0xfffe0000u);
    OA_CHECK(sim_order_standby_mine(env, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->order.mark_x == 4);
    OA_CHECK(g->order.mark_z == -2);
    OA_CHECK(g->order.count == 0);
    OA_CHECK(g->order.extra == 0);
    OA_CHECK(g->busy == 3);
    OA_CHECK((g->order.pieces & 0x20u) == 0x20u);

    reset();
    env = env_of();
    g->order.state = 2;
    g->random_state = 1;
    OA_CHECK(sim_order_standby_mine(env, g->unit, g->def, g->order, 0x700) == 4);
    OA_CHECK(g->order.count == 0);
    OA_CHECK(g->order.extra == 10);
    OA_CHECK(g->order.state == 1);
    OA_CHECK(g->sleep_ticks == 1);

    reset();
    env = env_of();
    g->order.state = 2;
    g->random_state = 3;
    OA_CHECK(sim_order_standby_mine(env, g->unit, g->def, g->order, 0x700) == 4);
    OA_CHECK(g->order.extra == 0);

    reset();
    env = env_of();
    g->order.state = 2;
    g->order.count = 5;
    g->order.extra = 6;
    g->random_state = 50;
    OA_CHECK(sim_order_standby_mine(env, g->unit, g->def, g->order, 0) == 4);
    OA_CHECK(g->order.count == 0);
    OA_CHECK(g->order.extra == 0);

    reset();
    env = env_of();
    g->order.state = 1;
    g->unit.flags = 0x20000;
    g->reach = -1;
    g->random_state = 1;
    g->unit.pos_y = 7;
    OA_CHECK(sim_order_standby_mine(env, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(named("find") == 1);
    OA_CHECK(g->aim_bound == 0x50);
    OA_CHECK(g->aim[0] == 49798656);
    OA_CHECK(g->aim[1] == 7);
    OA_CHECK(g->aim[2] == 25837504);
    OA_CHECK(g->order.count == 1);
    OA_CHECK(g->sleep_ticks == 10);
    OA_CHECK((g->order.pieces & 0x700u) == 0x700u);

    reset();
    env = env_of();
    g->order.state = 1;
    g->unit.flags = 0x10000;
    g->reach = -1;
    g->order.mark_x = 4;
    g->order.mark_z = 3;
    g->def.maneuver_leash = 2;
    g->unit.pos_y = 9;
    g->random_state = 46677;
    OA_CHECK(sim_order_standby_mine(env, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->aim_bound == 0x10);
    OA_CHECK(g->aim[0] == 262144);
    OA_CHECK(g->aim[1] == 9);
    OA_CHECK(g->aim[2] == 131072);

    reset();
    env = env_of();
    g->order.state = 1;
    g->unit.flags = 0;
    g->random_state = 9;
    OA_CHECK(sim_order_standby_mine(env, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(named("find") == 0);
    OA_CHECK(named("aim") == 0);
    OA_CHECK(g->sleep_ticks == 5);

    reset();
    env = env_of();
    g->order.state = 1;
    g->unit.flags = 0x20000;
    g->reach = 0;
    OA_CHECK(sim_order_standby_mine(env, g->unit, g->def, g->order, 0) == 3);
    OA_CHECK(g->choose_code == 3);
    OA_CHECK(g->build.kind == 1);
}

void test_attack() {
    std::printf("attack\n");
    reset();
    ReclaimEnv env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 0) == 7);
    OA_CHECK(!g->cleared);

    reset();
    env = env_of();
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 8) == 7);
    OA_CHECK(g->cleared);

    reset();
    env = env_of();
    g->order.target = 2;
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 0) == 7);
    OA_CHECK(g->cleared);

    reset();
    env = env_of();
    g->unit.motion = 1;
    g->order.limit = 4;
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->order.limit == 0);

    reset();
    env = env_of();
    g->unit.motion = 1;
    g->def.trait_flags = 0x800;
    g->order.count = 1;
    g->unit.pos_x = 100;
    g->unit.pos_y = 200;
    g->unit.pos_z = 300;
    g->random_state = 65536;
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 0) == 0);
    OA_CHECK(g->order.pos_x == 100);
    OA_CHECK(g->order.pos_y == 200);
    OA_CHECK(g->order.pos_z == 300 - 65536);
    OA_CHECK(named("bind-script") == 1);

    reset();
    env = env_of();
    g->unit.motion = 1;
    g->def.trait_flags = 0x800;
    g->order.target = 2;
    arm_alive(g->other);
    g->other_def.footprint_x = 3;
    g->other_def.footprint_z = 4;
    g->other.pos_x = 10;
    g->other.pos_y = 20;
    g->other.pos_z = 30;
    g->random_state = 65536;
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 0) == 0);
    OA_CHECK(g->order.pos_x == 10);
    OA_CHECK(g->order.pos_y == 20);
    OA_CHECK(g->order.pos_z == 30 - 2621440);

    reset();
    env = env_of();
    g->order.state = 1;
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 0x100) == 5);

    reset();
    env = env_of();
    g->order.state = 1;
    g->order.next = 1;
    arm_alive(g->unit);
    g->unit.flags |= ready_bit;
    g->unit.build_remaining = 0.f;
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 0) == 5);

    reset();
    env = env_of();
    g->order.state = 1;
    g->order.next = 1;
    arm_alive(g->unit);
    g->unit.flags |= ready_bit;
    g->unit.build_remaining = 0.f;
    g->unit.occupy_follow = 1;
    g->order.extra = 0;
    g->order.limit = 5;
    g->random_state = 7;
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 0) == 8);

    reset();
    env = env_of();
    g->order.state = 1;
    g->order.limit = 5;
    g->random_state = 7;
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 0) == 8);
    OA_CHECK(g->order.limit == 5);

    reset();
    env = env_of();
    g->order.state = 1;
    g->order.extra = 1;
    g->order.count = 2;
    g->unit.footprint_x = 1;
    g->order.target = 2;
    arm_alive(g->other);
    g->other_def.footprint_x = 3;
    g->other_def.footprint_z = 4;
    OA_CHECK(sim_order_attack_special(env, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(g->order.limit == 1);
    OA_CHECK(g->place_b == 174);
    OA_CHECK(g->place_c == 58);
    OA_CHECK(g->order.pieces == 0x2708u);
}

void test_seek() {
    std::printf("seek\n");
    reset();
    ReclaimEnv env = env_of();
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 5);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->other.flags |= order_bit;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 5);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->unit.carrier = 1;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 7);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->other_def.trait_flags = 0x800;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 8);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->other.footprint_x = 3;
    g->other.footprint_z = 1;
    g->unit.footprint_x = 4;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->order.count == 144);
    OA_CHECK(g->order.extra == 192);
    OA_CHECK(g->busy == 3);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->other.footprint_x = -2;
    g->other.footprint_z = -8;
    g->unit.footprint_x = 1;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 1);
    OA_CHECK(g->order.count == 16);
    OA_CHECK(g->order.extra == 64);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->unit.motion = 1;
    g->within = 1;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 0);
    OA_CHECK(g->within_mode == 1);
    OA_CHECK(g->within_limit == 4);
    OA_CHECK(g->order.marks == 0x8000000u);
    OA_CHECK(g->build.limit == -3);
    OA_CHECK(named("queue") == 1);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->unit.motion = 1;
    g->within = 1;
    g->order.marks = 0x8000000u;
    g->random_state = 4;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(named("rewrite") == 1);
    OA_CHECK(named("delay") == 1);
    OA_CHECK(named("allocate") == 0);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->order.marks = 0x8000000u;
    g->order.state = 2;
    g->random_state = 10;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 4);
    OA_CHECK(g->order.marks == 0u);
    OA_CHECK(g->order.state == 1);
    OA_CHECK(g->sleep_ticks == 1);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->other.credit_unit = 3;
    arm_alive(g->credit);
    g->other.type_index = 32;
    g->def.no_target = 2;
    g->def.bad_target_primary = 1;
    g->def.bad_target_secondary = 2;
    g->def.bad_target_special = 2;
    g->def.trait_flags = 0x10000;
    g->unit.flags = 0xc0000u | 0xc0000000u;
    g->unit.weapons[0].weapon = 1;
    g->unit.weapons[0].flags = 4;
    g->unit.weapons[1].weapon = 2;
    g->unit.weapons[1].flags = 4;
    g->unit.weapons[2].weapon = 3;
    g->unit.weapons[2].flags = 4;
    g->hold = 0x20000;
    g->unit.node_list = 0x11;
    g->unit.footprint_z = 4;
    g->order.state = 1;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0x10) == 2);
    OA_CHECK(g->weapon_units == 2);
    OA_CHECK(g->notes == 1);
    OA_CHECK((g->order.pieces & 0x718u) == 0x718u);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->other.credit_unit = 3;
    arm_alive(g->credit);
    g->other.type_index = 1;
    g->bad_words[0] = 2;
    g->def.no_target = 2;
    g->def.bad_target_primary = 1;
    g->def.bad_target_secondary = 2;
    g->def.bad_target_special = 2;
    g->def.trait_flags = 0x10000;
    g->unit.flags = 0xc0000u | 0xc0000000u;
    g->unit.weapons[0].weapon = 1;
    g->unit.weapons[0].flags = 4;
    g->unit.weapons[1].weapon = 2;
    g->unit.weapons[1].flags = 4;
    g->unit.weapons[2].weapon = 3;
    g->unit.weapons[2].flags = 4;
    g->hold = 0x20000;
    g->order.state = 1;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0x10) == 2);
    OA_CHECK(g->notes == 1);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->other.credit_unit = 3;
    arm_alive(g->credit);
    g->def.no_target = 2;
    g->unit.flags = 0xc0000000u | 1u;
    g->unit.weapons[0].weapon = 1;
    g->unit.weapons[0].flags = 4;
    g->unit.weapons[1].weapon = 2;
    g->unit.weapons[1].flags = 4;
    g->unit.weapons[2].weapon = 3;
    g->unit.weapons[2].flags = 4;
    g->hold = 0x20000;
    g->order.state = 1;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0x10) == 2);
    OA_CHECK(g->weapon_units == 0);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->other.credit_unit = 3;
    arm_alive(g->credit);
    g->def.no_target = 2;
    g->def.trait_flags = 0x10000;
    g->unit.flags = 0xc0000u | 0x40000000u;
    g->unit.weapons[0].weapon = 1;
    g->unit.weapons[0].flags = 4;
    g->unit.weapons[1].weapon = 2;
    g->unit.weapons[1].flags = 4;
    g->unit.weapons[2].weapon = 3;
    g->unit.weapons[2].flags = 4;
    g->hold = 0x20000;
    g->order.state = 1;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0x10) == 2);
    OA_CHECK(g->weapon_units == 0);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->unit.motion = 1;
    g->order.state = 1;
    g->link_b = 1;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 3);
    OA_CHECK(g->choose_code == 8);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->unit.motion = 1;
    g->order.state = 1;
    g->def.turn_in_place_rate = 100;
    g->def.water_multiplier = 655360;
    g->motion_mode = 0x1000;
    g->other.pos_z = 5 << 16;
    g->order.count = 5;
    g->order.extra = 5;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(named("queue") == 1);
    OA_CHECK(g->build.count == 32768);
    OA_CHECK(g->order.state == 1);
    OA_CHECK(g->sleep_ticks == 1);
    OA_CHECK(g->order.pieces == 0u);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->unit.motion = 1;
    g->order.state = 1;
    g->def.turn_in_place_rate = 999;
    g->other.motion = 0;
    g->random_state = 7;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0x700) == 1);
    OA_CHECK(named("queue") == 0);
    OA_CHECK(g->sleep_ticks == 19);
    OA_CHECK(g->order.pieces == 0u);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->unit.motion = 1;
    g->order.state = 1;
    g->def.turn_in_place_rate = 1;
    g->order.count = 0;
    g->order.extra = 1;
    g->random_state = 7;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(named("place") == 1);
    OA_CHECK(g->place_b == 1);
    OA_CHECK(g->place_c == 0);
    OA_CHECK((g->order.pieces & 0x718u) == 0x718u);

    reset();
    env = env_of();
    g->order.target = 2;
    arm_alive(g->other);
    g->unit.motion = 1;
    g->order.state = 1;
    g->other.node_list = 11;
    g->current.kind = 9;
    g->current.marks = 0x80000u;
    g->current.target = 3;
    g->link_a = 1;
    OA_CHECK(sim_order_move_seek_pickup(env, g->unit, g->def, g->order, 0) == 2);
    OA_CHECK(g->build.kind == 9);
    OA_CHECK(g->order.pieces == 0u);
    OA_CHECK(g->sleep_ticks == 1);
}

} // namespace

int main() {
    static Rig rig;
    g = &rig;
    OA_CHECK(oa::kingdoms::sim::orders::reclaim_orders_not_implemented.size() == 0);
#ifndef _WIN32
    expect_abort("feature at", abort_feature);
    expect_abort("random state", abort_random);
    expect_abort("null order", abort_null_order);
#endif
    test_resurrect();
    test_reclaim();
    test_step();
    test_standby();
    test_attack();
    test_seek();
    return oa::test::check_exit_status();
}

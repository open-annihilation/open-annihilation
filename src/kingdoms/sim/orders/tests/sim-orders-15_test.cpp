// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The order object and the queue on a unit.

#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace orders = oa::kingdoms::sim::orders;
using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using orders::FeatureAnimGate;
using orders::GoalStore;
using orders::KingdomsOrder;
using orders::ScriptKind;
using orders::OrderPlot;
using orders::OrderQueueEnv;
using orders::OrderStore;
using oa::kingdoms::oa_ref32;
using orders::SavedOrder;

constexpr uint32_t k_alive = 0x01000000u;

struct Rec {
    int release_piece = 0;
    uint32_t piece = 0;
    int script_piece = 0;
    uint32_t handler = 0;
    int script_code = 0;
    int clear_building = 0;
    int signal = 0;
    int signal_code = 0;
    int release_goal = 0;
    uint32_t released_goal = 0;
    int release_flag = 0;
    int replace = 0;
    uint32_t replaced = 0;
    uint32_t motion_goal = 0;
    int drop = 0;
    int drop_flag = 0;
    int activity = 0;
    int activity_code = 0;
    int activity_extra = 0;
    int circle = 0;
    int32_t circle_x = 0;
    int32_t circle_z = 0;
    uint32_t circle_extra = 0;
    int ring = 0;
    uint32_t ring_radius = 0;
    uint32_t ring_extra = 0;
    int rect = 0;
    uint32_t rect_first = 0;
    uint32_t rect_second = 0;
    uint32_t made_goal = 4;
    int key_exists = 0;
    char key[160]{};
    int stores = 0;
    char stored[64]{};
    uint32_t type_result = 0;
    int opens = 0;
    char opened[64]{};
    int seeks = 0;
    int reads = 0;
    int writes = 0;
    SavedOrder written{};
    SavedOrder incoming{};
    int32_t read_count = 0x52;
    const char* text = "Move";
    uint8_t named_kind = 3;
    KingdomsUnit* saved_unit = nullptr;
    uint32_t packed = 0;
    int restores = 0;
    int restore_code = 0;
    uint32_t restore_bytes = 0;
    char restore_key[40]{};
    uint32_t restore_token = 9;
    int goal_code = 0;
    int saves_goal = 0;
    char goal_key[40]{};
    int choices = 0;
    int last_mode = 0;
    uint8_t chosen = 4;
    uint8_t approach = 5;
    int finds = 0;
    char found[40]{};
    int32_t script_index = 12;
    int starts = 0;
    int32_t start_args[8]{};
    int sends = 0;
    int32_t send_args[7]{};
    int weapons = 0;
    int weapon_which = 0;
    uint32_t weapon_value = 3;
    int picks = 0;
    uint32_t pick_slot = 0;
    int pick_flag = 0;
    uint32_t pick_value = 9;
    int null_player = 0;
    const KingdomsUnitDef* definition = nullptr;
};

struct World {
    KingdomsGame game{};
    KingdomsUnit units[4]{};
    KingdomsUnitDef defs[9]{};
    KingdomsFeature features[8]{};
    FeatureAnimGate anims[2]{};
    KingdomsOrder orders[8]{};
    OrderStore store{};
    uint8_t goal_bytes[256]{};
    GoalStore goals{};
    ScriptKind kinds[16]{};
    const char* script_names[4]{};
    KingdomsPlayer player{};
    OrderQueueEnv env{};
    Rec rec{};
    int section = 1;

    void prepare();
    KingdomsOrder& place();
};

World g_world;

uint32_t token_of(int index) {
    return 0x1000u + static_cast<uint32_t>(index) * 0x138u;
}

void copy_text(char* dest, std::size_t size, const char* text) {
    if (text == nullptr) {
        dest[0] = '\0';
        return;
    }
    std::snprintf(dest, size, "%s", text);
}

KingdomsPlayer* on_player(void* ctx, oa_ref32) {
    auto* world = static_cast<World*>(ctx);
    if (world->rec.null_player != 0) {
        return nullptr;
    }
    return &world->player;
}

const KingdomsUnitDef* on_definition(void* ctx, oa_ref32) {
    return static_cast<World*>(ctx)->rec.definition;
}

const ScriptKind* on_script(void* ctx, uint8_t kind) {
    auto* world = static_cast<World*>(ctx);
    if (kind >= 16) {
        return nullptr;
    }
    return &world->kinds[kind];
}

uint8_t on_kind_name(void* ctx, const char* name) {
    auto* world = static_cast<World*>(ctx);
    if (std::strcmp(name, "GROUND_PICKUP") == 0) {
        return 9;
    }
    if (std::strcmp(name, "VTOL_PICKUP") == 0) {
        return 10;
    }
    if (std::strcmp(name, "Move_Seek_Pickup") == 0) {
        return 11;
    }
    return world->rec.named_kind;
}

void on_replace(void* ctx, KingdomsOrder& order, uint32_t goal) {
    auto* world = static_cast<World*>(ctx);
    world->rec.replace += 1;
    world->rec.replaced = goal;
    order.tail_b = goal;
    if (goal != 0) {
        order.tail_a &= 0xffffc8ffu;
    }
}

uint32_t on_motion_goal(void* ctx, const KingdomsUnit&) {
    return static_cast<World*>(ctx)->rec.motion_goal;
}

void on_release_goal(void* ctx, uint32_t goal, int32_t flag) {
    auto* world = static_cast<World*>(ctx);
    world->rec.release_goal += 1;
    world->rec.released_goal = goal;
    world->rec.release_flag = flag;
}

void on_release_piece(void* ctx, uint32_t piece) {
    auto* world = static_cast<World*>(ctx);
    world->rec.release_piece += 1;
    world->rec.piece = piece;
}

void on_script_piece(void* ctx, uint32_t handler, KingdomsUnit*, KingdomsOrder&, int32_t code) {
    auto* world = static_cast<World*>(ctx);
    world->rec.script_piece += 1;
    world->rec.handler = handler;
    world->rec.script_code = code;
}

void on_clear_building(void* ctx, KingdomsUnit*, KingdomsOrder&) {
    static_cast<World*>(ctx)->rec.clear_building += 1;
}

void on_signal(void* ctx, KingdomsUnit&, int32_t code) {
    auto* world = static_cast<World*>(ctx);
    world->rec.signal += 1;
    world->rec.signal_code = code;
}

void on_drop(void* ctx, KingdomsUnit&, int32_t flag) {
    auto* world = static_cast<World*>(ctx);
    world->rec.drop += 1;
    world->rec.drop_flag = flag;
}

void on_activity(void* ctx, KingdomsUnit&, int32_t code, int32_t extra) {
    auto* world = static_cast<World*>(ctx);
    world->rec.activity += 1;
    world->rec.activity_code = code;
    world->rec.activity_extra = extra;
}

int32_t on_key_exists(void* ctx, void*, const char* key) {
    auto* world = static_cast<World*>(ctx);
    copy_text(world->rec.key, sizeof world->rec.key, key);
    return world->rec.key_exists;
}

const char* on_read_string(void* ctx, void*, const char*) {
    return static_cast<World*>(ctx)->rec.text;
}

void on_store_string(void* ctx, void*, const char* key, const char* value) {
    auto* world = static_cast<World*>(ctx);
    world->rec.stores += 1;
    copy_text(world->rec.key, sizeof world->rec.key, key);
    copy_text(world->rec.stored, sizeof world->rec.stored, value);
}

uint32_t on_type_from_name(void* ctx, const char*) {
    return static_cast<World*>(ctx)->rec.type_result;
}

void on_open(void* ctx, void*, const char* name) {
    auto* world = static_cast<World*>(ctx);
    world->rec.opens += 1;
    copy_text(world->rec.opened, sizeof world->rec.opened, name);
}

void on_seek(void* ctx, void*, int32_t) {
    static_cast<World*>(ctx)->rec.seeks += 1;
}

int32_t on_read(void* ctx, void*, void* dest, int32_t) {
    auto* world = static_cast<World*>(ctx);
    world->rec.reads += 1;
    if (world->rec.read_count == 0x52) {
        std::memcpy(dest, &world->rec.incoming, 0x52);
    }
    return world->rec.read_count;
}

void on_write(void* ctx, void*, const void* src, int32_t size) {
    auto* world = static_cast<World*>(ctx);
    world->rec.writes += 1;
    OA_CHECK(size == 0x52);
    std::memcpy(&world->rec.written, src, 0x52);
}

KingdomsUnit* on_unit_from_saved(void* ctx, uint32_t packed, void*) {
    auto* world = static_cast<World*>(ctx);
    world->rec.packed = packed;
    return world->rec.saved_unit;
}

uint32_t on_restore(
    void* ctx, int32_t code, uint32_t, uint32_t bytes, KingdomsOrder&, void*, const char* key
) {
    auto* world = static_cast<World*>(ctx);
    world->rec.restores += 1;
    world->rec.restore_code = code;
    world->rec.restore_bytes = bytes;
    copy_text(world->rec.restore_key, sizeof world->rec.restore_key, key);
    return world->rec.restore_token;
}

int32_t on_goal_code(void* ctx, uint32_t) {
    return static_cast<World*>(ctx)->rec.goal_code;
}

void on_save_goal(void* ctx, uint32_t, KingdomsOrder&, void*, const char* key) {
    auto* world = static_cast<World*>(ctx);
    world->rec.saves_goal += 1;
    copy_text(world->rec.goal_key, sizeof world->rec.goal_key, key);
}

uint32_t on_circle(void* ctx, uint32_t, KingdomsOrder&, int32_t x, int32_t z, uint32_t extra) {
    auto* world = static_cast<World*>(ctx);
    world->rec.circle += 1;
    world->rec.circle_x = x;
    world->rec.circle_z = z;
    world->rec.circle_extra = extra;
    return world->rec.made_goal;
}

uint32_t on_ring(
    void* ctx, uint32_t, KingdomsOrder&, int32_t x, int32_t z, uint32_t radius, uint32_t extra
) {
    auto* world = static_cast<World*>(ctx);
    world->rec.ring += 1;
    world->rec.circle_x = x;
    world->rec.circle_z = z;
    world->rec.ring_radius = radius;
    world->rec.ring_extra = extra;
    return world->rec.made_goal;
}

uint32_t on_rect(void* ctx, uint32_t, KingdomsOrder&, uint32_t first, uint32_t second) {
    auto* world = static_cast<World*>(ctx);
    world->rec.rect += 1;
    world->rec.rect_first = first;
    world->rec.rect_second = second;
    return world->rec.made_goal;
}

uint8_t
on_choose(void* ctx, int32_t mode, KingdomsUnit&, const KingdomsUnit*, const int32_t*, int32_t) {
    auto* world = static_cast<World*>(ctx);
    world->rec.choices += 1;
    world->rec.last_mode = mode;
    if (mode == 2) {
        return world->rec.approach;
    }
    return world->rec.chosen;
}

int32_t on_find(void* ctx, const char* name) {
    auto* world = static_cast<World*>(ctx);
    world->rec.finds += 1;
    copy_text(world->rec.found, sizeof world->rec.found, name);
    return world->rec.script_index;
}

void on_start(
    void* ctx,
    int32_t index,
    int32_t a,
    int32_t b,
    int32_t c,
    int32_t d,
    int32_t e,
    int32_t f,
    int32_t g
) {
    auto* world = static_cast<World*>(ctx);
    world->rec.starts += 1;
    world->rec.start_args[0] = index;
    world->rec.start_args[1] = a;
    world->rec.start_args[2] = b;
    world->rec.start_args[3] = c;
    world->rec.start_args[4] = d;
    world->rec.start_args[5] = e;
    world->rec.start_args[6] = f;
    world->rec.start_args[7] = g;
}

void on_send(
    void* ctx, uint32_t unit, int32_t index, int32_t a, int32_t b, int32_t c, int32_t d, int32_t e
) {
    auto* world = static_cast<World*>(ctx);
    world->rec.sends += 1;
    world->rec.send_args[0] = static_cast<int32_t>(unit);
    world->rec.send_args[1] = index;
    world->rec.send_args[2] = a;
    world->rec.send_args[3] = b;
    world->rec.send_args[4] = c;
    world->rec.send_args[5] = d;
    world->rec.send_args[6] = e;
}

uint32_t on_weapon(void* ctx, KingdomsUnit&, int32_t which) {
    auto* world = static_cast<World*>(ctx);
    world->rec.weapons += 1;
    world->rec.weapon_which = which;
    return world->rec.weapon_value;
}

uint32_t on_pick(void* ctx, KingdomsUnit&, uint32_t slot, int32_t flag) {
    auto* world = static_cast<World*>(ctx);
    world->rec.picks += 1;
    world->rec.pick_slot = slot;
    world->rec.pick_flag = flag;
    return world->rec.pick_value;
}

void World::prepare() {
    rec = Rec{};
    game = KingdomsGame{};
    game.unit_array_begin = 0x1000;
    game.unit_array_end = 0x13a8;
    game.unit_def_count = 4;
    game.sim_tick = 42;
    game.feature_def_count = 4;
    game.map_tiles_x = 1;
    std::memset(units, 0, sizeof units);
    std::memset(defs, 0, sizeof defs);
    std::memset(features, 0, sizeof features);
    for (FeatureAnimGate& anim : anims)
        anim = {};
    for (KingdomsOrder& order : orders)
        order = {};
    for (ScriptKind& kind : kinds)
        kind = {};
    std::memset(goal_bytes, 0, sizeof goal_bytes);
    store.orders = orders;
    store.capacity = 8;
    store.used = 1;
    goals.bytes = goal_bytes;
    goals.capacity = 256;
    goals.used = 0;
    for (int i = 0; i < 4; ++i) {
        units[i].flags = k_alive;
        units[i].slot_index = static_cast<uint16_t>(i);
        units[i].seat = 1;
    }
    player = KingdomsPlayer{};
    player.occupied = 1;
    player.status = 1;
    script_names[0] = "Move";
    script_names[1] = "MobileBuild";
    script_names[2] = "VTOL_MobileBuild";
    script_names[3] = "BuildingBuild";
    env = OrderQueueEnv{};
    env.game = &game;
    env.units = units;
    env.unit_count = 4;
    env.unit_defs = defs;
    env.feature_defs = features;
    env.feature_anims = anims;
    env.script_names = script_names;
    env.script_name_count = 4;
    env.orders = &store;
    env.goals = &goals;
    env.hooks.context = this;
    env.hooks.player_from_ref = on_player;
    env.hooks.unit_definition = on_definition;
    env.hooks.script_at = on_script;
    env.hooks.kind_for_name = on_kind_name;
    env.hooks.replace_goal = on_replace;
    env.hooks.motion_goal = on_motion_goal;
    env.hooks.release_goal = on_release_goal;
    env.hooks.release_piece = on_release_piece;
    env.hooks.script_piece = on_script_piece;
    env.hooks.clear_building = on_clear_building;
    env.hooks.signal_effect = on_signal;
    env.hooks.drop_marked_orders = on_drop;
    env.hooks.send_unit_activity = on_activity;
    env.hooks.key_exists = on_key_exists;
    env.hooks.read_string = on_read_string;
    env.hooks.store_string = on_store_string;
    env.hooks.type_from_name = on_type_from_name;
    env.hooks.open_section = on_open;
    env.hooks.seek_section = on_seek;
    env.hooks.read_section = on_read;
    env.hooks.write_section = on_write;
    env.hooks.unit_from_saved = on_unit_from_saved;
    env.hooks.restore_goal = on_restore;
    env.hooks.goal_code = on_goal_code;
    env.hooks.save_goal = on_save_goal;
    env.hooks.make_circle = on_circle;
    env.hooks.make_ring = on_ring;
    env.hooks.make_rect = on_rect;
    env.hooks.choose_script = on_choose;
    env.hooks.find_script = on_find;
    env.hooks.start_script = on_start;
    env.hooks.send_script_call = on_send;
    env.hooks.weapon_slot = on_weapon;
    env.hooks.pick_nearby_slot = on_pick;
    rec.definition = &defs[0];
    rec.read_count = 0x52;
    rec.text = "Move";
    rec.named_kind = 3;
    rec.made_goal = 4;
    rec.restore_token = 9;
    rec.chosen = 4;
    rec.approach = 5;
    rec.script_index = 12;
    rec.weapon_value = 3;
    rec.pick_value = 9;
}

KingdomsOrder& World::place() {
    KingdomsOrder& order = orders[store.used];
    order = KingdomsOrder{};
    ++store.used;
    return order;
}

void bind_order(KingdomsOrder& order, int index) {
    order.bound = token_of(index);
}

#ifndef _WIN32
void expect_program_end(const char* expected, void (*call)()) {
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
        _exit(0);
    }
    close(pipe_fds[1]);
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void check_layout() {
    std::printf("not implemented %zu\n", orders::order_queue_not_implemented.size());
    OA_CHECK(orders::order_queue_not_implemented.size() == 0);
    OA_CHECK(sizeof(KingdomsOrder) == 0x72);
    OA_CHECK(offsetof(KingdomsOrder, kind) == 0x4);
    OA_CHECK(offsetof(KingdomsOrder, wake_tick) == 0xa);
    OA_CHECK(offsetof(KingdomsOrder, bound) == 0xe);
    OA_CHECK(offsetof(KingdomsOrder, callback_method) == 0x12);
    OA_CHECK(offsetof(KingdomsOrder, target) == 0x16);
    OA_CHECK(offsetof(KingdomsOrder, link_next) == 0x1a);
    OA_CHECK(offsetof(KingdomsOrder, self) == 0x1e);
    OA_CHECK(offsetof(KingdomsOrder, pos_x) == 0x22);
    OA_CHECK(offsetof(KingdomsOrder, mark_x) == 0x2e);
    OA_CHECK(offsetof(KingdomsOrder, span_a) == 0x36);
    OA_CHECK(offsetof(KingdomsOrder, count) == 0x4e);
    OA_CHECK(offsetof(KingdomsOrder, marks) == 0x5a);
    OA_CHECK(offsetof(KingdomsOrder, next) == 0x66);
    OA_CHECK(offsetof(KingdomsOrder, tail_b) == 0x6e);
    OA_CHECK(sizeof(ScriptKind) == 0x19);
    OA_CHECK(offsetof(ScriptKind, handler) == 0x4);
    OA_CHECK(offsetof(ScriptKind, marks) == 0x11);
    OA_CHECK(offsetof(ScriptKind, name) == 0x15);
    OA_CHECK(sizeof(SavedOrder) == 0x52);
    OA_CHECK(offsetof(SavedOrder, kind) == 0x8);
    OA_CHECK(offsetof(SavedOrder, tail_a) == 0x4e);
    OA_CHECK(sizeof(FeatureAnimGate) == 0x60);
    OA_CHECK(offsetof(FeatureAnimGate, allow) == 0x5d);
    OA_CHECK(sizeof(OrderPlot) == 14);
    OA_CHECK(offsetof(OrderPlot, feature) == 8);
    OA_CHECK(offsetof(OrderPlot, marks) == 0xc);
    OA_CHECK(sizeof(KingdomsFeature) == 0x140);
    OA_CHECK(offsetof(KingdomsFeature, flags) == 0x13c);
}

int32_t low_byte_mark(const OrderPlot* plot) {
    return orders::feature_low_byte_mark(plot, g_world.game, g_world.features, g_world.anims);
}

int32_t wide_mark(const OrderPlot* plot) {
    return orders::feature_wide_mark(plot, g_world.game, g_world.features, g_world.anims);
}

int32_t flight_mark(const OrderPlot* plot) {
    return orders::feature_flight_mark(plot, g_world.game, g_world.features, g_world.anims);
}

void check_features() {
    g_world.prepare();
    OA_CHECK(low_byte_mark(nullptr) == 0);
    OA_CHECK(wide_mark(nullptr) == 0);
    OA_CHECK(flight_mark(nullptr) == 0);

    OrderPlot plot{};
    plot.feature = 1;
    g_world.features[1].flags = 0x40;
    OA_CHECK(low_byte_mark(&plot) == 1);
    OA_CHECK(wide_mark(&plot) == 0);
    g_world.features[1].flags = 0x4000;
    OA_CHECK(low_byte_mark(&plot) == 0);
    g_world.features[1].flags = 0x140;
    OA_CHECK(low_byte_mark(&plot) == 1);
    g_world.features[1].flags = 0x3f;
    OA_CHECK(low_byte_mark(&plot) == 0);
    g_world.features[1].flags = 0x1000;
    OA_CHECK(wide_mark(&plot) == 1);
    OA_CHECK(low_byte_mark(&plot) == 0);
    g_world.features[1].flags = 0xfff;
    OA_CHECK(wide_mark(&plot) == 0);
    g_world.features[1].flags = 0x800;
    OA_CHECK(flight_mark(&plot) == 1);
    OA_CHECK(wide_mark(&plot) == 0);
    g_world.features[1].flags = 0x7ff;
    OA_CHECK(flight_mark(&plot) == 0);

    g_world.features[1].flags = 0x40 | 0x1000 | 0x800;
    plot.marks = 0x800;
    g_world.anims[0].allow = 0;
    OA_CHECK(low_byte_mark(&plot) == 0);
    OA_CHECK(wide_mark(&plot) == 0);
    OA_CHECK(flight_mark(&plot) == 0);
    plot.marks = 0x7ff;
    OA_CHECK(low_byte_mark(&plot) == 1);
    OA_CHECK(wide_mark(&plot) == 1);
    OA_CHECK(flight_mark(&plot) == 1);
    plot.marks = 0x800;
    g_world.anims[0].allow = 0x10;
    OA_CHECK(low_byte_mark(&plot) == 1);
    OA_CHECK(wide_mark(&plot) == 0);
    OA_CHECK(flight_mark(&plot) == 0);
    g_world.anims[0].allow = 0x40;
    OA_CHECK(wide_mark(&plot) == 1);
    OA_CHECK(low_byte_mark(&plot) == 0);
    g_world.anims[0].allow = 0x20;
    OA_CHECK(flight_mark(&plot) == 1);
    OA_CHECK(wide_mark(&plot) == 0);
    g_world.anims[0].allow = 0x1f;
    OA_CHECK(low_byte_mark(&plot) == 0);
    g_world.anims[0].allow = 0x3f;
    OA_CHECK(wide_mark(&plot) == 0);
    g_world.anims[0].allow = 0x1f;
    OA_CHECK(flight_mark(&plot) == 0);

    plot.marks = 0;
    plot.feature = 4;
    g_world.game.feature_def_count = 4;
    g_world.features[4].flags = 0x40;
    OA_CHECK(low_byte_mark(&plot) == 0);
    plot.feature = 3;
    g_world.features[3].flags = 0x40;
    OA_CHECK(low_byte_mark(&plot) == 1);

    OrderPlot continued[2]{};
    continued[1].feature = 0xfffe;
    continued[1].back_z = 1;
    continued[0].feature = 5;
    g_world.game.feature_def_count = 1;
    g_world.features[5].flags = 0x40;
    OA_CHECK(low_byte_mark(&continued[1]) == 1);
    continued[0].marks = 0x800;
    g_world.anims[0].allow = 0;
    OA_CHECK(low_byte_mark(&continued[1]) == 1);
    continued[1].feature = 0xfffd;
    OA_CHECK(low_byte_mark(&continued[1]) == 0);
    OrderPlot direct{};
    direct.feature = 5;
    g_world.game.feature_def_count = 1;
    OA_CHECK(low_byte_mark(&direct) == 0);

    auto many = std::make_unique<KingdomsFeature[]>(0x10000);
    g_world.game.feature_def_count = 0x10000;
    many[0xfff9].flags = 0x40;
    many[0xfffa].flags = 0x40;
    OrderPlot high{};
    high.feature = 0xfff9;
    OA_CHECK(orders::feature_low_byte_mark(&high, g_world.game, many.get(), nullptr) == 1);
    high.feature = 0xfffa;
    OA_CHECK(orders::feature_low_byte_mark(&high, g_world.game, many.get(), nullptr) == 0);
}

void check_construct_and_kind() {
    g_world.prepare();
    g_world.kinds[3].marks = 0x600;
    KingdomsOrder& built = g_world.place();
    const int32_t at[3] = {11, 22, 33};
    orders::order_construct(
        built, 3, &g_world.units[1], at, 4, 5, 6, 9, 8, 7, 4, 6, 2, g_world.env
    );
    OA_CHECK(built.kind == 3);
    OA_CHECK(built.self == 1);
    OA_CHECK(built.wake_tick == 0xffffffffu);
    OA_CHECK(built.opened_tick == 42);
    OA_CHECK(built.bound == 0);
    OA_CHECK(built.pos_x == 11);
    OA_CHECK(built.pos_y == 22);
    OA_CHECK(built.pos_z == 33);
    OA_CHECK(built.span_a == 4);
    OA_CHECK(built.span_d == 9);
    OA_CHECK(built.span_b == 8);
    OA_CHECK(built.span_e == 6);
    OA_CHECK(built.span_c == 2);
    OA_CHECK(built.span_f == 7);
    OA_CHECK(built.count == 4);
    OA_CHECK(built.extra == 5);
    OA_CHECK(built.limit == 6);
    OA_CHECK(built.marks == 0x600);
    OA_CHECK(built.target == 0x1138);
    OA_CHECK(g_world.units[1].callback_list == 1);
    OA_CHECK(built.link_next == 0);

    g_world.prepare();
    g_world.kinds[3].marks = 0x600;
    KingdomsOrder& cleared = g_world.place();
    orders::order_construct(cleared, 3, nullptr, nullptr, 0, 0, 0, 1, 2, 3, 4, 5, 6, g_world.env);
    OA_CHECK(cleared.marks == 0);
    OA_CHECK(cleared.pos_x == 0);
    OA_CHECK(cleared.target == 0);
    OA_CHECK(cleared.span_a == 1);
    OA_CHECK(cleared.span_f == 6);

    g_world.prepare();
    g_world.units[0].flags = k_alive | 0x1000u;
    g_world.kinds[2].marks = 0x600;
    KingdomsOrder& blocked = g_world.place();
    const int32_t pos[3] = {1, 2, 3};
    orders::order_construct(
        blocked, 2, &g_world.units[0], pos, 0, 0, 0, 0, 0, 0, 0, 0, 0, g_world.env
    );
    OA_CHECK(blocked.marks == 0x400);
    OA_CHECK(g_world.units[0].callback_list == 0);

    g_world.prepare();
    KingdomsOrder& retarget = g_world.place();
    retarget.marks = 0x601;
    g_world.kinds[4].marks = 0xa01;
    orders::order_set_kind(retarget, 4, g_world.env);
    OA_CHECK(retarget.kind == 4);
    OA_CHECK(retarget.marks == 0xe01);
    retarget.marks = 0x601;
    g_world.kinds[4].marks = 0;
    orders::order_set_kind(retarget, 4, g_world.env);
    OA_CHECK(retarget.marks == 0x600);
}

void check_destroy() {
    g_world.prepare();
    KingdomsOrder& order = g_world.place();
    order.kind = 1;
    order.link_pad = 0x55;
    order.pieces = 2;
    order.marks = 0x200000;
    g_world.kinds[1].handler = 0x11;
    bind_order(order, 0);
    g_world.units[0].motion = 1;
    order.tail_b = 7;
    g_world.rec.motion_goal = 3;
    orders::order_destroy(order, g_world.env);
    OA_CHECK(g_world.rec.release_piece == 1);
    OA_CHECK(g_world.rec.piece == 0x55);
    OA_CHECK(g_world.rec.script_piece == 1);
    OA_CHECK(g_world.rec.handler == 0x11);
    OA_CHECK(g_world.rec.script_code == 2);
    OA_CHECK(g_world.rec.clear_building == 1);
    OA_CHECK(g_world.rec.release_goal == 1);
    OA_CHECK(g_world.rec.released_goal == 7);
    OA_CHECK(g_world.rec.release_flag == 1);
    OA_CHECK(order.tail_b == 0);
    OA_CHECK(g_world.rec.signal == 1);
    OA_CHECK(g_world.rec.signal_code == 3);

    g_world.prepare();
    KingdomsOrder& matched = g_world.place();
    matched.kind = 1;
    matched.pieces = 1;
    matched.marks = 0x8000;
    bind_order(matched, 0);
    g_world.units[0].motion = 1;
    matched.tail_b = 7;
    g_world.rec.motion_goal = 7;
    orders::order_destroy(matched, g_world.env);
    OA_CHECK(g_world.rec.script_piece == 0);
    OA_CHECK(g_world.rec.release_goal == 0);
    OA_CHECK(g_world.rec.replace == 1);
    OA_CHECK(g_world.rec.replaced == 0);
    OA_CHECK(g_world.rec.signal == 0);

    g_world.prepare();
    KingdomsOrder& quiet = g_world.place();
    quiet.kind = 0;
    bind_order(quiet, 1);
    orders::order_destroy(quiet, g_world.env);
    OA_CHECK(g_world.rec.release_piece == 0);
    OA_CHECK(g_world.rec.signal == 1);
    OA_CHECK(g_world.rec.signal_code == 3);
}

void check_queue() {
    g_world.prepare();
    KingdomsOrder& order = g_world.place();
    order.kind = 1;
    orders::order_insert_in_queue(g_world.units[0], &order, nullptr, g_world.env);
    OA_CHECK(g_world.units[0].node_list == 1);
    OA_CHECK(order.bound == 0x1000);
    OA_CHECK(order.next == 0);

    g_world.prepare();
    g_world.player.status = 2;
    KingdomsOrder& second = g_world.place();
    second.kind = 1;
    orders::order_queue_front_or_drop(g_world.units[0], &second, g_world.env);
    OA_CHECK(g_world.units[0].node_list == 1);

    g_world.prepare();
    g_world.player.occupied = 0;
    KingdomsOrder& rejected = g_world.place();
    rejected.kind = 1;
    rejected.link_pad = 8;
    orders::order_insert_in_queue(g_world.units[0], &rejected, nullptr, g_world.env);
    OA_CHECK(g_world.units[0].node_list == 0);
    OA_CHECK(g_world.rec.release_piece == 1);

    g_world.prepare();
    g_world.player.status = 3;
    KingdomsOrder& bad_status = g_world.place();
    bad_status.kind = 1;
    bad_status.link_pad = 8;
    orders::order_insert_in_queue(g_world.units[0], &bad_status, nullptr, g_world.env);
    OA_CHECK(g_world.rec.release_piece == 1);
    OA_CHECK(g_world.units[0].node_list == 0);

    g_world.prepare();
    g_world.units[0].flags = k_alive | 0x1000u;
    KingdomsOrder& blocked = g_world.place();
    blocked.kind = 1;
    blocked.link_pad = 8;
    orders::order_insert_in_queue(g_world.units[0], &blocked, nullptr, g_world.env);
    OA_CHECK(g_world.rec.release_piece == 1);

    g_world.prepare();
    KingdomsOrder& head = g_world.place();
    KingdomsOrder& tail = g_world.place();
    KingdomsOrder& inserted = g_world.place();
    head.kind = 1;
    tail.kind = 1;
    inserted.kind = 1;
    head.next = 2;
    tail.marks = 0x2000;
    tail.state = 9;
    tail.pieces = 9;
    g_world.units[0].node_list = 1;
    g_world.units[0].activity = 0x10;
    g_world.units[0].script_bits = 1;
    orders::order_insert_in_queue(g_world.units[0], &inserted, &head, g_world.env);
    OA_CHECK(head.next == 3);
    OA_CHECK(inserted.next == 2);
    OA_CHECK(inserted.marks == 0x2000);
    OA_CHECK(tail.state == 0);
    OA_CHECK(tail.pieces == 0);
    OA_CHECK(g_world.rec.activity == 1);
    OA_CHECK(g_world.rec.activity_code == 8);
    OA_CHECK(g_world.rec.activity_extra == 0);

    g_world.prepare();
    g_world.kinds[2].marks = 0x20000;
    KingdomsOrder& flagged = g_world.place();
    orders::order_construct(flagged, 2, nullptr, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, g_world.env);
    orders::order_queue_at_head(g_world.units[0], &flagged, g_world.env);
    OA_CHECK(g_world.units[0].node_list == 0);
    OA_CHECK(g_world.units[0].flagged_node_list == 1);
    OA_CHECK((flagged.marks & 0x20000u) != 0);

    g_world.prepare();
    KingdomsOrder& kept = g_world.place();
    KingdomsOrder& older = g_world.place();
    kept.kind = 1;
    older.kind = 1;
    kept.next = 2;
    older.marks = 0x1000;
    g_world.units[0].node_list = 1;
    KingdomsOrder& interrupting = g_world.place();
    interrupting.kind = 1;
    orders::order_queue_interrupt(g_world.units[0], &interrupting, g_world.env);
    OA_CHECK(older.marks == 0);
    OA_CHECK(older.next == 3);
    OA_CHECK(interrupting.next == 0);
    OA_CHECK(interrupting.marks == 0x1000);
    OA_CHECK(interrupting.bound == 0x1000);

    g_world.prepare();
    KingdomsOrder& primary = g_world.place();
    KingdomsOrder& extra = g_world.place();
    primary.kind = 1;
    extra.kind = 1;
    extra.link_pad = 4;
    primary.next = 2;
    g_world.units[0].node_list = 1;
    orders::order_unlink_and_destroy(g_world.units[0], extra, g_world.env);
    OA_CHECK(primary.next == 0);
    OA_CHECK(g_world.rec.release_piece == 1);
    OA_CHECK(g_world.rec.signal == 0);

    g_world.prepare();
    KingdomsOrder& only = g_world.place();
    only.kind = 1;
    bind_order(only, 0);
    g_world.units[0].node_list = 1;
    orders::order_unlink_and_destroy(g_world.units[0], only, g_world.env);
    OA_CHECK(g_world.units[0].node_list == 0);
    OA_CHECK(g_world.rec.signal == 1);

    g_world.prepare();
    KingdomsOrder& missing = g_world.place();
    missing.kind = 1;
    missing.link_pad = 6;
    orders::order_unlink_and_destroy(g_world.units[0], missing, g_world.env);
    OA_CHECK(g_world.rec.release_piece == 0);
    OA_CHECK(missing.kind == 1);

    g_world.prepare();
    KingdomsOrder& first = g_world.place();
    KingdomsOrder& mid = g_world.place();
    KingdomsOrder& last = g_world.place();
    first.kind = 1;
    mid.kind = 1;
    last.kind = 1;
    first.next = 2;
    mid.next = 3;
    g_world.units[0].node_list = 1;
    orders::order_move_to_queue_tail(g_world.units[0], &first, g_world.env);
    OA_CHECK(g_world.units[0].node_list == 2);
    OA_CHECK(mid.next == 3);
    OA_CHECK(last.next == 1);
    OA_CHECK(first.next == 0);

    g_world.prepare();
    KingdomsOrder& parked_mark = g_world.place();
    parked_mark.kind = 1;
    parked_mark.marks = 0x4000;
    KingdomsOrder& later = g_world.place();
    later.kind = 1;
    parked_mark.next = 2;
    g_world.units[0].node_list = 1;
    KingdomsOrder& caller = g_world.place();
    caller.kind = 1;
    const uint32_t used_before = g_world.store.used;
    orders::order_ensure_parked(g_world.units[0], caller, g_world.env);
    OA_CHECK(caller.marks == 0x4000);
    OA_CHECK(g_world.store.used == used_before);

    g_world.prepare();
    g_world.units[0].pos_x = 11;
    g_world.units[0].pos_y = 22;
    g_world.units[0].pos_z = 33;
    KingdomsOrder& source = g_world.place();
    source.kind = 1;
    orders::order_ensure_parked(g_world.units[0], source, g_world.env);
    OA_CHECK(source.marks == 0x4000);
    OA_CHECK(g_world.units[0].node_list == 2);
    OA_CHECK(g_world.orders[2].kind == 1);
    OA_CHECK(g_world.orders[2].pos_x == 11);
    OA_CHECK(g_world.orders[2].pos_y == 22);
    OA_CHECK(g_world.orders[2].pos_z == 33);
    OA_CHECK(g_world.orders[2].count == 0);
    OA_CHECK(g_world.orders[2].bound == 0x1000);
}

void check_issue_and_goals() {
    g_world.prepare();
    const int32_t from[3] = {5, 6, 7};
    const int32_t to[3] = {1, 2, 3};
    orders::order_issue_built(
        1, 0, g_world.units[0], nullptr, nullptr, 8, 9, 0, 1, from, to, g_world.env
    );
    OA_CHECK(g_world.rec.drop == 1);
    OA_CHECK(g_world.rec.drop_flag == 0);
    KingdomsOrder& issued = g_world.orders[1];
    OA_CHECK(issued.kind == 1);
    OA_CHECK(issued.span_a == 1);
    OA_CHECK(issued.span_d == 5);
    OA_CHECK(issued.span_c == 3);
    OA_CHECK(issued.span_f == 7);
    OA_CHECK(issued.span_b == 6);
    OA_CHECK(issued.span_e == 2);
    OA_CHECK(issued.count == 8);
    OA_CHECK(issued.extra == 9);
    OA_CHECK(issued.limit == 0);
    OA_CHECK(issued.marks == 0x801001);
    OA_CHECK(g_world.units[0].node_list == 1);

    g_world.prepare();
    g_world.kinds[1].marks = 0x40;
    orders::order_issue_built(
        1, 0, g_world.units[0], nullptr, nullptr, 0, 0, 1, 1, from, to, g_world.env
    );
    OA_CHECK(g_world.rec.drop == 0);
    OA_CHECK(g_world.orders[1].marks == 0x800041);

    g_world.prepare();
    KingdomsOrder& marked = g_world.place();
    marked.kind = 1;
    marked.marks = 0x2000;
    g_world.units[0].node_list = 1;
    orders::order_issue_built(
        2, 1, g_world.units[0], nullptr, nullptr, 0, 0, 0, 0, nullptr, nullptr, g_world.env
    );
    OA_CHECK(g_world.rec.drop == 0);
    OA_CHECK(g_world.units[0].node_list == 2);
    OA_CHECK(g_world.orders[2].marks == 0x1001);
    OA_CHECK(marked.kind == 1);

    g_world.prepare();
    const uint32_t before = g_world.store.used;
    orders::order_issue_built(
        0, 0, g_world.units[0], nullptr, nullptr, 0, 0, 0, 0, nullptr, nullptr, g_world.env
    );
    OA_CHECK(g_world.store.used == before);
    orders::order_issue_built(
        1, 0, g_world.units[0], nullptr, nullptr, 0, 0, 0, 1, nullptr, nullptr, g_world.env
    );
    OA_CHECK(g_world.store.used == before);

    g_world.prepare();
    KingdomsOrder& goal = g_world.place();
    goal.kind = 1;
    bind_order(goal, 0);
    goal.tail_a = 0xffffffffu;
    const int32_t at[3] = {10, 20, 30};
    orders::order_attach_circle(goal, at, 7, g_world.env);
    OA_CHECK(g_world.goals.used == 0x14);
    OA_CHECK(g_world.rec.circle == 1);
    OA_CHECK(g_world.rec.circle_x == 10);
    OA_CHECK(g_world.rec.circle_z == 30);
    OA_CHECK(g_world.rec.circle_extra == 7);
    OA_CHECK(goal.tail_b == 4);
    OA_CHECK(goal.tail_a == 0xffffc8ffu);

    g_world.prepare();
    KingdomsOrder& ring = g_world.place();
    ring.kind = 1;
    bind_order(ring, 0);
    orders::order_attach_ring(ring, at, 15, 6, g_world.env);
    OA_CHECK(g_world.goals.used == 0x18);
    OA_CHECK(g_world.rec.ring == 1);
    OA_CHECK(g_world.rec.ring_radius == 15);
    OA_CHECK(g_world.rec.ring_extra == 6);
    OA_CHECK(g_world.rec.circle_x == 10);
    OA_CHECK(g_world.rec.circle_z == 30);

    g_world.prepare();
    KingdomsOrder& rect = g_world.place();
    rect.kind = 1;
    bind_order(rect, 0);
    orders::order_attach_rect(rect, 21, 22, g_world.env);
    OA_CHECK(g_world.goals.used == 0x18);
    OA_CHECK(g_world.rec.rect_first == 21);
    OA_CHECK(g_world.rec.rect_second == 22);

    g_world.prepare();
    g_world.defs[0].trait_flags = 0x800;
    KingdomsOrder& flying = g_world.place();
    flying.kind = 1;
    bind_order(flying, 0);
    flying.tail_b = 3;
    orders::order_attach_circle(flying, at, 1, g_world.env);
    OA_CHECK(g_world.rec.circle == 0);
    OA_CHECK(g_world.goals.used == 0);
    OA_CHECK(g_world.rec.replace == 1);
    OA_CHECK(flying.tail_b == 0);

    g_world.prepare();
    g_world.goals.capacity = 0;
    KingdomsOrder& full = g_world.place();
    full.kind = 1;
    bind_order(full, 0);
    orders::order_attach_circle(full, at, 1, g_world.env);
    OA_CHECK(g_world.rec.circle == 0);
    OA_CHECK(g_world.rec.replace == 1);
    OA_CHECK(g_world.rec.replaced == 0);
}

void check_names_and_save() {
    g_world.prepare();
    int section = 1;
    orders::sim_save_unit_type_name(&section, 7, g_world.env);
    OA_CHECK(std::strcmp(g_world.rec.key, "UTYPENAME   7") == 0);
    OA_CHECK(g_world.rec.stores == 0);
    std::snprintf(g_world.defs[7].unitname, 32, "Archer");
    g_world.game.unit_def_count = 8;
    orders::sim_save_unit_type_name(&section, 7, g_world.env);
    OA_CHECK(g_world.rec.stores == 1);
    OA_CHECK(std::strcmp(g_world.rec.stored, "Archer") == 0);
    g_world.rec.stores = 0;
    g_world.rec.key_exists = 1;
    orders::sim_save_unit_type_name(&section, 7, g_world.env);
    OA_CHECK(g_world.rec.stores == 0);
    g_world.rec.key_exists = 0;
    orders::sim_save_unit_type_name(&section, 0, g_world.env);
    OA_CHECK(g_world.rec.stores == 0);
    orders::sim_save_unit_type_name(&section, 8, g_world.env);
    OA_CHECK(g_world.rec.stores == 0);

    g_world.prepare();
    g_world.rec.key_exists = 1;
    g_world.rec.type_result = 0x10001;
    OA_CHECK(orders::sim_lookup_unit_type_name(&section, 7, g_world.env) == 0x10001);
    OA_CHECK(std::strcmp(g_world.rec.key, "UTYPENAME   7") == 0);

    g_world.prepare();
    g_world.game.unit_def_count = 1;
    OA_CHECK(orders::sim_lookup_unit_type_name(&section, 0, g_world.env) == 0);

    g_world.prepare();
    g_world.game.unit_def_count = 3;
    g_world.defs[0].trait_flags = 0x80;
    g_world.defs[1].trait_flags = 0;
    OA_CHECK(orders::sim_lookup_unit_type_name(&section, 0, g_world.env) == 0);
    OA_CHECK(orders::sim_lookup_unit_type_name(&section, 0x10000u, g_world.env) == 0);

    g_world.prepare();
    g_world.game.unit_def_count = 2;
    g_world.defs[1].trait_flags = 0x80;
    g_world.defs[2].trait_flags = 0;
    OA_CHECK(orders::sim_lookup_unit_type_name(&section, 0, g_world.env) == 0);

    g_world.prepare();
    g_world.game.unit_def_count = 4;
    g_world.defs[1].trait_flags = 0x80;
    g_world.defs[2].trait_flags = 0;
    g_world.defs[3].trait_flags = 0;
    OA_CHECK(orders::sim_lookup_unit_type_name(&section, 1, g_world.env) == 2);

    g_world.prepare();
    KingdomsOrder& parsed = g_world.place();
    g_world.rec.read_count = 10;
    orders::sim_parse_build_script(parsed, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(g_world.rec.opens == 1);
    OA_CHECK(g_world.rec.seeks == 1);
    OA_CHECK(parsed.kind == 0);

    g_world.prepare();
    char too_long[33];
    std::memset(too_long, 'a', 32);
    too_long[32] = '\0';
    KingdomsOrder& long_name = g_world.place();
    orders::sim_parse_build_script(long_name, &g_world.units[1], &section, too_long, g_world.env);
    OA_CHECK(g_world.rec.opens == 0);
    char accepted[32];
    std::memset(accepted, 'b', 31);
    accepted[31] = '\0';
    orders::sim_parse_build_script(long_name, &g_world.units[1], &section, accepted, g_world.env);
    OA_CHECK(g_world.rec.opens == 1);

    g_world.prepare();
    g_world.rec.incoming.unit_slot = 1;
    g_world.rec.incoming.target_slot = 0;
    g_world.rec.incoming.goal_code = 0;
    g_world.rec.incoming.count = 5;
    g_world.rec.incoming.state = 3;
    g_world.rec.incoming.pos_x = 70;
    g_world.rec.incoming.mark = 0x56781234;
    g_world.rec.incoming.tail_a = 99;
    g_world.kinds[3].name = 0;
    KingdomsOrder& filled = g_world.place();
    orders::sim_parse_build_script(filled, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(filled.kind == 3);
    OA_CHECK(filled.bound == 0x1138);
    OA_CHECK(filled.state == 3);
    OA_CHECK(filled.pos_x == 70);
    OA_CHECK(filled.mark_x == 0x1234);
    OA_CHECK(filled.mark_z == 0x5678);
    OA_CHECK(filled.count == 5);
    OA_CHECK(filled.tail_a == 99);
    OA_CHECK(filled.tail_b == 0);
    OA_CHECK(filled.opened_tick == 42);

    g_world.prepare();
    g_world.rec.incoming.unit_slot = 1;
    g_world.rec.incoming.count = 5;
    g_world.rec.incoming.goal_code = 0;
    g_world.kinds[3].name = 1;
    g_world.game.unit_def_count = 2;
    KingdomsOrder& build = g_world.place();
    orders::sim_parse_build_script(build, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(build.count == 0);
    g_world.kinds[3].name = 2;
    g_world.rec.incoming.count = 5;
    orders::sim_parse_build_script(build, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(build.count == 0);
    g_world.kinds[3].name = 3;
    g_world.rec.incoming.count = 5;
    orders::sim_parse_build_script(build, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(build.count == 0);

    g_world.prepare();
    g_world.rec.incoming.unit_slot = 1;
    g_world.rec.incoming.goal_code = 2;
    g_world.kinds[3].name = 0;
    KingdomsOrder& goal = g_world.place();
    orders::sim_parse_build_script(goal, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(g_world.goals.used == 0x38);
    OA_CHECK(g_world.rec.restores == 1);
    OA_CHECK(g_world.rec.restore_code == 2);
    OA_CHECK(g_world.rec.restore_bytes == 0x36);
    OA_CHECK(std::strcmp(g_world.rec.restore_key, "ordg") == 0);
    OA_CHECK(goal.tail_b == 9);

    g_world.prepare();
    g_world.rec.incoming.unit_slot = 1;
    g_world.rec.incoming.goal_code = 4;
    KingdomsOrder& small = g_world.place();
    orders::sim_parse_build_script(small, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(g_world.rec.restore_bytes == 0x14);
    g_world.prepare();
    g_world.rec.incoming.unit_slot = 1;
    g_world.rec.incoming.goal_code = 3;
    KingdomsOrder& mid = g_world.place();
    orders::sim_parse_build_script(mid, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(g_world.rec.restore_bytes == 0x2c);
    g_world.prepare();
    g_world.rec.incoming.unit_slot = 1;
    g_world.rec.incoming.goal_code = 6;
    KingdomsOrder& wide = g_world.place();
    orders::sim_parse_build_script(wide, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(g_world.rec.restore_bytes == 0x18);

    g_world.prepare();
    g_world.rec.incoming.unit_slot = 1;
    g_world.rec.incoming.goal_code = 1;
    KingdomsOrder& dropped = g_world.place();
    orders::sim_parse_build_script(dropped, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(dropped.kind == 0);
    OA_CHECK(dropped.tail_b == 0);
    OA_CHECK(g_world.rec.restores == 0);
    g_world.prepare();
    g_world.rec.incoming.unit_slot = 1;
    g_world.rec.incoming.goal_code = 7;
    KingdomsOrder& other = g_world.place();
    orders::sim_parse_build_script(other, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(other.kind == 0);

    g_world.prepare();
    g_world.rec.incoming.unit_slot = 1;
    g_world.rec.incoming.target_slot = 2;
    g_world.rec.saved_unit = nullptr;
    KingdomsOrder& unlinked = g_world.place();
    orders::sim_parse_build_script(unlinked, &g_world.units[1], &section, "ord", g_world.env);
    OA_CHECK(unlinked.kind == 0);
    OA_CHECK(unlinked.pos_x == 0);
    OA_CHECK(g_world.rec.packed == 2);

    g_world.prepare();
    KingdomsOrder& saved = g_world.place();
    saved.kind = 3;
    saved.state = 4;
    saved.mark_x = 0x1234;
    saved.mark_z = 0x5678;
    saved.count = 2;
    saved.tail_a = 99;
    saved.tail_b = 8;
    bind_order(saved, 1);
    g_world.units[1].slot_index = 4;
    g_world.units[0].slot_index = 4;
    g_world.kinds[3].name = 1;
    g_world.rec.goal_code = 4;
    std::snprintf(g_world.defs[2].unitname, 32, "Archer");
    g_world.game.unit_def_count = 8;
    OA_CHECK(
        orders::sim_lookup_build_script(saved, g_world.units[0], &section, "ord", g_world.env) == 1
    );
    OA_CHECK(g_world.rec.writes == 1);
    OA_CHECK(g_world.rec.written.unit_slot == 4);
    OA_CHECK(g_world.rec.written.kind == 3);
    OA_CHECK(g_world.rec.written.state == 4);
    OA_CHECK(g_world.rec.written.mark == 0x56781234u);
    OA_CHECK(g_world.rec.written.count == 2);
    OA_CHECK(g_world.rec.written.tail_a == 99);
    OA_CHECK(g_world.rec.written.goal_code == 4);
    OA_CHECK(std::strcmp(g_world.rec.opened, "ord") == 0);
    OA_CHECK(g_world.rec.stores == 2);
    OA_CHECK(std::strcmp(g_world.rec.goal_key, "ordg") == 0);
    OA_CHECK(g_world.rec.saves_goal == 1);

    g_world.prepare();
    KingdomsOrder& dead = g_world.place();
    dead.kind = 1;
    bind_order(dead, 1);
    g_world.units[1].flags = 0;
    g_world.units[1].slot_index = 4;
    g_world.units[0].slot_index = 4;
    g_world.kinds[1].name = 0;
    OA_CHECK(
        orders::sim_lookup_build_script(dead, g_world.units[0], &section, "ord", g_world.env) == 1
    );
    OA_CHECK(g_world.rec.written.unit_slot == 0);

    g_world.prepare();
    KingdomsOrder& mismatch = g_world.place();
    bind_order(mismatch, 1);
    g_world.units[1].slot_index = 4;
    g_world.units[0].slot_index = 5;
    OA_CHECK(
        orders::sim_lookup_build_script(mismatch, g_world.units[0], &section, "ord", g_world.env) ==
        0
    );
    OA_CHECK(g_world.rec.writes == 0);
}

KingdomsOrder& queued_pickup(uint8_t kind, int32_t x, int32_t z) {
    KingdomsOrder& order = g_world.place();
    order.kind = kind;
    order.pos_x = x;
    order.pos_z = z;
    order.count = 1;
    g_world.units[0].node_list = 1;
    return order;
}

void check_pickup_and_chosen() {
    g_world.prepare();
    const int32_t inside[3] = {0x100000, 0, 0};
    KingdomsOrder& hit = queued_pickup(1, 0, 0);
    hit.target = 0x1138;
    OA_CHECK(
        orders::sim_issue_pickup(
            1, 1, 0, g_world.units[0], &g_world.units[1], inside, 1, 0, 0, 0, g_world.env
        ) == 1
    );
    OA_CHECK(g_world.units[0].node_list == 0);
    OA_CHECK(g_world.store.used == 2);

    g_world.prepare();
    queued_pickup(1, 0, 0);
    const int32_t outside[3] = {0x100001, 0, 0};
    OA_CHECK(
        orders::sim_issue_pickup(
            1, 1, 1, g_world.units[0], nullptr, outside, 1, 0, 0, 0, g_world.env
        ) == 0
    );
    OA_CHECK(g_world.units[0].node_list == 2);
    OA_CHECK(g_world.orders[2].next == 1);
    OA_CHECK(g_world.orders[1].kind == 1);
    OA_CHECK(g_world.store.used == 3);

    g_world.prepare();
    queued_pickup(1, 0, 0);
    const int32_t edge[3] = {-0x100000, 0, 0};
    OA_CHECK(
        orders::sim_issue_pickup(
            1, 1, 0, g_world.units[0], nullptr, edge, 1, 0, 1, 0, g_world.env
        ) == 0
    );
    OA_CHECK(g_world.units[0].node_list == 1);
    OA_CHECK(g_world.store.used == 2);

    g_world.prepare();
    g_world.defs[1].footprint_x = 3;
    g_world.defs[1].footprint_z = 1;
    g_world.defs[2].footprint_x = 3;
    g_world.defs[2].footprint_z = 1;
    queued_pickup(1, 0x280000, 0);
    const int32_t origin[3] = {0, 0, 0};
    OA_CHECK(
        orders::sim_issue_pickup(
            1, 1, 1, g_world.units[0], nullptr, origin, 2, 0, 1, 1, g_world.env
        ) == 0
    );
    OA_CHECK(g_world.units[0].node_list == 1);
    OA_CHECK(g_world.store.used == 2);

    g_world.prepare();
    g_world.defs[1].footprint_x = 3;
    g_world.defs[1].footprint_z = 1;
    g_world.defs[2].footprint_x = 3;
    g_world.defs[2].footprint_z = 1;
    queued_pickup(1, 0x180000, 0);
    OA_CHECK(
        orders::sim_issue_pickup(
            1, 1, 1, g_world.units[0], nullptr, origin, 2, 0, 1, 1, g_world.env
        ) == 0
    );
    OA_CHECK(g_world.units[0].node_list == 1);
    OA_CHECK(g_world.store.used == 2);

    g_world.prepare();
    g_world.defs[1].footprint_x = 2;
    g_world.defs[1].footprint_z = 1;
    g_world.defs[2].footprint_x = 2;
    g_world.defs[2].footprint_z = 1;
    queued_pickup(1, 0x180000, 0);
    OA_CHECK(
        orders::sim_issue_pickup(
            1, 1, 1, g_world.units[0], nullptr, origin, 2, 0, 1, 1, g_world.env
        ) == 0
    );
    OA_CHECK(g_world.store.used == 3);

    g_world.prepare();
    g_world.defs[1].footprint_x = 1;
    g_world.defs[1].footprint_z = 1;
    g_world.defs[2].footprint_x = 1;
    g_world.defs[2].footprint_z = 1;
    queued_pickup(1, 0x180000, 0);
    OA_CHECK(
        orders::sim_issue_pickup(
            1, 1, 1, g_world.units[0], nullptr, origin, 2, 0, 1, 1, g_world.env
        ) == 0
    );
    OA_CHECK(g_world.store.used == 3);

    g_world.prepare();
    g_world.defs[1].footprint_x = 3;
    g_world.defs[1].footprint_z = 1;
    g_world.defs[2].footprint_x = 3;
    g_world.defs[2].footprint_z = 1;
    queued_pickup(1, 0xfffff, 0);
    const int32_t far[3] = {0x300000, 0, 0};
    OA_CHECK(
        orders::sim_issue_pickup(
            1, 1, 1, g_world.units[0], nullptr, far, 2, 0, 1, 1, g_world.env
        ) == 0
    );
    OA_CHECK(g_world.store.used == 3);

    g_world.prepare();
    orders::sim_issue_pickup(
        9, 0, 0, g_world.units[0], &g_world.units[1], nullptr, 0, 0, 0, 0, g_world.env
    );
    OA_CHECK(g_world.orders[1].kind == 9);
    OA_CHECK(g_world.orders[1].bound == 0x1000);
    OA_CHECK(g_world.orders[2].kind == 11);
    OA_CHECK(g_world.orders[2].bound == 0x1138);
    OA_CHECK(g_world.units[1].node_list == 2);

    g_world.prepare();
    g_world.units[0].flags = k_alive | 0x10000u | 0x80000u;
    g_world.units[1].flags = k_alive;
    g_world.kinds[4].marks = 0x200;
    OA_CHECK(
        orders::sim_queue_chosen_order(
            g_world.units[0], g_world.units[1], 0, nullptr, 5, 0, g_world.env
        ) == 1
    );
    OA_CHECK(g_world.rec.choices == 1);
    OA_CHECK(g_world.rec.last_mode == 3);
    OA_CHECK(g_world.orders[1].kind == 4);
    OA_CHECK(g_world.orders[1].count == 0);
    OA_CHECK(g_world.orders[1].extra == 1);
    OA_CHECK(g_world.orders[1].limit == 0);
    OA_CHECK(g_world.orders[1].target == 0x1138);
    OA_CHECK(g_world.units[0].node_list == 1);

    g_world.prepare();
    OA_CHECK(
        orders::sim_queue_chosen_order(
            g_world.units[0], g_world.units[0], 1, nullptr, 1, 1, g_world.env
        ) == 0
    );
    g_world.units[0].flags = k_alive;
    OA_CHECK(
        orders::sim_queue_chosen_order(
            g_world.units[0], g_world.units[1], 0, nullptr, 1, 0, g_world.env
        ) == 0
    );
    g_world.units[0].flags = k_alive | 0x10000u;
    OA_CHECK(
        orders::sim_queue_chosen_order(
            g_world.units[0], g_world.units[1], 0, nullptr, 1, 0, g_world.env
        ) == 0
    );
    g_world.units[0].flags = k_alive | 0x10000u | 0x80000u;
    g_world.rec.chosen = 0;
    OA_CHECK(
        orders::sim_queue_chosen_order(
            g_world.units[0], g_world.units[1], 1, nullptr, 1, 0, g_world.env
        ) == 0
    );
    OA_CHECK(g_world.store.used == 1);

    g_world.prepare();
    g_world.units[0].flags = k_alive | 0x10000u | 0x80000u;
    g_world.units[0].motion = 1;
    g_world.units[0].pos_x = 0x50000;
    g_world.units[0].pos_z = 0x70000;
    g_world.defs[0].maneuver_leash = 0x1234;
    g_world.kinds[4].marks = 0x200;
    const int32_t maneuver[3] = {0x20000, 9, 0x30000};
    OA_CHECK(
        orders::sim_queue_chosen_order(
            g_world.units[0], g_world.units[1], 0, maneuver, 1, 1, g_world.env
        ) == 1
    );
    OA_CHECK(g_world.units[0].node_list == 2);
    OA_CHECK(g_world.orders[2].next == 1);
    OA_CHECK(g_world.orders[1].kind == 5);
    OA_CHECK(g_world.orders[1].count == 0);
    OA_CHECK(g_world.orders[1].extra == 1);
    OA_CHECK(g_world.orders[1].limit == 0);
    OA_CHECK(g_world.orders[1].pos_x == 0x20000);
    OA_CHECK(g_world.orders[2].kind == 4);
    OA_CHECK(g_world.orders[2].count == 0);
    OA_CHECK(g_world.orders[2].extra == 1);
    OA_CHECK(g_world.orders[2].limit == 0x1234);
    OA_CHECK(g_world.orders[2].mark_x == 2);
    OA_CHECK(g_world.orders[2].mark_z == 3);
    OA_CHECK(g_world.orders[2].target == 0x1138);

    g_world.prepare();
    g_world.units[0].flags = k_alive | 0x10000u | 0x80000u;
    g_world.units[0].motion = 1;
    g_world.units[0].pos_x = 0x50000;
    g_world.units[0].pos_z = 0x70000;
    g_world.defs[0].maneuver_leash = 9;
    OA_CHECK(
        orders::sim_queue_chosen_order(
            g_world.units[0], g_world.units[1], 0, nullptr, 0, 0, g_world.env
        ) == 1
    );
    OA_CHECK(g_world.orders[1].extra == 0);
    OA_CHECK(g_world.orders[1].pos_x == 0x50000);
    OA_CHECK(g_world.orders[2].extra == 0);
    OA_CHECK(g_world.orders[2].limit == 9);
    OA_CHECK(g_world.orders[2].mark_x == 5);
    OA_CHECK(g_world.orders[2].mark_z == 7);

    g_world.prepare();
    g_world.units[0].flags = k_alive | 0x10000u | 0x80000u;
    g_world.units[0].motion = 1;
    g_world.rec.approach = 0;
    OA_CHECK(
        orders::sim_queue_chosen_order(
            g_world.units[0], g_world.units[1], 0, nullptr, 0, 1, g_world.env
        ) == 0
    );
    OA_CHECK(g_world.store.used == 1);

    g_world.prepare();
    KingdomsOrder& started = g_world.place();
    orders::sim_script_start_building(0x1000, started, 0x55, g_world.env);
    OA_CHECK(std::strcmp(g_world.rec.found, "StartBuilding") == 0);
    OA_CHECK(g_world.rec.starts == 1);
    OA_CHECK(g_world.rec.start_args[0] == 12);
    OA_CHECK(g_world.rec.start_args[1] == 0);
    OA_CHECK(g_world.rec.start_args[2] == 0);
    OA_CHECK(g_world.rec.start_args[3] == 2);
    OA_CHECK(g_world.rec.start_args[4] == 0x55);
    OA_CHECK(g_world.rec.start_args[5] == 1);
    OA_CHECK(g_world.rec.start_args[6] == 0);
    OA_CHECK(g_world.rec.start_args[7] == 0);
    OA_CHECK(g_world.rec.send_args[0] == 0x1000);
    OA_CHECK(g_world.rec.send_args[1] == 12);
    OA_CHECK(g_world.rec.send_args[2] == 2);
    OA_CHECK(g_world.rec.send_args[3] == 0x55);
    OA_CHECK(g_world.rec.send_args[4] == 1);
    OA_CHECK(started.marks == 0x200000);

    g_world.prepare();
    OA_CHECK(orders::order_pick_nearby_builder(g_world.units[0], g_world.env) == 0);
    OA_CHECK(g_world.rec.weapons == 0);
    g_world.units[0].flags = k_alive | 0x8000000u | 0x40000u;
    OA_CHECK(orders::order_pick_nearby_builder(g_world.units[0], g_world.env) == 0);
    g_world.units[0].flags = k_alive | 0x8000000u | 0x80000u;
    OA_CHECK(orders::order_pick_nearby_builder(g_world.units[0], g_world.env) == 9);
    OA_CHECK(g_world.rec.weapon_which == 0);
    OA_CHECK(g_world.rec.pick_slot == 3);
    OA_CHECK(g_world.rec.pick_flag == 0);
}

void abort_unset_script() {
    g_world.prepare();
    g_world.env.hooks.script_at = nullptr;
    KingdomsOrder& order = g_world.place();
    orders::order_construct(order, 1, nullptr, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, g_world.env);
}

void abort_full_orders() {
    g_world.prepare();
    g_world.store.capacity = 1;
    orders::order_issue_built(
        1, 1, g_world.units[0], nullptr, nullptr, 0, 0, 1, 0, nullptr, nullptr, g_world.env
    );
}

void abort_unused_store() {
    g_world.prepare();
    g_world.store.used = 0;
    orders::order_issue_built(
        1, 1, g_world.units[0], nullptr, nullptr, 0, 0, 1, 0, nullptr, nullptr, g_world.env
    );
}

void abort_missing_seat() {
    g_world.prepare();
    g_world.rec.null_player = 1;
    KingdomsOrder& order = g_world.place();
    order.kind = 1;
    orders::order_insert_in_queue(g_world.units[0], &order, nullptr, g_world.env);
}

void abort_missing_link() {
    g_world.prepare();
    g_world.units[0].node_list = 5;
    KingdomsOrder& order = g_world.place();
    order.kind = 1;
    orders::order_insert_in_queue(g_world.units[0], &order, nullptr, g_world.env);
}

void abort_bad_bound() {
    g_world.prepare();
    KingdomsOrder& order = g_world.place();
    order.kind = 1;
    order.bound = 0x999;
    orders::order_destroy(order, g_world.env);
}

void abort_script_piece() {
    g_world.prepare();
    KingdomsOrder& order = g_world.place();
    order.kind = 1;
    order.pieces = 2;
    g_world.kinds[1].handler = 0;
    orders::order_destroy(order, g_world.env);
}

void abort_pickup_target() {
    g_world.prepare();
    orders::sim_issue_pickup(9, 1, 1, g_world.units[0], nullptr, nullptr, 0, 0, 0, 0, g_world.env);
}

void abort_move_link() {
    g_world.prepare();
    KingdomsOrder& order = g_world.place();
    order.kind = 1;
    orders::order_move_to_queue_tail(g_world.units[0], &order, g_world.env);
}

void abort_fly_bound() {
    g_world.prepare();
    KingdomsOrder& order = g_world.place();
    order.kind = 1;
    const int32_t at[3] = {1, 2, 3};
    orders::order_attach_circle(order, at, 1, g_world.env);
}

} // namespace

int main() {
    check_layout();
    check_features();
    check_construct_and_kind();
    check_destroy();
    check_queue();
    check_issue_and_goals();
    check_names_and_save();
    check_pickup_and_chosen();
#ifndef _WIN32
    expect_program_end("not implemented: script_at\n", abort_unset_script);
    expect_program_end("list full: order\n", abort_full_orders);
    expect_program_end("list full: order\n", abort_unused_store);
    expect_program_end("not implemented: unit seat\n", abort_missing_seat);
    expect_program_end("not implemented: order link\n", abort_missing_link);
    expect_program_end("not implemented: order bound\n", abort_bad_bound);
    expect_program_end("not implemented: script_piece\n", abort_script_piece);
    expect_program_end("not implemented: pickup target\n", abort_pickup_target);
    expect_program_end("not implemented: order link\n", abort_move_link);
    expect_program_end("not implemented: order bound\n", abort_fly_bound);
#endif
    return oa::test::check_exit_status();
}

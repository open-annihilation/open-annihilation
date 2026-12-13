// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build, mobile build, feature construction, and repair orders.

#include "oa/kingdoms/sim/orders/construction_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <limits>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace orders = oa::kingdoms::sim::orders;

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerPool;
using oa::kingdoms::KingdomsSide;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::features::FeatureAnimation;
using oa::kingdoms::sim::map::MapPlot;
using orders::BuildOrder;
using orders::ConstructionEnv;
using orders::FeatureCellNote;
using orders::FeatureWords;
using orders::PlaceCall;
using orders::ScriptCall;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_feature = 0x01000000u;
constexpr uint32_t k_fly = 0x800u;
constexpr uint32_t k_resurrect = 0x1000u;
constexpr uint32_t k_animate = 0x20000000u;
constexpr uint32_t k_pool_gate = 0x20u;

struct Hit {
    const char* name{};
    uint32_t u0{};
    uint32_t u1{};
    int32_t i0{};
    const char* text{};
    float amount{};
};

struct Foot {
    int argc{};
    uint32_t args[4]{};
};

struct World {
    ConstructionEnv env{};
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnit target{};
    KingdomsUnit spawned{};
    KingdomsUnitDef defs[4]{};
    KingdomsFeature features[2]{};
    KingdomsPlayer seat{};
    KingdomsPlayerPool pool{};
    KingdomsSide side{};
    FeatureAnimation anims[2]{};
    MapPlot plots[8]{};
    BuildOrder order{};
    BuildOrder made{};
    uint32_t random_state = 1;
    Hit hits[96]{};
    int hit_n = 0;
    Foot feet[4]{};
    int foot_n = 0;
    int32_t foot_answer[4] = {1, 1, 1, 1};
    int32_t mark_result = 2;
    int32_t advance_result = 0;
    int32_t allow_result = 1;
    int32_t can_result = 1;
    uint8_t script_byte = 9;
    uint16_t heading_value = 100;
    uint16_t motion_word = 0;
    int32_t ground = 3;
    int32_t ground_x = 0;
    int32_t ground_z = 0;
    uint32_t locate_id = 1;
    FeatureWords located_over{};
    FeatureWords located_out{};
    uint8_t resurrect = 1;
    uint8_t animate = 0;
    uint8_t face_byte = 1;
    uint16_t def_id = 3;
    int32_t mission = 0;
    uint32_t anim_word = 0;
    bool do_place = true;
    bool null_alloc = false;
    char seen_name[64]{};
    ScriptCall queued{};
    PlaceCall placed{};
    FeatureCellNote note{};
    uint32_t note_seat = 0;
    int32_t sleep_ticks = -1;
    uint32_t activity_bits = 0;
    uint32_t activity_mode = 0;
    int activity_n = 0;
    const char* chat = nullptr;
    int chat_n = 0;
    uint8_t retarget_index = 0;
    uint32_t cell_first = 0;
    uint32_t cell_second = 0;
    uint32_t mark_pieces = 0;
    uint32_t started_delta = 0;
    uint32_t allocated = 0;
    const char* filled_name = nullptr;
    uint16_t filled_heading = 0;
    KingdomsUnit* filled_subject = nullptr;
    uint32_t decompose_stored = 0;
    int32_t advance_one = -1;
    float advanced_amount = -1.f;
    const MapPlot* marked_plot = nullptr;
    uint32_t marked_zero = 1;
    int32_t bound_value = -1;
    uint32_t weapon = 0;
    int32_t finished_zero = -1;
    uint32_t bound_effect = 0;
    uint16_t copied_pose = 0;
    int plot_slot = 1;

    void reset();
    void
    hit(const char* name,
        uint32_t u0 = 0,
        uint32_t u1 = 0,
        int32_t i0 = 0,
        const char* text = nullptr,
        float amount = 0.f);
    int count(const char* name) const;
    const Hit* find(const char* name) const;
};

World* active = nullptr;

void World::reset() {
    hit_n = 0;
    foot_n = 0;
    foot_answer[0] = foot_answer[1] = foot_answer[2] = foot_answer[3] = 1;
    mark_result = 2;
    advance_result = 0;
    allow_result = 1;
    can_result = 1;
    script_byte = 9;
    heading_value = 100;
    motion_word = 0;
    ground = 3;
    ground_x = 0;
    ground_z = 0;
    locate_id = 1;
    located_over = {};
    located_out = {};
    resurrect = 1;
    animate = 0;
    face_byte = 1;
    def_id = 3;
    mission = 0;
    anim_word = 0;
    do_place = true;
    null_alloc = false;
    std::memset(seen_name, 0, sizeof seen_name);
    queued = {};
    placed = {};
    note = {};
    note_seat = 0;
    sleep_ticks = -1;
    activity_bits = 0;
    activity_mode = 0;
    activity_n = 0;
    chat = nullptr;
    chat_n = 0;
    retarget_index = 0;
    cell_first = 0;
    cell_second = 0;
    mark_pieces = 0;
    started_delta = 0;
    allocated = 0;
    filled_name = nullptr;
    filled_heading = 0;
    filled_subject = nullptr;
    decompose_stored = 0;
    advance_one = -1;
    advanced_amount = -1.f;
    marked_plot = nullptr;
    marked_zero = 1;
    bound_value = -1;
    weapon = 0;
    finished_zero = -1;
    bound_effect = 0;
    copied_pose = 0;
    plot_slot = 1;
    order = {};
    unit.motion = 1;
    unit.flags = k_alive;
    unit.pos_x = 0;
    unit.pos_y = 0;
    unit.pos_z = 0;
    unit.footprint_x = 0;
    unit.footprint_z = 0;
    unit.heading = 0;
    unit.callback_cleared = 0;
    unit.seat_byte = 4;
    unit.script = 11;
    unit.script_machine = 12;
    target = {};
    target.flags = k_alive | 1u;
    target.script_machine = 13;
    target.build_remaining = 1.f;
    spawned = {};
    spawned.flags = k_alive;
    spawned.script_machine = 14;
    seat = {};
    pool = {};
    pool.ratio = 1.f;
    side = {};
    side.resurrect_sparkle = 42;
    game.sim_tick = 1000;
    game.map_tiles_x = 4;
    game.feature_def_count = 8;
    game.mission = 70;
    game.fx_purpledeath = 80;
    defs[0] = {};
    defs[1] = {};
    defs[0].worker_time = 30.f;
    defs[0].build_time = 10.f;
    defs[1].build_time = 10.f;
    defs[0].build_distance = 0;
    defs[0].capability_flags = k_resurrect | k_animate;
    features[0] = {};
    features[1] = {};
    features[0].height = 1;
    features[0].decompose_time = 55;
    for (MapPlot& plot : plots)
        plot = {};
    for (FeatureAnimation& anim : anims)
        anim = {};
    env.game = &game;
    env.unit_defs = defs;
    env.feature_defs = features;
    env.feature_anims = anims;
    env.plots = plots;
    env.random_state = &random_state;
}

void World::hit(
    const char* name, uint32_t u0, uint32_t u1, int32_t i0, const char* text, float amount
) {
    if (hit_n < 96)
        hits[hit_n++] = {name, u0, u1, i0, text, amount};
}

int World::count(const char* name) const {
    int found = 0;
    for (int index = 0; index < hit_n; ++index) {
        if (std::strcmp(hits[index].name, name) == 0)
            ++found;
    }
    return found;
}

const Hit* World::find(const char* name) const {
    for (int index = 0; index < hit_n; ++index) {
        if (std::strcmp(hits[index].name, name) == 0)
            return &hits[index];
    }
    return nullptr;
}

int32_t hook_mark(void*, KingdomsUnit&, BuildOrder&, uint32_t pieces) {
    active->mark_pieces = pieces;
    active->hit("mark", pieces);
    return active->mark_result;
}

void hook_activity(void*, KingdomsUnit&, uint32_t bits, uint32_t mode) {
    active->activity_bits = bits;
    active->activity_mode = mode;
    ++active->activity_n;
    active->hit("activity", bits, mode);
}

void hook_chat(void*, KingdomsUnit&, const char* key) {
    active->chat = key;
    ++active->chat_n;
    active->hit("chat", 0, 0, 0, key);
}

void hook_script(void*, KingdomsUnit&, const char* name) {
    active->hit("script", 0, 0, 0, name);
}

uint8_t hook_index(void*, const char* name) {
    active->hit("index", 0, 0, 0, name);
    return active->script_byte;
}

void hook_retarget(void*, BuildOrder&, uint8_t index) {
    active->retarget_index = index;
    active->hit("retarget", index);
}

void hook_queue(void*, const ScriptCall& call) {
    active->queued = call;
    active->hit("queue", call.one, static_cast<uint32_t>(call.extra_count), 0, call.name);
}

void hook_store(void*, BuildOrder&, uint32_t first, uint32_t second) {
    active->cell_first = first;
    active->cell_second = second;
    active->hit("store", first, second);
}

void hook_bound(void*, BuildOrder&, int32_t value) {
    active->bound_value = value;
    active->hit("bound", 0, 0, value);
}

void hook_sleep(void*, BuildOrder&, int32_t ticks) {
    active->sleep_ticks = ticks;
    active->hit("sleep", 0, 0, ticks);
}

void hook_weapon(void*, KingdomsUnit&, uint32_t slot) {
    active->weapon = slot;
    active->hit("weapon", slot);
}

int32_t hook_foot(void*, const KingdomsUnit&, const uint32_t* args, int argc) {
    Foot& foot = active->feet[active->foot_n];
    foot.argc = argc;
    std::memset(foot.args, 0, sizeof foot.args);
    const int extra = argc > 1 ? argc - 1 : 0;
    for (int index = 0; index < extra && index < 4; ++index)
        foot.args[index] = args[index];
    const int32_t answer = active->foot_answer[active->foot_n];
    ++active->foot_n;
    active->hit("foot", static_cast<uint32_t>(argc));
    return answer;
}

void hook_snap(void*, const KingdomsUnitDef&, int32_t*) {
    active->hit("snap");
}

KingdomsUnit* hook_place(void*, const PlaceCall& call) {
    active->placed = call;
    active->hit("place", call.seat, call.type);
    if (!active->do_place)
        return nullptr;
    active->order.target = 2;
    return &active->spawned;
}

void hook_rebind(void*, uint8_t*, KingdomsUnit* placed) {
    active->hit("rebind", placed == nullptr ? 0u : 1u);
}

uint32_t hook_count(void*, uint8_t seat, uint16_t type) {
    active->hit("count", seat, type);
    return 6;
}

uint32_t hook_allow(void*, uint8_t, uint16_t, uint32_t count) {
    active->hit("allow", count);
    return static_cast<uint32_t>(active->allow_result);
}

BuildOrder* hook_alloc(void*, uint32_t bytes) {
    active->allocated = bytes;
    active->hit("alloc", bytes);
    if (active->null_alloc)
        return nullptr;
    return &active->made;
}

void hook_fill(void*, BuildOrder&, const char* name, uint16_t heading, KingdomsUnit* subject) {
    active->filled_name = name;
    active->filled_heading = heading;
    active->filled_subject = subject;
    active->hit("fill", heading);
}

void hook_attach(void*, KingdomsUnit&, BuildOrder* made) {
    active->hit("attach", made == nullptr ? 0u : 1u);
}

void hook_start(void*, KingdomsUnit&, BuildOrder&, uint32_t delta) {
    active->started_delta = delta;
    active->hit("start", delta);
}

int32_t hook_advance(void*, KingdomsUnit&, KingdomsUnit&, float amount) {
    active->advanced_amount = amount;
    active->hit("advance", 0, 0, 0, nullptr, amount);
    return active->advance_result;
}

int32_t hook_repair(void*, KingdomsUnit&, KingdomsUnit&, float amount, uint32_t one) {
    active->advanced_amount = amount;
    active->advance_one = static_cast<int32_t>(one);
    active->hit("repair-step", one, 0, 0, nullptr, amount);
    return active->advance_result;
}

void hook_emit(void*, uint32_t machine, int32_t first, int32_t second) {
    active->hit("emit", machine, static_cast<uint32_t>(first), second);
}

const KingdomsUnitDef* hook_def(void*, const KingdomsUnit& unit) {
    if (&unit == &active->target || &unit == &active->spawned)
        return &active->defs[1];
    return &active->defs[0];
}

KingdomsPlayer* hook_seat(void*, const KingdomsUnit&) {
    return &active->seat;
}

const KingdomsSide* hook_side(void*, const KingdomsUnitDef&) {
    return &active->side;
}

KingdomsPlayerPool* hook_pool(void*, const KingdomsPlayer&) {
    return &active->pool;
}

KingdomsUnit* hook_unit(void*, uint32_t slot) {
    if (slot == 1)
        return &active->target;
    if (slot == 2)
        return &active->spawned;
    return nullptr;
}

uint16_t hook_motion(void*, const KingdomsUnit&) {
    return active->motion_word;
}

uint16_t hook_heading(void*, int32_t, int32_t, int32_t, int32_t) {
    active->hit("heading");
    return active->heading_value;
}

int32_t hook_mobile(void*, KingdomsUnit&, KingdomsUnit&) {
    active->hit("mobile");
    return active->can_result;
}

int32_t hook_can_repair(void*, KingdomsUnit&, KingdomsUnit&) {
    active->hit("can-repair");
    return active->can_result;
}

const MapPlot* hook_plot(void*, const int32_t*) {
    active->hit("plot");
    return &active->plots[active->plot_slot];
}

const MapPlot* hook_anchor(void*, const int32_t*) {
    active->hit("anchor");
    return &active->plots[active->plot_slot];
}

uint8_t hook_resurrect(void*, const MapPlot*) {
    active->hit("resurrect-kind");
    return active->resurrect;
}

uint8_t hook_animate(void*, const MapPlot*) {
    active->hit("animate-kind");
    return active->animate;
}

uint32_t hook_locate(void*, const int32_t*, FeatureWords* over, FeatureWords* out) {
    *over = active->located_over;
    *out = active->located_out;
    active->hit("locate");
    return active->locate_id;
}

int32_t hook_ground(void*, int32_t x, int32_t z) {
    active->ground_x = x;
    active->ground_z = z;
    active->hit("ground");
    return active->ground;
}

uint16_t hook_def_id(void*, const char* name) {
    std::memcpy(active->seen_name, name, sizeof active->seen_name);
    active->hit("def-id");
    return active->def_id;
}

uint32_t hook_follow(void*, FeatureAnimation&) {
    active->hit("follow");
    return active->anim_word;
}

void hook_decompose(void*, FeatureAnimation&, uint32_t time) {
    active->decompose_stored = time;
    active->hit("decompose", time);
}

void hook_pose(void*, FeatureAnimation&, KingdomsUnit&) {
    active->copied_pose = 1;
    active->hit("pose");
}

void hook_mark_cell(void*, const MapPlot* plot, uint32_t zero) {
    active->marked_plot = plot;
    active->marked_zero = zero;
    active->hit("mark-cell", zero);
}

int32_t hook_mission(void*, uint32_t mission) {
    active->hit("mission", mission);
    return active->mission;
}

void hook_note(void*, uint32_t seat, const FeatureCellNote& note) {
    active->note_seat = seat;
    active->note = note;
    active->hit("note", note.kind, note.code);
}

void hook_finish(void*, KingdomsUnit&, KingdomsUnit&, uint32_t zero) {
    active->finished_zero = static_cast<int32_t>(zero);
    active->hit("finish", zero);
}

void hook_bind(void*, KingdomsUnit&, uint32_t effect) {
    active->bound_effect = effect;
    active->hit("bind", effect);
}

uint8_t hook_face_byte(void*, KingdomsUnit&, KingdomsUnit&) {
    active->hit("face-byte");
    return active->face_byte;
}

void hook_clear(void*, KingdomsUnit&, BuildOrder&) {
    active->hit("clear-piece");
}

void bind(World& world) {
    active = &world;
    auto& hooks = world.env.hooks;
    hooks.context = &world;
    hooks.mark_unless_script_bit = hook_mark;
    hooks.set_activity = hook_activity;
    hooks.unit_chatter = hook_chat;
    hooks.run_script = hook_script;
    hooks.script_index = hook_index;
    hooks.retarget = hook_retarget;
    hooks.queue_script = hook_queue;
    hooks.store_cell = hook_store;
    hooks.clear_bound = hook_bound;
    hooks.sleep_order = hook_sleep;
    hooks.clear_weapon = hook_weapon;
    hooks.test_footprint = hook_foot;
    hooks.snap_position = hook_snap;
    hooks.place_unit = hook_place;
    hooks.rebind = hook_rebind;
    hooks.count_type = hook_count;
    hooks.allow_type = hook_allow;
    hooks.allocate_order = hook_alloc;
    hooks.fill_facing = hook_fill;
    hooks.attach_order = hook_attach;
    hooks.start_building = hook_start;
    hooks.advance_build = hook_advance;
    hooks.advance_repair = hook_repair;
    hooks.emit_effect = hook_emit;
    hooks.definition_of = hook_def;
    hooks.seat_of = hook_seat;
    hooks.side_of = hook_side;
    hooks.pool_of = hook_pool;
    hooks.unit_at = hook_unit;
    hooks.motion_flags = hook_motion;
    hooks.heading_between = hook_heading;
    hooks.can_build_mobile = hook_mobile;
    hooks.can_repair = hook_can_repair;
    hooks.plot_at = hook_plot;
    hooks.anchored_plot = hook_anchor;
    hooks.resurrect_kind = hook_resurrect;
    hooks.animate_kind = hook_animate;
    hooks.locate_feature = hook_locate;
    hooks.ground_height = hook_ground;
    hooks.definition_id = hook_def_id;
    hooks.anim_follow = hook_follow;
    hooks.store_decompose = hook_decompose;
    hooks.copy_anim_pose = hook_pose;
    hooks.mark_cell = hook_mark_cell;
    hooks.mission_kind = hook_mission;
    hooks.send_note = hook_note;
    hooks.finish_spawn = hook_finish;
    hooks.bind_effect = hook_bind;
    hooks.resurrect_heading = hook_face_byte;
    hooks.clear_piece = hook_clear;
}

void ready_pool(World& world, uint8_t index) {
    world.seat.occupied = 1;
    world.seat.status = 2;
    world.seat.index = index;
    world.game.players[index].units_live = 1;
    world.unit.flags |= k_pool_gate;
    world.pool.ratio = 0.5f;
    world.defs[1].mogrium_income = 0.f;
}

void check_layout() {
    OA_CHECK(sizeof(BuildOrder) == 0x72);
    OA_CHECK(sizeof(FeatureCellNote) == 6);
    OA_CHECK(orders::construction_orders_not_implemented.size() == 0);
}

void check_forward(World& world) {
    world.reset();
    world.mark_result = 6;
    const int32_t result = orders::sim_forward_script_bit(world.unit, world.order, 2u, world.env);
    OA_CHECK(result == 6);
    OA_CHECK(world.mark_pieces == 2u);
    world.mark_result = 1;
    OA_CHECK(orders::sim_forward_script_bit(world.unit, world.order, 9u, world.env) == 1);
    OA_CHECK(world.mark_pieces == 9u);
}

void check_build_gates(World& world) {
    world.reset();
    world.unit.motion = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 7);
    OA_CHECK(world.activity_n == 0);

    world.reset();
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 2u, world.env) == 5);
    OA_CHECK(world.activity_bits == 8u && world.activity_mode == 0u);
    OA_CHECK(world.count("script") == 0);

    world.reset();
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 1u, world.env) == 1);
    OA_CHECK(world.activity_n == 0 && world.chat_n == 0);

    world.reset();
    world.order.extra = 9999999;
    world.order.target = 1;
    world.target.flags = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_CONSTRUCTIONTERMINATED") == 0);
    OA_CHECK(world.activity_bits == 8u);

    world.reset();
    world.order.extra = 10000000;
    world.order.target = 1;
    world.target.flags = k_alive | 0x1000u;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 8u, world.env) == 0);
    OA_CHECK(world.chat_n == 0);
    OA_CHECK(world.count("rebind") == 1);
    OA_CHECK(world.sleep_ticks == 1);

    world.reset();
    world.order.state = 5;
    world.order.target = 1;
    world.target.flags = k_alive;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 7);
    OA_CHECK(world.activity_n == 0);

    world.reset();
    world.order.state = 2;
    world.order.extra = 10000000;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 0);
    OA_CHECK(world.sleep_ticks == 1);
}

void check_build_place(World& world) {
    world.reset();
    world.order.count = 1;
    world.defs[1].footprint_x = 0;
    world.defs[1].footprint_z = 0;
    world.order.pos_x = 0x7ffff;
    world.order.pos_y = 40;
    world.order.pos_z = 0x7ffff;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(
        world.find("script") != nullptr &&
        std::strcmp(world.find("script")->text, "MaybeBuilding") == 0
    );
    OA_CHECK(world.order.pos_x == 0 && world.order.pos_z == 0 && world.order.pos_y == 40);
    OA_CHECK(world.order.limit == 0);
    OA_CHECK(world.order.pieces == 0x700u);
    OA_CHECK(world.cell_first == 0u);

    world.reset();
    world.order.count = 1;
    world.defs[1].footprint_x = 1;
    world.defs[1].footprint_z = 0;
    world.order.pos_x = 0;
    world.order.pos_z = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.pos_x == 0x80000);

    world.reset();
    world.order.count = 0;
    world.defs[0].footprint_x = 0;
    world.defs[0].footprint_z = 0;
    world.order.pos_x = 0x100000;
    world.order.pos_z = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.cell_first == 1u);
    OA_CHECK(world.order.pos_x == 0x100000 && world.order.pos_z == 0);

    world.reset();
    world.order.state = 1;
    world.order.target = 1;
    world.target.flags = k_alive;
    world.target.build_remaining = 0.f;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.activity_n == 0 && world.count("retarget") == 0);

    world.reset();
    world.order.state = 1;
    world.order.target = 1;
    world.target.flags = k_alive;
    world.target.build_remaining = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 5);

    world.reset();
    world.order.state = 1;
    world.order.target = 1;
    world.target.flags = k_alive;
    world.target.build_remaining = 0.5f;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 0);
    OA_CHECK(
        world.find("index") != nullptr && std::strcmp(world.find("index")->text, "HelpBuild") == 0
    );
    OA_CHECK(world.retarget_index == 9);

    world.reset();
    world.order.state = 1;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    world.target.build_remaining = 0.5f;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 0);
    OA_CHECK(world.chat_n == 0);
}

void check_build_reach_and_block(World& world) {
    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    world.unit.footprint_x = 0;
    world.unit.footprint_z = 0;
    world.defs[1].footprint_x = 3;
    world.defs[1].footprint_z = 4;
    world.defs[0].build_distance = 0;
    world.unit.pos_x = 41 * 65536;
    world.order.pos_x = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0x200u, world.env) == 8);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_CANNOTREACHCONSTRUCTION") == 0);
    OA_CHECK(world.count("bound") == 0);

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    world.defs[1].footprint_x = 3;
    world.defs[1].footprint_z = 4;
    world.unit.pos_x = 41 * 65536;
    world.order.pos_x = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 1u, world.env) == 1);
    OA_CHECK(world.chat_n == 0);

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    world.unit.footprint_x = 3;
    world.unit.footprint_z = 4;
    world.defs[1].footprint_x = 0;
    world.defs[1].footprint_z = 0;
    world.unit.pos_x = 36 * 65536;
    world.order.pos_x = 0;
    world.foot_answer[0] = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0x200u, world.env) == 1);
    OA_CHECK(world.chat_n == 0);
    OA_CHECK(world.bound_value == 0);

    world.reset();
    world.order.state = 1;
    world.order.limit = 6;
    world.foot_answer[0] = 0;
    world.foot_answer[1] = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_WAITFORTARGETTOCLEAR") == 0);
    OA_CHECK(world.order.limit == 7);
    OA_CHECK(world.sleep_ticks == 10);
    OA_CHECK(world.feet[0].argc == 3 && world.feet[0].args[0] == 0u);
    OA_CHECK(world.feet[1].argc == 5 && world.feet[1].args[2] == 1u && world.feet[1].args[3] == 1u);

    world.reset();
    world.order.state = 1;
    world.order.limit = 30;
    world.foot_answer[0] = 0;
    world.foot_answer[1] = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.chat_n == 0 && world.order.limit == 31 && world.sleep_ticks == 10);

    world.reset();
    world.order.state = 1;
    world.order.limit = 31;
    world.foot_answer[0] = 0;
    world.foot_answer[1] = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_TARGETBLOCKED") == 0);
    OA_CHECK(world.order.limit == 31 && world.count("sleep") == 0);

    world.reset();
    world.order.state = 1;
    world.order.limit = -968;
    world.foot_answer[0] = 0;
    world.foot_answer[1] = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.order.limit == 31);
}

void check_build_pool_and_work(World& world) {
    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    ready_pool(world, 9);
    world.defs[1].mogrium_income = 0.f;
    world.pool.ratio = 0.5f;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.count("place") == 0 && world.activity_n == 0);

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    ready_pool(world, 10);
    world.defs[1].mogrium_income = 0.f;
    world.pool.ratio = 0.5f;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("place") == 1);

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    ready_pool(world, 9);
    world.seat.status = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("place") == 1);

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    ready_pool(world, 9);
    world.defs[1].mogrium_income = 1.f;
    world.pool.ratio = 0.5f;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("place") == 1);

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    ready_pool(world, 9);
    world.defs[1].mogrium_income = 0.f;
    world.pool.ratio = 1.f;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    ready_pool(world, 9);
    world.defs[1].mogrium_income = std::numeric_limits<float>::quiet_NaN();
    world.pool.ratio = 0.5f;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 8);

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    world.unit.flags = k_alive | 1u;
    world.seat.occupied = 1;
    world.seat.status = 2;
    world.seat.index = 9;
    world.game.players[9].units_live = 1;
    world.defs[1].mogrium_income = 0.f;
    world.pool.ratio = 0.5f;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("place") == 1);

    world.reset();
    world.order.state = 1;
    world.do_place = false;
    world.allow_result = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.chat_n == 0 && world.activity_bits == 8u);

    world.reset();
    world.order.state = 1;
    world.do_place = false;
    world.allow_result = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_NOMOREUNITS") == 0);

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    world.spawned.pos_x = 20;
    world.spawned.pos_z = 30;
    world.defs[0].turn_in_place_rate = 5;
    world.unit.heading = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.queued.one == 1u && world.queued.extra_count == 8);
    OA_CHECK(world.queued.subject == &world.spawned);
    OA_CHECK(world.queued.extra[0] == reinterpret_cast<uintptr_t>(&world.unit));
    OA_CHECK(std::strcmp(world.queued.name, "getbuilt") == 0);
    OA_CHECK(world.started_delta == 99u);
    OA_CHECK(world.order.state == 1);
    OA_CHECK(world.allocated == 0x72u);
    OA_CHECK(
        world.filled_name != nullptr && std::strcmp(world.filled_name, "FacingNoFormation") == 0
    );
    OA_CHECK(world.filled_heading == 100 && world.filled_subject == nullptr);
    OA_CHECK(world.weapon == 3u);
    OA_CHECK(world.placed.one_a == 1u && world.placed.one_b == 1u && world.placed.zero_a == 0u);

    world.reset();
    world.order.state = 1;
    world.defs[0].turn_in_place_rate = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.state == 1);
    OA_CHECK(world.count("alloc") == 0);

    world.reset();
    world.order.state = 1;
    world.defs[0].turn_in_place_rate = 1;
    world.defs[0].road_multiplier = 65536;
    world.motion_word = 0x800u;
    world.order.state = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("alloc") == 1);

    world.reset();
    world.order.state = 1;
    world.defs[0].turn_in_place_rate = 1;
    world.defs[0].water_multiplier = 65536;
    world.motion_word = 0x1000u;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("alloc") == 1);

    world.reset();
    world.order.state = 1;
    world.defs[0].turn_in_place_rate = 1;
    world.defs[0].road_multiplier = 1;
    world.motion_word = 0x800u;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("alloc") == 0);

    world.reset();
    world.order.state = 1;
    world.defs[0].turn_in_place_rate = 1;
    world.defs[0].water_multiplier = 1;
    world.motion_word = 0x1000u;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("alloc") == 0);

    world.reset();
    world.order.state = 1;
    world.defs[0].turn_in_place_rate = 1;
    world.defs[0].road_multiplier = 1;
    world.defs[0].water_multiplier = 1;
    world.motion_word = 1u;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("alloc") == 1);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.mark_result = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.mark_pieces == 10u);
    OA_CHECK(world.activity_bits == 8u && world.activity_mode == 1u);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.mark_result = 2;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.activity_n == 0);

    world.reset();
    world.order.state = 3;
    world.order.target = 1;
    world.target.build_remaining = 1.f;
    world.advance_result = 1;
    world.unit.callback_cleared = 0;
    world.game.sim_tick = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.advanced_amount == 0x1.fffffc0000000p-1f);
    OA_CHECK(world.count("emit") == 2);
    OA_CHECK(world.unit.callback_cleared == 0x12cu);
    OA_CHECK(world.sleep_ticks == 1);
    OA_CHECK(world.order.pieces == 0xau);

    world.reset();
    world.order.state = 3;
    world.order.target = 1;
    world.target.build_remaining = 0.f;
    world.order.pieces = 0x700u;
    world.unit.callback_cleared = 5000;
    world.game.sim_tick = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.pieces == 0x700u);
    OA_CHECK(world.unit.callback_cleared == 5000);

    world.reset();
    world.order.state = 4;
    world.order.extra = 10000000;
    world.order.target = 1;
    world.defs[0].trait_flags = k_fly;
    uint32_t probe = 1;
    world.random_state = 1;
    uint32_t sum = oa::base::game_math::random_bounded(probe, 3u);
    sum += oa::base::game_math::random_bounded(probe, 3u);
    sum += oa::base::game_math::random_bounded(probe, 3u);
    sum += 5u;
    sum <<= 4;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 0);
    OA_CHECK(world.activity_n == 1);
    OA_CHECK(std::strcmp(world.queued.name, "PARK") == 0);
    OA_CHECK(world.queued.extra_count == 3);
    OA_CHECK(world.queued.extra[0] == 0u && world.queued.extra[1] == 0u);
    OA_CHECK(world.queued.extra[2] == sum);
    OA_CHECK(world.queued.subject == &world.target);
    OA_CHECK(world.sleep_ticks == 1);

    world.reset();
    world.order.state = 4;
    world.order.extra = 9999999;
    world.order.target = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.count("queue") == 0);
}

void check_mobile(World& world) {
    world.reset();
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 2u, world.env) == 5);
    OA_CHECK(world.activity_bits == 8u);

    world.reset();
    world.order.extra = 0;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_CONSTRUCTIONTERMINATED") == 0);
    OA_CHECK(world.activity_n == 1);

    world.reset();
    world.order.extra = 10000000;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 0);
    OA_CHECK(
        world.find("index") != nullptr && std::strcmp(world.find("index")->text, "MobileBuild") == 0
    );
    OA_CHECK(world.chat_n == 0 && world.sleep_ticks == 1);

    world.reset();
    world.order.target = 1;
    world.defs[1].trait_flags = k_feature;
    world.target.flags = 0;
    world.can_result = 0;
    world.order.extra = 0;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.chat_n == 0 && world.activity_n == 0);

    world.reset();
    world.order.target = 1;
    world.can_result = 0;
    world.order.extra = 10000000;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 0);
    OA_CHECK(
        world.find("index") != nullptr && std::strcmp(world.find("index")->text, "MobileBuild") == 0
    );

    world.reset();
    world.order.target = 1;
    world.target.cell[0] = 3;
    world.target.cell[1] = 4;
    world.defs[1].footprint_x = 2;
    world.defs[1].footprint_z = 5;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.pieces == 0x708u);
    OA_CHECK(world.cell_first == (3u | (4u << 16)));
    OA_CHECK(std::strcmp(world.find("script")->text, "MaybeBuilding") == 0);

    world.reset();
    world.unit.motion = 0;
    world.order.target = 1;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 7);

    world.reset();
    world.order.state = 1;
    world.order.target = 1;
    world.unit.footprint_x = 0;
    world.unit.footprint_z = 0;
    world.defs[1].footprint_x = 3;
    world.defs[1].footprint_z = 4;
    world.unit.pos_x = 41 * 65536;
    world.target.pos_x = 0;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0x200u, world.env) == 8);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_CANNOTGETTHERE") == 0);

    world.reset();
    world.order.state = 1;
    world.order.target = 1;
    world.target.build_remaining = 0.f;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.activity_n == 0);

    world.reset();
    world.order.state = 1;
    world.order.target = 1;
    world.defs[0].turn_in_place_rate = 0;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.state == 1 && world.count("alloc") == 0);

    world.reset();
    world.order.state = 1;
    world.order.target = 1;
    world.defs[0].turn_in_place_rate = 4;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.state == 1 && world.count("alloc") == 1);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.mark_result = 4;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 4);
    OA_CHECK(world.mark_pieces == 10u && world.activity_n == 0);

    world.reset();
    world.order.state = 3;
    world.order.target = 1;
    world.target.build_remaining = 0.f;
    world.order.pieces = 0x708u;
    world.game.sim_tick = 10;
    world.unit.callback_cleared = 0;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.pieces == 0x708u);
    OA_CHECK(world.unit.callback_cleared == 10u + 0x12cu);

    world.reset();
    world.order.state = 4;
    world.order.target = 1;
    world.order.extra = 0;
    world.order.pieces = 0;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.order.pieces == 2u && world.count("queue") == 0);

    world.reset();
    world.order.state = 4;
    world.order.target = 1;
    world.order.extra = 10000000;
    world.defs[0].trait_flags = 0;
    uint32_t probe = 1;
    world.random_state = 1;
    uint32_t sum = oa::base::game_math::random_bounded(probe, 3u);
    sum += oa::base::game_math::random_bounded(probe, 3u);
    sum += oa::base::game_math::random_bounded(probe, 3u);
    sum += 1u;
    sum <<= 4;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 0);
    OA_CHECK(world.queued.extra_count == 2);
    OA_CHECK(world.queued.extra[0] == 0u && world.queued.extra[1] == sum);
    OA_CHECK(
        std::strcmp(world.find("index")->text, "PARK") == 0 ||
        std::strcmp(world.queued.name, "PARK") == 0
    );
    OA_CHECK(world.retarget_index == 9);

    world.reset();
    world.order.state = 5;
    world.order.target = 1;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 7);
}

void check_feature_open(World& world) {
    world.reset();
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 2u, world.env) == 5);
    OA_CHECK(world.count("locate") == 0);

    world.reset();
    world.locate_id = 0xffffu;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_RESURRECTFAILED") == 0);
    OA_CHECK(world.activity_bits == 8u);

    world.reset();
    world.order.state = 7;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 7);
    OA_CHECK(world.count("locate") == 0);

    world.reset();
    world.unit.motion = 0;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 7);

    world.reset();
    world.defs[0].trait_flags = k_fly;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 7);
    OA_CHECK(world.count("script") == 0);

    world.reset();
    world.located_over = {2, 3};
    world.located_out = {4, 5};
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.limit == 0);
    OA_CHECK(world.order.pieces == 0x700u);
    OA_CHECK(world.cell_first == (2u | (3u << 16)));
    OA_CHECK(world.cell_second == (4u | (5u << 16)));

    world.reset();
    world.resurrect = 0;
    world.animate = 1;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.limit == 1);

    world.reset();
    world.resurrect = 0;
    world.animate = 0;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.activity_n == 1 && world.chat_n == 0);

    world.reset();
    world.order.state = 1;
    world.order.limit = 0;
    world.resurrect = 0;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.activity_n == 1);

    world.reset();
    world.order.state = 1;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0x200u, world.env) == 8);
    OA_CHECK(world.count("weapon") == 0);

    world.reset();
    world.order.state = 1;
    world.features[0].height = 4;
    world.defs[0].turn_in_place_rate = 0;
    world.located_over = {1, 1};
    world.located_out = {1, 1};
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("ground") == 1);
    OA_CHECK(world.ground_x == 0x180000 && world.ground_z == 0x180000);
    OA_CHECK(world.weapon == 3u);
    OA_CHECK(world.order.state == 1 && world.count("alloc") == 0);

    world.reset();
    world.order.state = 2;
    world.mark_result = 1;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.mark_pieces == 2u);
    OA_CHECK(world.activity_mode == 1u);
}

void check_feature_type_and_spend(World& world) {
    world.reset();
    world.order.state = 3;
    world.order.limit = 0;
    world.locate_id = 0;
    std::memset(world.features[0].name, 'a', 64);
    world.features[0].name[63] = '_';
    world.def_id = 1;
    world.defs[1].build_time = 10.f;
    world.defs[0].worker_time = 30.f;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.seen_name[63] == '\0');
    OA_CHECK(world.seen_name[0] == 'a');
    OA_CHECK(world.order.count == 1);
    OA_CHECK(world.order.extra == 196608);

    world.reset();
    world.order.state = 3;
    world.order.limit = 1;
    world.animate = 1;
    world.defs[0].animate_type = 1;
    world.defs[1].build_time = 10.f;
    world.defs[0].worker_time = 30.f;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("def-id") == 0);
    OA_CHECK(world.order.count == 1);
    OA_CHECK(world.order.extra == 655360);

    world.reset();
    world.order.state = 3;
    world.def_id = 0;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.order.count == 0);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_RESURRECTFAILED") == 0);

    world.reset();
    world.order.state = 3;
    world.def_id = 1;
    world.allow_result = 0;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.chat_n == 0 && world.activity_n == 1);

    world.reset();
    world.order.state = 4;
    world.order.extra = 100;
    world.pool.ratio = 1.f;
    world.order.pieces = 0x700u;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.pieces == 0x700u);
    OA_CHECK(world.count("emit") == 0);

    world.reset();
    world.order.state = 4;
    world.order.extra = 65537;
    world.pool.ratio = 1.f;
    world.plots[1].feature = 0xffffu;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.order.extra == 1);
    OA_CHECK(world.order.pieces == 2u);
    OA_CHECK(world.sleep_ticks == 1);
    OA_CHECK(world.unit.callback_cleared == 1000u + 0x12cu);
    OA_CHECK(world.find("emit") != nullptr && world.find("emit")->u0 == 12u);
    OA_CHECK(world.find("emit")->i0 == 42);
    OA_CHECK(world.count("decompose") == 0);

    world.reset();
    world.order.state = 4;
    world.order.extra = 65537;
    world.pool.ratio = 1.f;
    world.plots[1].feature = 0xfffeu;
    world.plots[1].back_z = 0;
    world.plots[1].back_x = 1;
    world.plots[0].feature = 0;
    world.plots[0].marks = 0x800u;
    world.plots[0].back_z = 0;
    world.plots[0].back_x = 0;
    world.game.feature_def_count = 4;
    world.locate_id = 0;
    world.anim_word = 5;
    world.features[0].decompose_time = 55;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.count("follow") == 1);
    OA_CHECK(world.decompose_stored == 55u);
    OA_CHECK(world.count("emit") == 2);

    world.reset();
    world.order.state = 4;
    world.order.extra = 65537;
    world.pool.ratio = 1.f;
    world.plots[1].feature = 0;
    world.plots[1].marks = 0;
    world.game.feature_def_count = 4;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.count("follow") == 0);

    world.reset();
    world.order.state = 4;
    world.order.extra = 65537;
    world.pool.ratio = 1.f;
    world.plots[1].feature = 0;
    world.plots[1].marks = 1;
    world.game.feature_def_count = 4;
    world.anim_word = 5;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.count("follow") == 0);
}

void check_feature_finish(World& world) {
    world.reset();
    world.order.state = 5;
    ready_pool(world, 9);
    world.pool.ratio = 0.5f;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.activity_n == 0 && world.count("place") == 0);

    world.reset();
    world.order.state = 5;
    world.order.count = 1;
    world.do_place = false;
    world.allow_result = 0;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.chat_n == 0 && world.activity_n == 1);

    world.reset();
    world.order.state = 5;
    world.plots[1].feature = 0xfffeu;
    world.plots[1].back_x = 1;
    world.plots[0].feature = 0xfffau;
    world.game.map_tiles_x = 4;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.activity_n == 0 && world.copied_pose == 0);

    world.reset();
    world.order.state = 5;
    world.order.limit = 0;
    world.plot_slot = 5;
    world.plots[5].feature = 1;
    world.defs[1].max_damage = 5;
    world.seat.directplay_id = 77;
    world.mission = 3;
    world.game.map_tiles_x = 4;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.spawned.health == 1);
    OA_CHECK(world.note.kind == 0x0cu && world.note.code == 3);
    OA_CHECK(world.note.cell_x == 1 && world.note.cell_z == 1);
    OA_CHECK(world.note_seat == 77u);
    OA_CHECK(world.finished_zero == 0);
    OA_CHECK(world.bound_effect == 80u);
    OA_CHECK(world.marked_zero == 0u);
    OA_CHECK(world.copied_pose == 1);

    world.reset();
    world.order.state = 5;
    world.order.limit = 0;
    world.plots[1].feature = 1;
    world.defs[1].max_damage = 100;
    world.mission = 4;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.spawned.health == 10);
    OA_CHECK(world.count("note") == 0);

    world.reset();
    world.order.state = 5;
    world.order.limit = 1;
    world.animate = 1;
    world.plots[1].feature = 1;
    world.defs[1].max_damage = 0x10005u;
    world.mission = 0;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.spawned.health == 5);

    world.reset();
    world.order.state = 6;
    world.order.limit = 1;
    world.order.target = 1;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.count("face-byte") == 0 && world.activity_bits == 8u);

    world.reset();
    world.order.state = 6;
    world.order.limit = 0;
    world.order.target = 1;
    world.face_byte = 0;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.count("alloc") == 0);

    world.reset();
    world.order.state = 6;
    world.order.limit = 0;
    world.order.target = 1;
    world.face_byte = 6;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.allocated == 0x72u);
    OA_CHECK(world.filled_name == nullptr);
    OA_CHECK(world.filled_heading == 6 && world.filled_subject == &world.target);
    OA_CHECK(world.count("attach") == 1);
}

void check_repair(World& world) {
    world.reset();
    world.order.target = 1;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 2u, world.env) == 5);
    OA_CHECK(world.activity_bits == 8u && world.chat_n == 0);

    world.reset();
    world.order.target = 1;
    world.target.flags = 0;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_REPAIRSUNSUCCESSFULL") == 0);

    world.reset();
    world.order.target = 1;
    world.target.flags = k_alive | 0x1000u | 1u;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 5);

    world.reset();
    world.order.target = 1;
    world.order.limit = 2;
    world.order.mark_x = 0;
    world.order.mark_z = 0;
    world.unit.pos_x = 3 << 16;
    world.unit.pos_z = 4 << 16;
    world.target.flags = k_alive | 1u;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.chat_n == 0 && world.activity_n == 1);

    world.reset();
    world.order.target = 1;
    world.target.flags = k_alive | 2u;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.chat_n == 1);

    world.reset();
    world.order.state = 5;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.chat_n == 0 && world.activity_n == 1);

    world.reset();
    world.order.state = 6;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 7);

    world.reset();
    world.order.target = 1;
    world.can_result = 0;
    world.target.flags = k_alive | 1u;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_REPAIRMISSIONFAILED") == 0);
    OA_CHECK(world.activity_n == 0);

    world.reset();
    world.order.target = 1;
    world.order.extra = 9;
    world.target.flags = k_alive | 1u;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.extra == 0);
    OA_CHECK(std::strcmp(world.find("script")->text, "MaybeBuilding") == 0);

    world.reset();
    world.unit.motion = 0;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 7);

    world.reset();
    world.order.state = 1;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    world.target.pos_x = 8;
    world.target.pos_y = 9;
    world.target.pos_z = 10;
    world.target.cell[0] = 1;
    world.target.cell[1] = 2;
    world.target.footprint_x = 3;
    world.target.footprint_z = 4;
    // Seed 1 leaves the same remainder for bounds 15 and 16.
    uint32_t probe = 3;
    const uint32_t roll = oa::base::game_math::random_bounded(probe, 15u);
    world.random_state = 3;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.pos_x == 8 && world.order.pos_y == 9 && world.order.pos_z == 10);
    OA_CHECK(world.order.pieces == 0x708u);
    OA_CHECK(world.sleep_ticks == static_cast<int32_t>(roll) + 7);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.target.flags = k_alive | 1u | 0xcu;
    world.order.extra = 10;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(std::strcmp(world.chat, "UNITCHATTER_REPAIRSUNSUCCESSFULL") == 0);
    OA_CHECK(world.order.extra == 11 && world.activity_n == 0);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.target.flags = k_alive | 1u | 0xcu;
    world.order.extra = 0;
    world.unit.pos_x = 41 * 65536;
    world.target.pos_x = 0;
    world.target.footprint_x = 3;
    world.target.footprint_z = 4;
    world.unit.footprint_x = 0;
    world.unit.footprint_z = 0;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 4);
    OA_CHECK(world.order.extra == 1);
    OA_CHECK(world.sleep_ticks == 1);
    OA_CHECK(world.order.state == 1);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.target.flags = k_alive | 1u | 0xcu;
    world.order.extra = 0;
    probe = 3;
    const uint32_t near_roll = oa::base::game_math::random_bounded(probe, 15u);
    world.random_state = 3;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 4);
    OA_CHECK(world.order.extra == 3);
    OA_CHECK(world.sleep_ticks == static_cast<int32_t>(near_roll) + 7);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    world.unit.pos_x = 41 * 65536;
    world.target.footprint_x = 3;
    world.target.footprint_z = 4;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0x700u, world.env) == 4);
    OA_CHECK(world.order.state == 1 && world.count("bound") == 0 && world.count("sleep") == 0);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 1u, world.env) == 2);
    OA_CHECK(world.order.extra == 0);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    world.defs[0].turn_in_place_rate = 0;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0x700u, world.env) == 1);
    OA_CHECK(world.order.state == 2 && world.count("alloc") == 0 && world.weapon == 3u);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    world.defs[0].turn_in_place_rate = 4;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0x700u, world.env) == 1);
    OA_CHECK(world.order.state == 2 && world.count("alloc") == 1);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    world.order.pos_x = 0;
    world.order.pos_z = 0;
    world.target.footprint_x = 0;
    world.target.footprint_z = 0;
    world.target.cell[0] = 1;
    world.target.cell[1] = 0;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 4);
    OA_CHECK(world.order.state == 1 && world.order.pos_x == 0);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    world.order.pos_x = 0x100000;
    world.order.pos_z = 0;
    world.target.footprint_x = 0;
    world.target.footprint_z = 0;
    world.target.cell[0] = 1;
    world.target.cell[1] = 0;
    probe = 3;
    const uint32_t cell_roll = oa::base::game_math::random_bounded(probe, 15u);
    world.random_state = 3;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.order.pieces == 0x708u);
    OA_CHECK(world.order.pos_x == 0x100000 && world.order.pos_z == 0);
    OA_CHECK(world.sleep_ticks == static_cast<int32_t>(cell_roll) + 7);

    world.reset();
    world.order.state = 3;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    world.mark_result = 1;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.mark_pieces == 10u && world.activity_mode == 1u);

    world.reset();
    world.order.state = 4;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    world.target.health = 100;
    world.defs[1].max_damage = 100;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.count("repair-step") == 0);

    world.reset();
    world.order.state = 4;
    world.order.target = 1;
    world.target.flags = k_alive | 1u | 0xcu;
    world.target.health = 1;
    world.defs[1].max_damage = 100;
    world.order.extra = 0;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 4);
    OA_CHECK(world.count("clear-piece") == 1);
    OA_CHECK(world.order.extra == 3 && world.order.state == 1);
    OA_CHECK(world.sleep_ticks == 1 && world.activity_bits == 8u);

    world.reset();
    world.order.state = 4;
    world.order.target = 1;
    world.target.flags = k_alive | 1u;
    world.target.health = 1;
    world.defs[1].max_damage = 100;
    world.advance_result = 1;
    world.game.sim_tick = 0;
    world.unit.callback_cleared = 0;
    world.order.pieces = 0;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.advance_one == 1);
    OA_CHECK(world.advanced_amount == 0x1.fffffc0000000p-1f);
    OA_CHECK(world.unit.callback_cleared == 0x96u);
    OA_CHECK(world.order.pieces == 0xau);
    OA_CHECK(world.sleep_ticks == 1);
    OA_CHECK(world.count("emit") == 2);
}

#ifndef _WIN32
void expect_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {};
    OA_CHECK(pipe(pipe_fds) == 0);
    const pid_t child = fork();
    OA_CHECK(child >= 0);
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
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_unset_mark() {
    active->env.hooks.mark_unless_script_bit = nullptr;
    (void)orders::sim_forward_script_bit(active->unit, active->order, 2u, active->env);
}

void call_unset_random() {
    active->env.random_state = nullptr;
    active->order.state = 1;
    active->order.target = 1;
    active->target.flags = k_alive | 1u;
    (void)orders::sim_order_repair(active->unit, active->order, 0u, active->env);
}

void check_ends(World& world) {
    world.reset();
    bind(world);
    expect_end("not implemented: mark unless script bit\n", call_unset_mark);
    world.reset();
    bind(world);
    expect_end("not implemented: random state\n", call_unset_random);
}
#endif

} // namespace

int main() {
    check_layout();
    World world;
    bind(world);
    check_forward(world);
    check_build_gates(world);
    check_build_place(world);
    check_build_reach_and_block(world);
    check_build_pool_and_work(world);
    check_mobile(world);
    check_feature_open(world);
    check_feature_type_and_spend(world);
    check_feature_finish(world);
    check_repair(world);
#ifndef _WIN32
    check_ends(world);
#endif
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build, mobile build, feature construction, and repair orders.

#include "oa/kingdoms/sim/orders/construction_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <string>
#include <string_view>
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
using oa::kingdoms::sim::map::CellPoint;
using orders::KingdomsOrder;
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
    std::string text{};
    float amount{};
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
    FeatureAnimation anims[514]{};
    MapPlot plots[32]{};
    KingdomsUnit occupants[2]{};
    KingdomsOrder order{};
    KingdomsOrder made{};
    uint32_t random_state = 1;
    Hit hits[96]{};
    int hit_n = 0;
    CellPoint aim{};
    int decompose_slot = -1;
    bool place_target = false;
    std::string queued_name;
    int32_t help_result = 0;
    int32_t advance_result = 0;
    int32_t allow_result = 1;
    int32_t can_result = 1;
    uint8_t script_byte = 9;
    uint16_t heading_value = 100;
    uint16_t motion_word = 0;
    uint32_t locate_id = 1;
    FeatureWords located_over{};
    FeatureWords located_out{};
    uint8_t resurrect = 1;
    uint8_t animate = 0;
    uint16_t def_id = 3;
    int32_t mission = 0;
    uint32_t anim_word = 0;
    bool do_place = true;
    bool null_alloc = false;
    bool snap_to_cell = false;
    std::string seen_name;
    ScriptCall queued{};
    PlaceCall placed{};
    FeatureCellNote note{};
    uint32_t note_seat = 0;
    int32_t sleep_ticks = -1;
    uint32_t activity_bits = 0;
    uint32_t activity_mode = 0;
    int activity_n = 0;
    std::string chat;
    int chat_n = 0;
    uint8_t retarget_index = 0;
    uint32_t cell_first = 0;
    uint32_t cell_second = 0;
    uint32_t started_delta = 0;
    uint32_t allocated = 0;
    uint8_t filled_script{};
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
    const MapPlot* classified_plot{};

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
    aim = {};
    decompose_slot = -1;
    place_target = false;
    queued_name.clear();
    help_result = 0;
    random_state = 1;
    advance_result = 0;
    allow_result = 1;
    can_result = 1;
    script_byte = 9;
    heading_value = 100;
    motion_word = 0;
    locate_id = 1;
    located_over = {};
    located_out = {};
    resurrect = 1;
    animate = 0;
    def_id = 3;
    mission = 0;
    anim_word = 0;
    do_place = true;
    null_alloc = false;
    snap_to_cell = false;
    seen_name.clear();
    queued = {};
    placed = {};
    note = {};
    note_seat = 0;
    sleep_ticks = -1;
    activity_bits = 0;
    activity_mode = 0;
    activity_n = 0;
    chat.clear();
    chat_n = 0;
    retarget_index = 0;
    cell_first = 0;
    cell_second = 0;
    started_delta = 0;
    allocated = 0;
    filled_script = 0;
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
    classified_plot = nullptr;
    order = {};
    unit = {};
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
    game.map_tiles_y = 8;
    game.feature_def_count = 8;
    game.mission = 70;
    game.fx_purpledeath = 80;
    defs[0] = {};
    defs[1] = {};
    defs[0].bmcode = defs[1].bmcode = 1;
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
    env.map_world.game = &game;
    env.map_world.plots = plots;
    env.map_world.units = occupants;
    env.map_world.units_end = occupants + 1;
    env.map_world.features = features;
    occupants[1] = {};
    env.random_state = &random_state;
}

void World::hit(
    const char* name, uint32_t u0, uint32_t u1, int32_t i0, const char* text, float amount
) {
    if (hit_n < 96)
        hits[hit_n++] = {name, u0, u1, i0, text ? text : "", amount};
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

/// Put another unit on the requested cell for the two occupancy checks.
void block_cell(World& w, bool moving) {
    w.defs[w.order.count].footprint_x = 1;
    w.defs[w.order.count].footprint_z = 1;
    w.plots[0].ground_unit = 1;
    w.occupants[1].flags = k_alive;
    w.occupants[1].slot_index = 1;
    w.occupants[1].motion = moving ? 1u : 0u;
}

void hook_activity(void*, KingdomsUnit&, uint32_t bits, uint32_t mode) {
    active->activity_bits = bits;
    active->activity_mode = mode;
    ++active->activity_n;
    active->hit("activity", bits, mode);
}

void hook_chat(void*, KingdomsUnit&, const char* key) {
    OA_CHECK(key != nullptr);
    active->chat = key ? key : "";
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

void hook_retarget(void*, KingdomsOrder&, uint8_t index) {
    active->retarget_index = index;
    active->hit("retarget", index);
}

void hook_queue(void*, const ScriptCall& call) {
    active->queued = call;
    active->queued_name = call.name ? call.name : "";
    active->queued.name = active->queued_name.c_str();
    active->hit("queue", call.one, call.index, 0, call.name);
}

void hook_store(void*, KingdomsOrder&, uint32_t first, uint32_t second) {
    active->cell_first = first;
    active->cell_second = second;
    active->hit("store", first, second);
}

void hook_bound(void*, KingdomsOrder&, int32_t value) {
    active->bound_value = value;
    active->hit("bound", 0, 0, value);
}

void hook_sleep(void*, KingdomsOrder&, int32_t ticks) {
    active->sleep_ticks = ticks;
    active->hit("sleep", 0, 0, ticks);
}

void hook_weapon(void*, KingdomsUnit&, uint32_t slot) {
    active->weapon = slot;
    active->hit("weapon", slot);
}

void hook_snap(void*, const KingdomsUnitDef& def, CellPoint& point) {
    OA_CHECK(&def == &active->defs[active->order.count]);
    OA_CHECK(
        point.x == active->order.pos_x && point.y == active->order.pos_y &&
        point.z == active->order.pos_z
    );
    if (active->snap_to_cell)
        point = {0x80000, 0x70000, 0x80000};
    active->hit("snap");
}

KingdomsUnit* hook_place(void*, const PlaceCall& call) {
    active->placed = call;
    active->hit("place", call.seat, call.type);
    if (!active->do_place)
        return nullptr;
    return active->place_target ? &active->target : &active->spawned;
}

void hook_rebind(void*, KingdomsOrder& order, KingdomsUnit* placed) {
    OA_CHECK(&order == &active->order);
    order.target = placed == nullptr ? 0u : (placed == &active->target ? 1u : 2u);
    active->hit("rebind", placed == nullptr ? 0u : 1u);
}

uint32_t hook_count(void*, uint8_t seat, uint16_t type) {
    active->hit("count", seat, type);
    return 3;
}

uint32_t hook_allow(void*, uint8_t seat, uint16_t type, uint32_t count) {
    active->hit("allow", seat, type, static_cast<int32_t>(count));
    return static_cast<uint32_t>(active->allow_result);
}

KingdomsOrder* hook_alloc(void*, uint32_t bytes) {
    active->allocated = bytes;
    active->hit("alloc", bytes);
    if (active->null_alloc)
        return nullptr;
    return &active->made;
}

void hook_fill(
    void*, KingdomsOrder& made, uint8_t script, KingdomsUnit* subject, uint16_t heading
) {
    OA_CHECK(&made == &active->made);
    active->filled_script = script;
    active->filled_heading = heading;
    active->filled_subject = subject;
    active->hit("fill", heading);
}

void hook_attach(void*, KingdomsUnit&, KingdomsOrder* made) {
    active->hit("attach", made == nullptr ? 0u : 1u);
}

void hook_start(void*, KingdomsUnit&, KingdomsOrder&, uint32_t delta) {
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

uint16_t hook_heading(void*, const CellPoint& from, const CellPoint& to) {
    OA_CHECK(from.x == active->unit.pos_x && from.z == active->unit.pos_z);
    active->aim = to;
    active->hit("heading");
    return active->heading_value;
}

int32_t hook_mobile(void*, KingdomsUnit&, KingdomsUnit&) {
    active->hit("mobile");
    return active->can_result;
}

int32_t hook_can_repair(void*, const KingdomsUnit&, const KingdomsUnit&) {
    active->hit("can-repair");
    return active->can_result;
}

int32_t hook_help(void*, const KingdomsUnit& unit, const KingdomsUnit& target) {
    OA_CHECK(&unit == &active->unit);
    OA_CHECK(&target == &active->target);
    active->hit("help");
    return active->help_result;
}

uint8_t hook_resurrect(void*, const MapPlot* plot) {
    active->classified_plot = plot;
    active->hit("resurrect-kind");
    return active->resurrect;
}

uint8_t hook_animate(void*, const MapPlot* plot) {
    active->classified_plot = plot;
    active->hit("animate-kind");
    return active->animate;
}

uint32_t hook_locate(void*, const CellPoint& position, FeatureWords* over, FeatureWords* out) {
    OA_CHECK(position.x == active->order.pos_x && position.z == active->order.pos_z);
    *over = active->located_over;
    *out = active->located_out;
    active->hit("locate");
    return active->locate_id;
}

uint16_t hook_def_id(void*, const char* name) {
    OA_CHECK(name != nullptr);
    active->seen_name = name ? name : "";
    active->hit("def-id");
    return active->def_id;
}

uint32_t hook_follow(void*, FeatureAnimation&) {
    active->hit("follow");
    return active->anim_word;
}

void hook_decompose(void*, FeatureAnimation& anim, uint32_t time) {
    active->decompose_slot = static_cast<int>(&anim - active->anims);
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

void hook_clear(void*, KingdomsUnit&, KingdomsOrder&) {
    active->hit("clear-piece");
}

void bind(World& world) {
    active = &world;
    auto& hooks = world.env.hooks;
    hooks.context = &world;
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
    hooks.snap_position = hook_snap;
    hooks.place_unit = hook_place;
    hooks.rebind = hook_rebind;
    hooks.count_type = hook_count;
    hooks.allow_type = hook_allow;
    hooks.allocate_order = hook_alloc;
    hooks.fill_order = hook_fill;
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
    hooks.can_help_build = hook_help;
    hooks.can_repair = hook_can_repair;
    hooks.resurrect_kind = hook_resurrect;
    hooks.animate_kind = hook_animate;
    hooks.locate_feature = hook_locate;
    hooks.definition_id = hook_def_id;
    hooks.anim_follow = hook_follow;
    hooks.store_decompose = hook_decompose;
    hooks.copy_anim_pose = hook_pose;
    hooks.mark_cell = hook_mark_cell;
    hooks.mission_kind = hook_mission;
    hooks.send_note = hook_note;
    hooks.finish_spawn = hook_finish;
    hooks.bind_effect = hook_bind;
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

// clang-format off
// Reference cases, generated: set pggvtpqgpw, 17 cases. Do not edit by hand.
enum BuildBuffer : int8_t { build_unit, build_order, build_target, build_defs, build_game, build_player, build_pool, build_motion, build_side, build_features, build_plot, build_anims, build_choice, build_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BuildCase {
    const char* name{};
    BuildRef builder{};
    BuildRef current{};
    uint32_t flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_quiet{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    BuildRef order_target{};
    int32_t order_x{};
    int32_t order_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_extra{};
    int32_t order_limit{};
    int32_t target_x{};
    int32_t target_z{};
    uint32_t target_cell{};
    uint32_t target_size{};
    /// Bit pattern.
    uint32_t target_remaining{};
    uint32_t target_flags{};
    uint16_t defs_turn{};
    int32_t defs_road{};
    /// Bit pattern.
    uint32_t defs_income{};
    uint16_t defs_distance{};
    uint32_t defs_size{};
    uint32_t defs_traits{};
    BuildRef game_anims{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t motion_mode{};
    uint16_t plot_feature{};
    uint16_t plot_slot{};
    uint16_t plot_marks{};
    BuildRef match{};
    int32_t result{};
    /// Index into build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BuildCase build_cases[] = {
    {"mark", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 2u, {build_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 2, 0, 1, 0, 0},
    {"vacated site", {build_unit, 0}, {build_order, 0}, 512u, 0, 0, 0u, 0u, 16777216u, 1u, {build_target, 0}, 524288, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 0u, 0u, 0, 0x00000000u, 0u, 0u, 16777216u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 8, 1, 0, 0, 1},
    {"snap", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 3473409, 6815743, 0, 0, 0, 8, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 196610u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 1, 1, 8, 1, 2},
    {"wrap cell", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 2147483647, (-2147483647 - 1), 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 196608u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 1, 9, 7, 3, 2},
    {"blocked", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 1u, {-1, 0}, 524289, 524297, 0, 0, 0, 6, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 65537u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 2, 16, 1, 5, 5},
    {"place", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 1u, {-1, 0}, 524289, 524297, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 65537u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 1, 17, 5, 10, 10},
    {"income below", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777248u, 1u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x3c23d70au, 0u, 0u, 0u, {build_anims, 0}, 0x3f000000u, 0u, 0u, 0u, 0u, {build_game, 0}, 8, 22, 0, 20, 3},
    {"income above", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777248u, 1u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x3c23d70bu, 0u, 0u, 0u, {build_anims, 0}, 0x3f000000u, 0u, 0u, 0u, 0u, {build_game, 0}, 1, 22, 2, 23, 10},
    {"pool below", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777248u, 1u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {build_anims, 0}, 0x3f333333u, 0u, 0u, 0u, 0u, {build_game, 0}, 8, 24, 0, 33, 3},
    {"pool above", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777248u, 1u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {build_anims, 0}, 0x3f333334u, 0u, 0u, 0u, 0u, {build_game, 0}, 1, 24, 2, 36, 10},
    {"ready", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 1u, 16777216u, 2u, {build_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 1, 26, 0, 46, 1},
    {"work", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 3u, {build_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 2, 26, 3, 47, 4},
    {"same tick", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 1300u, 0u, 16777216u, 3u, {build_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 2, 29, 1, 51, 4},
    {"finish", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {build_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 5, 30, 0, 55, 1},
    {"park", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {build_target, 0}, 0, 0, 0, 0, 10000000, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 0, 30, 2, 56, 8},
    {"abort", {build_unit, 0}, {build_order, 0}, 8u, 0, 0, 0u, 0u, 16777216u, 1u, {build_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 8, 32, 0, 64, 2},
    {"unknown", {build_unit, 0}, {build_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 5u, {build_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {build_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {build_game, 0}, 7, 32, 0, 66, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BuildChange build_changes[] = {
    {build_order, 6, 0x0e},
    {build_order, 6, 0x00},
    {build_order, 7, 0x07},
    {build_order, 34, 0x00},
    {build_order, 36, 0x30},
    {build_order, 42, 0x00},
    {build_order, 43, 0x00},
    {build_order, 44, 0x68},
    {build_order, 86, 0x00},
    {build_order, 6, 0x00},
    {build_order, 7, 0x07},
    {build_order, 34, 0x00},
    {build_order, 35, 0x00},
    {build_order, 36, 0x00},
    {build_order, 37, 0x80},
    {build_order, 44, 0x08},
    {build_order, 86, 0x07},
    {build_order, 23, 0x13},
    {build_order, 25, 0x38},
    {build_order, 34, 0x00},
    {build_order, 40, 0x07},
    {build_order, 42, 0x00},
    {build_order, 23, 0x13},
    {build_order, 25, 0x38},
    {build_order, 23, 0x13},
    {build_order, 25, 0x38},
    {build_unit, 204, 0x14},
    {build_unit, 205, 0x05},
    {build_order, 6, 0x8b},
    {build_order, 6, 0x8b},
    {build_order, 23, 0x00},
    {build_order, 25, 0x00},
};
enum BuildCalled : uint8_t { build_calls_activity, build_calls_chat, build_calls_script, build_calls_store, build_calls_sleep, build_calls_emit, build_calls_roll, build_calls_bound, build_calls_weapon, build_calls_heading, build_calls_start, build_calls_build, build_calls_foot, build_calls_snap, build_calls_place, build_calls_rebind, build_calls_index, build_calls_queue };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildCall {
    BuildCalled called{};
    uint8_t argument_count{};
    BuildRef arguments[11]{};
    BuildRef result{};
};
inline constexpr BuildCall build_calls[] = {
    {build_calls_chat, 2, {{build_unit, 0}, {-3, 0}}, {-1, 0}},
    {build_calls_script, 4, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {build_calls_store, 3, {{build_order, 0}, {-1, 327682}, {-1, 196610}}, {-1, 0}},
    {build_calls_script, 4, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {build_calls_store, 3, {{build_order, 0}, {-1, 134215680}, {-1, 196608}}, {-1, 0}},
    {build_calls_bound, 2, {{build_order, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_foot, 5, {{build_defs, 676}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_calls_foot, 5, {{build_defs, 676}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {build_calls_chat, 2, {{build_unit, 0}, {-3, 0}}, {-1, 0}},
    {build_calls_sleep, 2, {{build_order, 0}, {-1, 10}}, {-1, 0}},
    {build_calls_bound, 2, {{build_order, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_foot, 5, {{build_defs, 676}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {build_calls_weapon, 2, {{build_unit, 0}, {-1, 3}}, {-1, 0}},
    {build_calls_snap, 2, {{build_defs, 676}, {build_order, 34}}, {-1, 0}},
    {build_calls_place, 10, {{-2, 0}, {-1, 458753}, {-1, 524288}, {-1, 458752}, {-1, 524288}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {build_target, 0}},
    {build_calls_rebind, 2, {{build_order, 18}, {build_target, 0}}, {-1, 0}},
    {build_calls_index, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {build_calls_queue, 11, {{-1, 9}, {-1, 1}, {build_target, 0}, {build_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_heading, 2, {{build_unit, 104}, {build_target, 104}}, {-1, 100}},
    {build_calls_start, 3, {{build_unit, 0}, {build_order, 0}, {-1, 100}}, {-1, 0}},
    {build_calls_bound, 2, {{build_order, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_foot, 5, {{build_defs, 676}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {build_calls_weapon, 2, {{build_unit, 0}, {-1, 3}}, {-1, 0}},
    {build_calls_bound, 2, {{build_order, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_foot, 5, {{build_defs, 676}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {build_calls_weapon, 2, {{build_unit, 0}, {-1, 3}}, {-1, 0}},
    {build_calls_snap, 2, {{build_defs, 676}, {build_order, 34}}, {-1, 0}},
    {build_calls_place, 10, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {build_target, 0}},
    {build_calls_rebind, 2, {{build_order, 18}, {build_target, 0}}, {-1, 0}},
    {build_calls_index, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {build_calls_queue, 11, {{-1, 9}, {-1, 1}, {build_target, 0}, {build_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_heading, 2, {{build_unit, 104}, {build_target, 104}}, {-1, 100}},
    {build_calls_start, 3, {{build_unit, 0}, {build_order, 0}, {-1, 100}}, {-1, 0}},
    {build_calls_bound, 2, {{build_order, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_foot, 5, {{build_defs, 676}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {build_calls_weapon, 2, {{build_unit, 0}, {-1, 3}}, {-1, 0}},
    {build_calls_bound, 2, {{build_order, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_foot, 5, {{build_defs, 676}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {build_calls_weapon, 2, {{build_unit, 0}, {-1, 3}}, {-1, 0}},
    {build_calls_snap, 2, {{build_defs, 676}, {build_order, 34}}, {-1, 0}},
    {build_calls_place, 10, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {build_target, 0}},
    {build_calls_rebind, 2, {{build_order, 18}, {build_target, 0}}, {-1, 0}},
    {build_calls_index, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {build_calls_queue, 11, {{-1, 9}, {-1, 1}, {build_target, 0}, {build_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_heading, 2, {{build_unit, 104}, {build_target, 104}}, {-1, 100}},
    {build_calls_start, 3, {{build_unit, 0}, {build_order, 0}, {-1, 100}}, {-1, 0}},
    {build_calls_activity, 3, {{build_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {build_calls_build, 3, {{build_unit, 0}, {build_target, 0}, {-1, 1065353214}}, {-1, 1}},
    {build_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_emit, 3, {{-1, 13}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_calls_sleep, 2, {{build_order, 0}, {-1, 1}}, {-1, 0}},
    {build_calls_build, 3, {{build_unit, 0}, {build_target, 0}, {-1, 1065353214}}, {-1, 1}},
    {build_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_emit, 3, {{-1, 13}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_calls_sleep, 2, {{build_order, 0}, {-1, 1}}, {-1, 0}},
    {build_calls_activity, 3, {{build_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {build_calls_activity, 3, {{build_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {build_calls_roll, 1, {{-1, 3}}, {-1, 1}},
    {build_calls_roll, 1, {{-1, 3}}, {-1, 1}},
    {build_calls_roll, 1, {{-1, 3}}, {-1, 2}},
    {build_calls_index, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {build_calls_queue, 11, {{-1, 9}, {-1, 1}, {build_target, 0}, {-1, 0}, {-1, 0}, {-1, 80}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_calls_rebind, 2, {{build_order, 18}, {-1, 0}}, {-1, 0}},
    {build_calls_sleep, 2, {{build_order, 0}, {-1, 1}}, {-1, 0}},
    {build_calls_chat, 2, {{build_unit, 0}, {-3, 0}}, {-1, 0}},
    {build_calls_activity, 3, {{build_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
};
// End of reference cases pggvtpqgpw.

// Reference cases, generated: set xzrjhyzgnm, 11 cases. Do not edit by hand.
enum MobileBuffer : int8_t { mobile_unit, mobile_order, mobile_target, mobile_defs, mobile_game, mobile_player, mobile_pool, mobile_motion, mobile_side, mobile_features, mobile_plot, mobile_anims, mobile_choice, mobile_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MobileRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MobileCase {
    const char* name{};
    MobileRef builder{};
    MobileRef current{};
    uint32_t flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_quiet{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    MobileRef order_target{};
    int32_t order_x{};
    int32_t order_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_extra{};
    int32_t order_limit{};
    int32_t target_x{};
    int32_t target_z{};
    uint32_t target_cell{};
    uint32_t target_size{};
    /// Bit pattern.
    uint32_t target_remaining{};
    uint32_t target_flags{};
    uint16_t defs_turn{};
    int32_t defs_road{};
    /// Bit pattern.
    uint32_t defs_income{};
    uint16_t defs_distance{};
    uint32_t defs_size{};
    uint32_t defs_traits{};
    MobileRef game_anims{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t motion_mode{};
    uint16_t plot_feature{};
    uint16_t plot_slot{};
    uint16_t plot_marks{};
    MobileRef match{};
    int32_t result{};
    /// Index into mobile_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mobile_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MobileCase mobile_cases[] = {
    {"begin", {mobile_unit, 0}, {mobile_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {mobile_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 196615u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 327682u, 0u, {mobile_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {mobile_game, 0}, 1, 0, 2, 0, 3},
    {"road turn", {mobile_unit, 0}, {mobile_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 1u, {mobile_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 1u, 65536, 0x00000000u, 0u, 0u, 0u, {mobile_anims, 0}, 0x3f800000u, 2048u, 0u, 0u, 0u, {mobile_game, 0}, 1, 2, 0, 3, 7},
    {"checked reach", {mobile_unit, 0}, {mobile_order, 0}, 512u, 0, 0, 0u, 0u, 16777216u, 1u, {mobile_target, 0}, 0, 0, 0, 0, 0, 0, 65536, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 1u, 0u, 0u, {mobile_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {mobile_game, 0}, 1, 2, 0, 10, 4},
    {"unchecked gap", {mobile_unit, 0}, {mobile_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 1u, {mobile_target, 0}, 0, 0, 0, 0, 0, 0, 0, 524288, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {mobile_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {mobile_game, 0}, 1, 2, 0, 14, 4},
    {"unreachable", {mobile_unit, 0}, {mobile_order, 0}, 512u, 0, 0, 0u, 0u, 16777216u, 1u, {mobile_target, 0}, 0, 0, 0, 0, 0, 0, 65536, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {mobile_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {mobile_game, 0}, 8, 2, 0, 18, 1},
    {"mark", {mobile_unit, 0}, {mobile_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 2u, {mobile_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {mobile_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {mobile_game, 0}, 2, 2, 1, 19, 0},
    {"work", {mobile_unit, 0}, {mobile_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 3u, {mobile_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {mobile_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {mobile_game, 0}, 2, 3, 3, 19, 4},
    {"finish", {mobile_unit, 0}, {mobile_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {mobile_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {mobile_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {mobile_game, 0}, 5, 6, 1, 23, 1},
    {"park", {mobile_unit, 0}, {mobile_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {mobile_target, 0}, 0, 0, 0, 0, 10000000, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {mobile_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {mobile_game, 0}, 0, 7, 3, 24, 10},
    {"abort live", {mobile_unit, 0}, {mobile_order, 0}, 8u, 0, 0, 0u, 0u, 16777216u, 0u, {mobile_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {mobile_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {mobile_game, 0}, 8, 10, 0, 34, 2},
    {"unknown", {mobile_unit, 0}, {mobile_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 5u, {mobile_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {mobile_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {mobile_game, 0}, 7, 10, 0, 36, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MobileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MobileChange mobile_changes[] = {
    {mobile_order, 6, 0x08},
    {mobile_order, 7, 0x07},
    {mobile_order, 6, 0x0e},
    {mobile_unit, 204, 0x14},
    {mobile_unit, 205, 0x05},
    {mobile_order, 6, 0x8b},
    {mobile_order, 6, 0x83},
    {mobile_order, 6, 0x83},
    {mobile_order, 23, 0x00},
    {mobile_order, 25, 0x00},
};
enum MobileCalled : uint8_t { mobile_calls_activity, mobile_calls_chat, mobile_calls_script, mobile_calls_store, mobile_calls_sleep, mobile_calls_emit, mobile_calls_roll, mobile_calls_bound, mobile_calls_weapon, mobile_calls_heading, mobile_calls_start, mobile_calls_build, mobile_calls_mobile, mobile_calls_rebind, mobile_calls_index, mobile_calls_retarget, mobile_calls_queue, mobile_calls_alloc, mobile_calls_attach };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MobileCall {
    MobileCalled called{};
    uint8_t argument_count{};
    MobileRef arguments[11]{};
    MobileRef result{};
};
inline constexpr MobileCall mobile_calls[] = {
    {mobile_calls_mobile, 2, {{mobile_unit, 0}, {mobile_target, 0}}, {-1, 1}},
    {mobile_calls_script, 4, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {mobile_calls_store, 3, {{mobile_order, 0}, {-1, 196615}, {-1, 327682}}, {-1, 0}},
    {mobile_calls_bound, 2, {{mobile_order, 0}, {-1, 0}}, {-1, 0}},
    {mobile_calls_weapon, 2, {{mobile_unit, 0}, {-1, 3}}, {-1, 0}},
    {mobile_calls_heading, 2, {{mobile_unit, 104}, {mobile_target, 104}}, {-1, 100}},
    {mobile_calls_start, 3, {{mobile_unit, 0}, {mobile_order, 0}, {-1, 100}}, {-1, 0}},
    {mobile_calls_heading, 2, {{mobile_unit, 104}, {mobile_target, 104}}, {-1, 100}},
    {mobile_calls_alloc, 1, {{-1, 114}}, {-1, 0}},
    {mobile_calls_attach, 2, {{mobile_unit, 0}, {-1, 0}}, {-1, 0}},
    {mobile_calls_bound, 2, {{mobile_order, 0}, {-1, 0}}, {-1, 0}},
    {mobile_calls_weapon, 2, {{mobile_unit, 0}, {-1, 3}}, {-1, 0}},
    {mobile_calls_heading, 2, {{mobile_unit, 104}, {mobile_target, 104}}, {-1, 100}},
    {mobile_calls_start, 3, {{mobile_unit, 0}, {mobile_order, 0}, {-1, 100}}, {-1, 0}},
    {mobile_calls_bound, 2, {{mobile_order, 0}, {-1, 0}}, {-1, 0}},
    {mobile_calls_weapon, 2, {{mobile_unit, 0}, {-1, 3}}, {-1, 0}},
    {mobile_calls_heading, 2, {{mobile_unit, 104}, {mobile_target, 104}}, {-1, 100}},
    {mobile_calls_start, 3, {{mobile_unit, 0}, {mobile_order, 0}, {-1, 100}}, {-1, 0}},
    {mobile_calls_chat, 2, {{mobile_unit, 0}, {-3, 0}}, {-1, 0}},
    {mobile_calls_build, 3, {{mobile_unit, 0}, {mobile_target, 0}, {-1, 1065353214}}, {-1, 1}},
    {mobile_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mobile_calls_emit, 3, {{-1, 13}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {mobile_calls_sleep, 2, {{mobile_order, 0}, {-1, 1}}, {-1, 0}},
    {mobile_calls_activity, 3, {{mobile_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {mobile_calls_activity, 3, {{mobile_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {mobile_calls_roll, 1, {{-1, 3}}, {-1, 1}},
    {mobile_calls_roll, 1, {{-1, 3}}, {-1, 1}},
    {mobile_calls_roll, 1, {{-1, 3}}, {-1, 2}},
    {mobile_calls_index, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {mobile_calls_queue, 11, {{-1, 9}, {-1, 1}, {mobile_target, 0}, {-1, 0}, {-1, 0}, {-1, 80}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mobile_calls_index, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {mobile_calls_retarget, 2, {{mobile_order, 0}, {-1, 9}}, {-1, 0}},
    {mobile_calls_rebind, 2, {{mobile_order, 18}, {-1, 0}}, {-1, 0}},
    {mobile_calls_sleep, 2, {{mobile_order, 0}, {-1, 1}}, {-1, 0}},
    {mobile_calls_chat, 2, {{mobile_unit, 0}, {-3, 0}}, {-1, 0}},
    {mobile_calls_activity, 3, {{mobile_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
};
// End of reference cases xzrjhyzgnm.

// Reference cases, generated: set jpxhmpnksx, 19 cases. Do not edit by hand.
enum FeatureBuffer : int8_t { feature_unit, feature_order, feature_target, feature_defs, feature_game, feature_player, feature_pool, feature_motion, feature_side, feature_features, feature_plot, feature_anims, feature_choice, feature_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FeatureCase {
    const char* name{};
    FeatureRef builder{};
    FeatureRef current{};
    uint32_t flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_quiet{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    FeatureRef order_target{};
    int32_t order_x{};
    int32_t order_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_extra{};
    int32_t order_limit{};
    int32_t target_x{};
    int32_t target_z{};
    uint32_t target_cell{};
    uint32_t target_size{};
    /// Bit pattern.
    uint32_t target_remaining{};
    uint32_t target_flags{};
    uint16_t defs_turn{};
    int32_t defs_road{};
    /// Bit pattern.
    uint32_t defs_income{};
    uint16_t defs_distance{};
    uint32_t defs_caps{};
    uint32_t defs_size{};
    uint32_t defs_traits{};
    FeatureRef game_anims{};
    int32_t game_n{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t motion_mode{};
    uint16_t plot_feature{};
    uint16_t plot_slot{};
    uint16_t plot_marks{};
    FeatureRef match{};
    FeatureRef copy_name{};
    int32_t result{};
    /// Index into feature_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FeatureCase feature_cases[] = {
    {"begin", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 1, 0, 3, 0, 5},
    {"face", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 1u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 1, 3, 0, 5, 8},
    {"mark", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 2u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 2, 3, 1, 13, 3},
    {"animate", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 3u, {-1, 0}, 0, 0, 0, 0, 0, 1, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 1, 4, 1, 16, 5},
    {"spent", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {-1, 0}, 0, 0, 0, 0, 65536, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 1, 5, 1, 21, 3},
    {"sparkle", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {-1, 0}, 0, 0, 0, 0, 65537, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 1u, 257u, 2048u, {feature_game, 0}, {-1, 4194304}, 2, 6, 5, 24, 7},
    {"outside definitions", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {-1, 0}, 0, 0, 0, 0, 65537, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 2u, 0u, 2048u, {feature_game, 0}, {-1, 4194304}, 2, 11, 4, 31, 6},
    {"empty animation", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {-1, 0}, 0, 0, 0, 0, 65537, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {-1, 0}, 2, 0x3f800000u, 0u, 1u, 0u, 2048u, {feature_game, 0}, {-1, 4194304}, 2, 15, 4, 37, 6},
    {"wrap timer", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {-1, 0}, 0, 0, 0, 0, (-2147483647 - 1), 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 2, 19, 5, 43, 6},
    {"raise", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 5u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 1u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 1, 24, 3, 49, 12},
    {"no room", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 5u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 8, 27, 0, 61, 8},
    {"assist", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 6u, {feature_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 5, 27, 0, 69, 5},
    {"unknown", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 7u, {feature_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 7, 27, 0, 74, 0},
    {"no abilities", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 8, 27, 0, 74, 6},
    {"animate only", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536870912u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 1, 27, 3, 80, 7},
    {"name limit", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 3u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 1, 30, 1, 87, 7},
    {"name cut", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 3u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 1, 31, 1, 94, 7},
    {"reserved", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {-1, 0}, 0, 0, 0, 0, 65537, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 65531, 0x3f800000u, 0u, 65530u, 0u, 2048u, {feature_game, 0}, {-1, 4194304}, 2, 32, 4, 101, 6},
    {"reserved anchor", {feature_unit, 0}, {feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 5u, {-1, 0}, 3145727, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, {feature_anims, 0}, 2, 0x3f800000u, 0u, 65530u, 0u, 0u, {feature_game, 0}, {-1, 4194304}, 8, 36, 2, 107, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FeatureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FeatureChange feature_changes[] = {
    {feature_order, 6, 0x00},
    {feature_order, 7, 0x07},
    {feature_order, 86, 0x00},
    {feature_order, 6, 0x06},
    {feature_order, 84, 0x0a},
    {feature_order, 84, 0x00},
    {feature_unit, 204, 0x14},
    {feature_unit, 205, 0x05},
    {feature_order, 6, 0x02},
    {feature_order, 84, 0x00},
    {feature_anims, 24732, 0x39},
    {feature_unit, 204, 0x14},
    {feature_unit, 205, 0x05},
    {feature_order, 6, 0x02},
    {feature_order, 84, 0x00},
    {feature_unit, 204, 0x14},
    {feature_unit, 205, 0x05},
    {feature_order, 6, 0x02},
    {feature_order, 84, 0x00},
    {feature_unit, 204, 0x14},
    {feature_unit, 205, 0x05},
    {feature_order, 6, 0x02},
    {feature_order, 84, 0xff},
    {feature_order, 85, 0x7f},
    {feature_order, 23, 0x13},
    {feature_order, 25, 0x38},
    {feature_target, 268, 0x0a},
    {feature_order, 6, 0x00},
    {feature_order, 7, 0x07},
    {feature_order, 86, 0x01},
    {feature_order, 84, 0x03},
    {feature_order, 84, 0x03},
    {feature_unit, 204, 0x14},
    {feature_unit, 205, 0x05},
    {feature_order, 6, 0x02},
    {feature_order, 84, 0x00},
    {feature_order, 23, 0x13},
    {feature_order, 25, 0x38},
};
enum FeatureCalled : uint8_t { feature_calls_activity, feature_calls_chat, feature_calls_script, feature_calls_store, feature_calls_sleep, feature_calls_emit, feature_calls_roll, feature_calls_weapon, feature_calls_heading, feature_calls_start, feature_calls_place, feature_calls_rebind, feature_calls_locate, feature_calls_plot, feature_calls_raise_kind, feature_calls_animate, feature_calls_ground, feature_calls_count, feature_calls_allow, feature_calls_anchor, feature_calls_feature_id, feature_calls_mark_cell, feature_calls_mission, feature_calls_finish, feature_calls_bind, feature_calls_choose, feature_calls_alloc, feature_calls_fill, feature_calls_attach, feature_calls_copy, feature_calls_def_id };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FeatureCall {
    FeatureCalled called{};
    uint8_t argument_count{};
    FeatureRef arguments[13]{};
    FeatureRef result{};
};
inline constexpr FeatureCall feature_calls[] = {
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_script, 4, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {feature_calls_store, 3, {{feature_order, 0}, {-1, 65537}, {-1, 65537}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_weapon, 2, {{feature_unit, 0}, {-1, 3}}, {-1, 0}},
    {feature_calls_roll, 1, {{-1, 4}}, {-1, 3}},
    {feature_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {feature_calls_heading, 2, {{feature_unit, 104}, {-2, 0}}, {-1, 100}},
    {feature_calls_start, 3, {{feature_unit, 0}, {feature_order, 0}, {-1, 100}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_animate, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_count, 2, {{-1, 4}, {-1, 1}}, {-1, 3}},
    {feature_calls_allow, 3, {{-1, 4}, {-1, 939524097}, {-1, 3}}, {-1, 1}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 42}}, {-1, 0}},
    {feature_calls_emit, 3, {{-1, 17}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {feature_calls_sleep, 2, {{feature_order, 0}, {-1, 1}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 42}}, {-1, 0}},
    {feature_calls_sleep, 2, {{feature_order, 0}, {-1, 1}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 42}}, {-1, 0}},
    {feature_calls_sleep, 2, {{feature_order, 0}, {-1, 1}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 42}}, {-1, 0}},
    {feature_calls_sleep, 2, {{feature_order, 0}, {-1, 1}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_place, 10, {{-1, 4}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {feature_target, 0}},
    {feature_calls_rebind, 2, {{feature_order, 18}, {feature_target, 0}}, {-1, 0}},
    {feature_calls_anchor, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_feature_id, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_mark_cell, 2, {{feature_plot, 0}, {-1, 0}}, {-1, 0}},
    {feature_calls_mission, 1, {{-1, 0}}, {-1, 0}},
    {feature_calls_finish, 3, {{feature_unit, 0}, {feature_target, 0}, {-1, 0}}, {-1, 0}},
    {feature_calls_bind, 3, {{-1, 421}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_place, 10, {{-1, 4}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {feature_calls_rebind, 2, {{feature_order, 18}, {-1, 0}}, {-1, 0}},
    {feature_calls_count, 2, {{-1, 4}, {-1, 1}}, {-1, 3}},
    {feature_calls_allow, 3, {{-1, 4}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {feature_calls_activity, 3, {{feature_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {feature_calls_choose, 6, {{-2, 0}, {-1, 8}, {feature_unit, 0}, {feature_target, 0}, {-1, 0}, {-1, 0}}, {feature_choice, 0}},
    {feature_calls_alloc, 1, {{-1, 114}}, {feature_made, 0}},
    {feature_calls_fill, 13, {{feature_made, 0}, {-1, 960609798}, {feature_target, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {feature_made, 0}},
    {feature_calls_attach, 2, {{feature_unit, 0}, {feature_made, 0}}, {-1, 0}},
    {feature_calls_activity, 3, {{feature_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_animate, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_activity, 3, {{feature_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_animate, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_script, 4, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {feature_calls_store, 3, {{feature_order, 0}, {-1, 65537}, {-1, 65537}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_copy, 3, {{-2, 0}, {feature_features, 320}, {-1, 64}}, {-1, 0}},
    {feature_calls_def_id, 1, {{-2, 0}}, {-1, 1}},
    {feature_calls_count, 2, {{-1, 4}, {-1, 1}}, {-1, 3}},
    {feature_calls_allow, 3, {{-1, 4}, {-2, 0}, {-1, 3}}, {-1, 1}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_copy, 3, {{-2, 0}, {feature_features, 320}, {-1, 64}}, {-1, 0}},
    {feature_calls_def_id, 1, {{-2, 0}}, {-1, 1}},
    {feature_calls_count, 2, {{-1, 4}, {-1, 1}}, {-1, 3}},
    {feature_calls_allow, 3, {{-1, 4}, {-2, 0}, {-1, 3}}, {-1, 1}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_raise_kind, 1, {{feature_plot, 0}}, {-1, 1}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 0}},
    {feature_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 42}}, {-1, 0}},
    {feature_calls_sleep, 2, {{feature_order, 0}, {-1, 1}}, {-1, 0}},
    {feature_calls_locate, 3, {{feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {feature_calls_plot, 1, {{feature_order, 34}}, {feature_plot, 28}},
    {feature_calls_raise_kind, 1, {{feature_plot, 28}}, {-1, 1}},
    {feature_calls_place, 10, {{-1, 4}, {-2, 0}, {-1, 3145727}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {feature_target, 0}},
    {feature_calls_rebind, 2, {{feature_order, 18}, {feature_target, 0}}, {-1, 0}},
    {feature_calls_anchor, 1, {{feature_order, 34}}, {feature_plot, 14}},
    {feature_calls_feature_id, 1, {{feature_plot, 14}}, {-1, 65530}},
};
// End of reference cases jpxhmpnksx.

// Reference cases, generated: set qyzjngkgqn, 22 cases. Do not edit by hand.
enum RepairBuffer : int8_t { repair_unit, repair_order, repair_target, repair_defs, repair_game, repair_player, repair_pool, repair_motion, repair_side, repair_features, repair_plot, repair_anims, repair_choice, repair_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RepairRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RepairCase {
    const char* name{};
    RepairRef builder{};
    RepairRef current{};
    uint32_t flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_quiet{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    RepairRef order_target{};
    int32_t order_x{};
    int32_t order_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_extra{};
    int32_t order_limit{};
    int32_t target_x{};
    int32_t target_z{};
    uint32_t target_cell{};
    uint32_t target_size{};
    /// Bit pattern.
    uint32_t target_remaining{};
    uint32_t target_flags{};
    uint16_t defs_turn{};
    int32_t defs_road{};
    /// Bit pattern.
    uint32_t defs_income{};
    uint16_t defs_distance{};
    uint32_t defs_size{};
    uint32_t defs_traits{};
    RepairRef game_anims{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t motion_mode{};
    uint16_t plot_feature{};
    uint16_t plot_slot{};
    uint16_t plot_marks{};
    RepairRef match{};
    int32_t result{};
    /// Index into repair_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into repair_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RepairCase repair_cases[] = {
    {"start", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {repair_target, 0}, 0, 0, 0, 0, 8, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 1, 0, 1, 0, 2},
    {"refused", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 8, 1, 0, 2, 2},
    {"track", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 1u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 8, 10, 327683u, 589831u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 1, 1, 5, 4, 3},
    {"rounded out of reach", {repair_unit, 0}, {repair_order, 0}, 256u, 548798463, 33130, 0u, 0u, 16777216u, 2u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 8373u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 4, 6, 1, 7, 0},
    {"exact reach", {repair_unit, 0}, {repair_order, 0}, 256u, 548798463, 33130, 0u, 0u, 16777216u, 2u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 8374u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 1, 7, 0, 7, 4},
    {"matching cell", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 2u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 2, 7, 2, 11, 2},
    {"wrap gap", {repair_unit, 0}, {repair_order, 0}, 256u, 2147483647, 0, 0u, 0u, 16777216u, 2u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, (-2147483647 - 1), 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 1, 9, 0, 13, 4},
    {"wrap retry", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 2u, {repair_target, 0}, 0, 0, 0, 0, 2147483647, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777221u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 4, 9, 5, 17, 2},
    {"last retry", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 2u, {repair_target, 0}, 0, 0, 0, 0, 9, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777221u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 4, 14, 2, 19, 2},
    {"too many retries", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 2u, {repair_target, 0}, 0, 0, 0, 0, 10, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777221u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 8, 16, 1, 21, 1},
    {"integer leash", {repair_unit, 0}, {repair_order, 0}, 0u, 6488064, 1310720, 0u, 0u, 16777216u, 3u, {repair_target, 0}, 0, 0, 0, 0, 0, 101, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 5, 17, 0, 22, 1},
    {"integer footprint", {repair_unit, 0}, {repair_order, 0}, 256u, 52953088, 0, 0u, 0u, 16777216u, 2u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 1310819u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 1, 17, 0, 23, 4},
    {"leash inside x", {repair_unit, 0}, {repair_order, 0}, 0u, 262144, 0, 0u, 0u, 16777216u, 3u, {repair_target, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 2, 17, 1, 27, 0},
    {"leash centre", {repair_unit, 0}, {repair_order, 0}, 0u, 262144, 262144, 0u, 0u, 16777216u, 3u, {repair_target, 0}, 0, 0, 4, 4, 0, 5, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 2, 18, 1, 27, 0},
    {"offset reach", {repair_unit, 0}, {repair_order, 0}, 256u, 327680, 393216, 0u, 0u, 16777216u, 2u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 327680, 393216, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 1, 19, 0, 27, 4},
    {"leash x", {repair_unit, 0}, {repair_order, 0}, 0u, 393216, 0, 0u, 0u, 16777216u, 3u, {repair_target, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 5, 19, 0, 31, 1},
    {"leash z", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 262144, 0u, 0u, 16777216u, 3u, {repair_target, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 2, 19, 1, 32, 0},
    {"marked", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 1u, 16777216u, 3u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 1, 20, 0, 32, 1},
    {"work", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 2, 20, 3, 33, 4},
    {"displaced", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777221u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 4, 23, 2, 37, 3},
    {"finish", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 5u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 5, 25, 0, 40, 1},
    {"unknown", {repair_unit, 0}, {repair_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 6u, {repair_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, {repair_anims, 0}, 0x3f800000u, 0u, 0u, 0u, 0u, {repair_game, 0}, 7, 25, 0, 41, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RepairChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RepairChange repair_changes[] = {
    {repair_order, 82, 0x00},
    {repair_order, 6, 0x08},
    {repair_order, 7, 0x07},
    {repair_order, 34, 0x08},
    {repair_order, 38, 0x09},
    {repair_order, 42, 0x0a},
    {repair_order, 5, 0x01},
    {repair_order, 6, 0x08},
    {repair_order, 7, 0x07},
    {repair_order, 5, 0x01},
    {repair_order, 82, 0x02},
    {repair_order, 83, 0x00},
    {repair_order, 84, 0x00},
    {repair_order, 85, 0x80},
    {repair_order, 5, 0x01},
    {repair_order, 82, 0x0c},
    {repair_order, 82, 0x0b},
    {repair_order, 6, 0x0e},
    {repair_order, 6, 0x0e},
    {repair_order, 6, 0x0e},
    {repair_unit, 204, 0x7e},
    {repair_unit, 205, 0x04},
    {repair_order, 6, 0x8b},
    {repair_order, 5, 0x01},
    {repair_order, 82, 0x03},
};
enum RepairCalled : uint8_t { repair_calls_activity, repair_calls_chat, repair_calls_script, repair_calls_store, repair_calls_sleep, repair_calls_emit, repair_calls_roll, repair_calls_bound, repair_calls_weapon, repair_calls_heading, repair_calls_start, repair_calls_repair, repair_calls_repair_step, repair_calls_clear };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RepairCall {
    RepairCalled called{};
    uint8_t argument_count{};
    RepairRef arguments[4]{};
    RepairRef result{};
};
inline constexpr RepairCall repair_calls[] = {
    {repair_calls_repair, 2, {{repair_unit, 0}, {repair_target, 0}}, {-1, 1}},
    {repair_calls_script, 4, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {repair_calls_repair, 2, {{repair_unit, 0}, {repair_target, 0}}, {-1, 0}},
    {repair_calls_chat, 2, {{repair_unit, 0}, {-3, 0}}, {-1, 0}},
    {repair_calls_store, 3, {{repair_order, 0}, {-1, 327683}, {-1, 589831}}, {-1, 0}},
    {repair_calls_roll, 1, {{-1, 15}}, {-1, 7}},
    {repair_calls_sleep, 2, {{repair_order, 0}, {-1, 14}}, {-1, 0}},
    {repair_calls_bound, 2, {{repair_order, 0}, {-1, 0}}, {-1, 0}},
    {repair_calls_weapon, 2, {{repair_unit, 0}, {-1, 3}}, {-1, 0}},
    {repair_calls_heading, 2, {{repair_unit, 104}, {repair_target, 104}}, {-1, 100}},
    {repair_calls_start, 3, {{repair_unit, 0}, {repair_order, 0}, {-1, 100}}, {-1, 0}},
    {repair_calls_roll, 1, {{-1, 15}}, {-1, 7}},
    {repair_calls_sleep, 2, {{repair_order, 0}, {-1, 14}}, {-1, 0}},
    {repair_calls_bound, 2, {{repair_order, 0}, {-1, 0}}, {-1, 0}},
    {repair_calls_weapon, 2, {{repair_unit, 0}, {-1, 3}}, {-1, 0}},
    {repair_calls_heading, 2, {{repair_unit, 104}, {repair_target, 104}}, {-1, 100}},
    {repair_calls_start, 3, {{repair_unit, 0}, {repair_order, 0}, {-1, 100}}, {-1, 0}},
    {repair_calls_roll, 1, {{-1, 15}}, {-1, 7}},
    {repair_calls_sleep, 2, {{repair_order, 0}, {-1, 14}}, {-1, 0}},
    {repair_calls_roll, 1, {{-1, 15}}, {-1, 7}},
    {repair_calls_sleep, 2, {{repair_order, 0}, {-1, 14}}, {-1, 0}},
    {repair_calls_chat, 2, {{repair_unit, 0}, {-3, 0}}, {-1, 0}},
    {repair_calls_activity, 3, {{repair_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {repair_calls_bound, 2, {{repair_order, 0}, {-1, 0}}, {-1, 0}},
    {repair_calls_weapon, 2, {{repair_unit, 0}, {-1, 3}}, {-1, 0}},
    {repair_calls_heading, 2, {{repair_unit, 104}, {repair_target, 104}}, {-1, 100}},
    {repair_calls_start, 3, {{repair_unit, 0}, {repair_order, 0}, {-1, 100}}, {-1, 0}},
    {repair_calls_bound, 2, {{repair_order, 0}, {-1, 0}}, {-1, 0}},
    {repair_calls_weapon, 2, {{repair_unit, 0}, {-1, 3}}, {-1, 0}},
    {repair_calls_heading, 2, {{repair_unit, 104}, {repair_target, 104}}, {-1, 100}},
    {repair_calls_start, 3, {{repair_unit, 0}, {repair_order, 0}, {-1, 100}}, {-1, 0}},
    {repair_calls_activity, 3, {{repair_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {repair_calls_activity, 3, {{repair_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {repair_calls_repair_step, 4, {{repair_unit, 0}, {repair_target, 0}, {-1, 1065353214}, {-1, 1}}, {-1, 1}},
    {repair_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {repair_calls_emit, 3, {{-1, 13}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {repair_calls_sleep, 2, {{repair_order, 0}, {-1, 1}}, {-1, 0}},
    {repair_calls_clear, 2, {{repair_unit, 0}, {repair_order, 0}}, {-1, 0}},
    {repair_calls_sleep, 2, {{repair_order, 0}, {-1, 1}}, {-1, 0}},
    {repair_calls_activity, 3, {{repair_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {repair_calls_activity, 3, {{repair_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
};
// End of reference cases qyzjngkgqn.

// clang-format on

/// Compare a call in order, ignoring field accesses that are not separate calls.
template <class Call>
void check_call(
    const World& w, int& next, std::string_view name, const Call& call, uint32_t& random
) {
    const auto* a = call.arguments;
    if (name == "roll") {
        OA_CHECK(
            oa::base::game_math::random_bounded(random, static_cast<uint32_t>(a[0].offset)) ==
            call.result.offset
        );
        return;
    }
    if (name == "plot") {
        OA_CHECK(w.classified_plot == &w.plots[call.result.offset / sizeof(MapPlot)]);
        return;
    }
    if (name == "copy") {
        OA_CHECK(a[1].buffer == build_features && a[1].offset == 320 && a[2].offset == 64);
        return;
    }
    if (name == "ground") {
        OA_CHECK(w.aim.x == 0x180000 && w.aim.y == 0x30000 && w.aim.z == 0x180000);
        return;
    }
    if (name == "foot") {
        OA_CHECK(a[0].offset == sizeof(KingdomsUnitDef) && a[1].offset == 0 && a[2].offset == 0);
        OA_CHECK(a[3].offset == 1);
        OA_CHECK(call.result.offset == (w.plots[0].ground_unit == 0 || a[4].offset != 0));
        return;
    }
    if (name == "anchor" || name == "feature_id") {
        if (w.plots[0].feature == 0xfffa) {
            OA_CHECK(w.marked_plot == nullptr && w.copied_pose == 0);
            if (name == "anchor")
                OA_CHECK(call.result.offset == sizeof(MapPlot));
        } else {
            OA_CHECK(w.marked_plot == &w.plots[0] && w.copied_pose == 1);
        }
        if (name == "feature_id")
            OA_CHECK(w.plots[0].feature == call.result.offset);
        return;
    }
    const auto take = [&](std::string_view expected) -> const Hit* {
        while (next < w.hit_n) {
            const auto& hit = w.hits[next++];
            const std::string_view actual(hit.name);
            if (actual == "follow" || actual == "decompose" || actual == "pose")
                continue;
            OA_CHECK(actual == expected);
            return &hit;
        }
        OA_CHECK(next < w.hit_n);
        return nullptr;
    };
    if (name == "choose") {
        OA_CHECK(a[1].offset == 8 && a[2].buffer == build_unit && a[3].buffer == build_target);
        OA_CHECK(a[4].offset == 0 && a[5].offset == 0);
        (void)take("help");
        const Hit* lookup = take("index");
        OA_CHECK(lookup && lookup->text == "HELPBUILD");
        return;
    }
    const auto* hit = take(name);
    if (!hit)
        return;
    if (name == "store" || name == "activity") {
        OA_CHECK(hit->u0 == a[1].offset && hit->u1 == a[2].offset);
    } else if (name == "emit") {
        OA_CHECK(hit->u0 == a[0].offset && hit->u1 == a[1].offset && hit->i0 == a[2].offset);
    } else if (name == "sleep" || name == "bound") {
        OA_CHECK(hit->i0 == a[1].offset);
    } else if (name == "weapon" || name == "retarget" || name == "mark-cell" || name == "bind") {
        OA_CHECK(hit->u0 == a[1].offset);
    } else if (name == "heading") {
        OA_CHECK(w.heading_value == call.result.offset);
        if (a[1].buffer == build_target) {
            OA_CHECK(
                w.aim.x == w.target.pos_x && w.aim.y == w.target.pos_y && w.aim.z == w.target.pos_z
            );
        }
    } else if (name == "start" || name == "finish") {
        OA_CHECK(hit->u0 == a[2].offset);
    } else if (name == "advance" || name == "repair-step") {
        OA_CHECK(std::bit_cast<uint32_t>(hit->amount) == a[2].offset);
        if (name == "repair-step")
            OA_CHECK(hit->u0 == a[3].offset);
    } else if (name == "place") {
        // Only the low byte and low word of the first two arguments are used.
        OA_CHECK(w.placed.seat == (a[0].buffer == -2 ? 4 : a[0].offset));
        OA_CHECK(w.placed.type == (a[1].buffer == -2 ? 1 : static_cast<uint16_t>(a[1].offset)));
        OA_CHECK(
            w.placed.pos_x == a[2].offset && w.placed.pos_y == a[3].offset &&
            w.placed.pos_z == a[4].offset
        );
        OA_CHECK(w.placed.zero_a == a[5].offset && w.placed.one_a == a[6].offset);
        OA_CHECK(
            w.placed.zero_b == a[7].offset && w.placed.one_b == a[8].offset &&
            w.placed.zero_c == a[9].offset
        );
    } else if (name == "rebind") {
        OA_CHECK(hit->u0 == (a[1].buffer == build_target));
    } else if (name == "queue") {
        OA_CHECK(w.queued.index == a[0].offset && w.queued.one == a[1].offset);
        OA_CHECK(w.queued.subject == &w.target);
        OA_CHECK(w.queued.builder == (a[3].buffer == build_unit ? &w.unit : nullptr));
        for (int i = 0; i < 7; ++i)
            OA_CHECK(w.queued.extra[i] == a[4 + i].offset);
    } else if (name == "count" || name == "allow") {
        OA_CHECK(
            hit->u0 == static_cast<uint8_t>(a[0].offset) &&
            hit->u1 == (a[1].buffer == -2 ? 1u : static_cast<uint16_t>(a[1].offset))
        );
        if (name == "allow")
            OA_CHECK(hit->i0 == a[2].offset);
    } else if (name == "fill") {
        OA_CHECK(w.filled_script == static_cast<uint8_t>(a[1].offset));
        OA_CHECK(w.filled_subject == &w.target && w.filled_heading == 0);
    } else if (name == "attach") {
        OA_CHECK(hit->u0 == (a[1].buffer == build_made));
    } else if (name == "alloc" || name == "mission") {
        OA_CHECK(hit->u0 == a[0].offset);
    } else if (name == "script") {
        OA_CHECK(w.unit.script == a[0].offset && hit->text == "MaybeBuilding");
    } else if (name == "chat" || name == "index") {
        OA_CHECK(!hit->text.empty());
    }
}

template <class Case, class Call, class Change, class Routine>
void check_record(
    World& w,
    const Case& c,
    const Call* calls,
    const Change* changes,
    const char* const* names,
    Routine routine
) {
    // A failed state transition can leave later calls without their required target.
    if (oa::test::failed_checks() != 0)
        return;
    w.reset();
    w.unit.pos_x = c.unit_x;
    w.unit.pos_z = c.unit_z;
    w.unit.callback_cleared = c.unit_quiet;
    w.unit.script_bits = c.unit_bits;
    w.unit.flags = c.unit_flags;
    w.order.state = c.order_state;
    w.order.pieces = 0x81;
    w.order.target = c.order_target.buffer == build_target ? 1u : 0u;
    w.order.pos_x = c.order_x;
    w.order.pos_z = c.order_z;
    w.order.mark_x = c.order_mark_x;
    w.order.mark_z = c.order_mark_z;
    w.order.count = 1;
    w.order.extra = c.order_extra;
    w.order.limit = c.order_limit;
    w.target.pos_x = c.target_x;
    w.target.pos_y = 9;
    w.target.pos_z = c.target_z;
    w.target.cell[0] = static_cast<int16_t>(c.target_cell);
    w.target.cell[1] = static_cast<int16_t>(c.target_cell >> 16);
    w.target.footprint_x = static_cast<int16_t>(c.target_size);
    w.target.footprint_z = static_cast<int16_t>(c.target_size >> 16);
    w.target.build_remaining = std::bit_cast<float>(c.target_remaining);
    w.target.flags = c.target_flags;
    w.defs[0].build_distance = c.defs_distance;
    w.defs[0].turn_in_place_rate = c.defs_turn;
    w.defs[0].road_multiplier = c.defs_road;
    w.defs[0].animate_type = 1;
    w.defs[1].footprint_x = static_cast<int16_t>(c.defs_size);
    w.defs[1].footprint_z = static_cast<int16_t>(c.defs_size >> 16);
    w.defs[1].mogrium_income = std::bit_cast<float>(c.defs_income);
    w.defs[1].trait_flags = c.defs_traits;
    w.defs[1].max_damage = 100;
    w.seat.occupied = 1;
    w.seat.status = 2;
    w.seat.units_live = 1;
    w.seat.allied[0] = 1;
    w.game.players[0].units_live = 1;
    w.game.mission = 0;
    w.game.fx_purpledeath = 0;
    if constexpr (requires { c.game_n; }) {
        w.game.feature_def_count = c.game_n;
        w.defs[0].capability_flags = c.defs_caps;
    } else {
        w.game.feature_def_count = 2;
    }
    w.snap_to_cell = std::string_view(c.name) == "place";
    w.pool.ratio = std::bit_cast<float>(c.pool_ratio);
    w.motion_word = c.motion_mode;
    w.features[1].height = 4;
    w.features[1].decompose_time = 57;
    w.plots[0].feature = c.plot_feature;
    w.plots[0].marks = c.plot_marks;
    w.plots[0].back_z = static_cast<uint8_t>(c.plot_slot);
    w.plots[0].back_x = static_cast<uint8_t>(c.plot_slot >> 8);
    if (std::string_view(c.name) == "reserved anchor") {
        w.plots[2].feature = w.plots[1].feature = 0xfffe;
        w.plots[2].back_x = w.plots[1].back_x = 1;
    }
    if (c.game_anims.buffer == -1)
        w.env.feature_anims = nullptr;
    w.located_over = {1, 1};
    w.located_out = {1, 1};
    w.anim_word = 17;
    w.place_target = true;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = calls[c.first_call + i];
        const std::string_view name = names[call.called];
        const auto value = static_cast<int32_t>(call.result.offset);
        if (name == "advance" || name == "repair-step")
            w.advance_result = value;
        else if (name == "mobile" || name == "can-repair")
            w.can_result = value;
        else if (name == "foot" && value == 0)
            block_cell(w, true);
        else if (name == "place")
            w.do_place = call.result.buffer == build_target;
        else if (name == "alloc")
            w.null_alloc = call.result.buffer == -1;
        else if (name == "locate")
            w.locate_id = static_cast<uint32_t>(value);
        else if (name == "animate-kind")
            w.animate = static_cast<uint8_t>(value);
        else if (name == "allow")
            w.allow_result = value;
        else if (name == "def-id") {
            w.def_id = static_cast<uint16_t>(value);
            std::memset(w.features[1].name, 'a', 64);
            if (std::string_view(c.name) == "name cut") {
                w.features[1].name[62] = '_';
                w.features[1].name[63] = 'x';
            }
        } else if (name == "choose") {
            w.help_result = 1;
            w.script_byte = 6;
        }
    }
    KingdomsOrder order = w.order;
    KingdomsUnit unit = w.unit;
    KingdomsUnit target = w.target;
    int slot = -1;
    uint32_t decompose = 0;
    // Map changed references back to the fixture's unit slot.
    bool linked = false;
    bool changed_link = false;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        const auto offset = change.offset;
        if (change.buffer == build_order) {
            if (offset >= offsetof(KingdomsOrder, target) &&
                offset < offsetof(KingdomsOrder, target) + sizeof(order.target)) {
                changed_link = true;
                linked |= change.value != 0;
            } else {
                reinterpret_cast<unsigned char*>(&order)[offset] = change.value;
            }
        } else if (change.buffer == build_unit)
            reinterpret_cast<unsigned char*>(&unit)[offset] = change.value;
        else if (change.buffer == build_target)
            reinterpret_cast<unsigned char*>(&target)[offset] = change.value;
        else {
            OA_CHECK(change.buffer == build_anims);
            slot = static_cast<int>(offset / sizeof(FeatureAnimation));
            OA_CHECK(offset % sizeof(FeatureAnimation) == 60);
            decompose = change.value;
        }
    }
    if (changed_link)
        order.target = linked ? 1u : 0u;
    const int32_t result = routine(w.unit, w.order, c.flags, w.env);
    OA_CHECK(result == c.result);
    if (std::string_view(c.name) == "name limit")
        OA_CHECK(w.seen_name == std::string(63, 'a'));
    if (std::string_view(c.name) == "name cut")
        OA_CHECK(w.seen_name == std::string(62, 'a'));
    OA_CHECK(std::memcmp(&order, &w.order, sizeof order) == 0);
    OA_CHECK(std::memcmp(&unit, &w.unit, sizeof unit) == 0);
    OA_CHECK(std::memcmp(&target, &w.target, sizeof target) == 0);
    OA_CHECK(w.decompose_slot == slot && w.decompose_stored == decompose);
    uint32_t random = 1;
    int next = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = calls[c.first_call + i];
        check_call(w, next, names[call.called], call, random);
    }
    if (next < w.hit_n && std::string_view(w.hits[next].name) == "decompose")
        ++next;
    OA_CHECK(next == w.hit_n);
    OA_CHECK(random == w.random_state);
    if (oa::test::failed_checks() != 0)
        std::fprintf(
            stderr, "Order case %s, state %u\n", c.name, static_cast<unsigned>(c.order_state)
        );
}

void check_records(World& world) {
    constexpr const char* build_names[] = {
        "activity",
        "chat",
        "script",
        "store",
        "sleep",
        "emit",
        "roll",
        "bound",
        "weapon",
        "heading",
        "start",
        "advance",
        "foot",
        "snap",
        "place",
        "rebind",
        "index",
        "queue"
    };
    for (const auto& c : build_cases)
        check_record(world, c, build_calls, build_changes, build_names, orders::sim_order_build);
    constexpr const char* mobile_names[] = {
        "activity",
        "chat",
        "script",
        "store",
        "sleep",
        "emit",
        "roll",
        "bound",
        "weapon",
        "heading",
        "start",
        "advance",
        "mobile",
        "rebind",
        "index",
        "retarget",
        "queue",
        "alloc",
        "attach"
    };
    for (const auto& c : mobile_cases)
        check_record(
            world, c, mobile_calls, mobile_changes, mobile_names, orders::sim_order_mobile_build
        );
    constexpr const char* feature_names[] = {
        "activity",       "chat",         "script", "store", "sleep",  "emit",   "roll",
        "weapon",         "heading",      "start",  "place", "rebind", "locate", "plot",
        "resurrect-kind", "animate-kind", "ground", "count", "allow",  "anchor", "feature_id",
        "mark-cell",      "mission",      "finish", "bind",  "choose", "alloc",  "fill",
        "attach",         "copy",         "def-id"
    };
    for (const auto& c : feature_cases)
        check_record(
            world, c, feature_calls, feature_changes, feature_names, orders::sim_order_from_feature
        );
    constexpr const char* repair_names[] = {
        "activity",
        "chat",
        "script",
        "store",
        "sleep",
        "emit",
        "roll",
        "bound",
        "weapon",
        "heading",
        "start",
        "can-repair",
        "repair-step",
        "clear-piece"
    };
    for (const auto& c : repair_cases)
        check_record(
            world, c, repair_calls, repair_changes, repair_names, orders::sim_order_repair
        );
}

void check_layout() {
    OA_CHECK(sizeof(KingdomsOrder) == 0x72);
    OA_CHECK(sizeof(FeatureCellNote) == 6);
    OA_CHECK(orders::construction_orders_not_implemented.size() == 0);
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
    OA_CHECK(world.chat == "UNITCHATTER_CONSTRUCTIONTERMINATED");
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
    OA_CHECK((world.find("script") && world.find("script")->text == "MaybeBuilding"));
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
    OA_CHECK((world.find("index") && world.find("index")->text == "HelpBuild"));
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
    OA_CHECK(world.chat == "UNITCHATTER_CANNOTREACHCONSTRUCTION");
    OA_CHECK(world.count("bound") == 0);

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    world.defs[1].footprint_x = 3;
    world.defs[1].footprint_z = 4;
    world.unit.pos_x = 41 * 65536;
    world.order.pos_x = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 1u, world.env) == 8);
    OA_CHECK(world.chat == "UNITCHATTER_TARGETBLOCKED");

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    world.unit.footprint_x = 3;
    world.unit.footprint_z = 4;
    world.defs[1].footprint_x = 0;
    world.defs[1].footprint_z = 0;
    world.unit.pos_x = 36 * 65536;
    world.order.pos_x = 0;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0x200u, world.env) == 1);
    OA_CHECK(world.chat_n == 0);
    OA_CHECK(world.bound_value == 0);

    world.reset();
    world.order.state = 1;
    world.order.limit = 6;
    block_cell(world, true);
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.chat == "UNITCHATTER_WAITFORTARGETTOCLEAR");
    OA_CHECK(world.order.limit == 7);
    OA_CHECK(world.sleep_ticks == 10);
    OA_CHECK(world.count("place") == 0);

    world.reset();
    world.order.state = 1;
    world.order.limit = 30;
    block_cell(world, true);
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.chat_n == 0 && world.order.limit == 31 && world.sleep_ticks == 10);

    world.reset();
    world.order.state = 1;
    world.order.limit = 31;
    block_cell(world, true);
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.chat == "UNITCHATTER_TARGETBLOCKED");
    OA_CHECK(world.order.limit == 31 && world.count("sleep") == 0);

    world.reset();
    world.order.state = 1;
    world.order.limit = -968;
    block_cell(world, false);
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
    OA_CHECK(world.chat == "UNITCHATTER_NOMOREUNITS");

    world.reset();
    world.order.state = 1;
    world.order.count = 1;
    world.spawned.pos_x = 20;
    world.spawned.pos_z = 30;
    world.defs[0].turn_in_place_rate = 5;
    world.unit.heading = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.queued.one == 1u && world.queued.index == 9);
    OA_CHECK(world.queued.subject == &world.spawned);
    OA_CHECK(world.queued.builder == &world.unit);
    OA_CHECK(world.queued_name == "getbuilt");
    OA_CHECK(world.started_delta == 99u);
    OA_CHECK(world.order.state == 1);
    OA_CHECK(world.allocated == 0x72u);
    OA_CHECK(world.filled_script == 9 && world.count("index") == 2);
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
    world.unit.script_bits = 1;
    OA_CHECK(orders::sim_order_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.pieces == 0);
    OA_CHECK(world.activity_bits == 8u && world.activity_mode == 1u);

    world.reset();
    world.order.state = 2;
    world.order.target = 1;
    world.unit.script_bits = 2;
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
    OA_CHECK(world.queued_name == "PARK");
    OA_CHECK(world.queued.builder == nullptr);
    OA_CHECK(world.queued.extra[0] == 0u);
    OA_CHECK(world.queued.extra[1] == sum);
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
    OA_CHECK(world.chat == "UNITCHATTER_CONSTRUCTIONTERMINATED");
    OA_CHECK(world.activity_n == 1);

    world.reset();
    world.order.extra = 10000000;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 0);
    OA_CHECK((world.find("index") && world.find("index")->text == "MobileBuild"));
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
    OA_CHECK((world.find("index") && world.find("index")->text == "MobileBuild"));

    world.reset();
    world.order.target = 1;
    world.target.cell[0] = 3;
    world.target.cell[1] = 4;
    world.defs[1].footprint_x = 2;
    world.defs[1].footprint_z = 5;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.pieces == 0x708u);
    OA_CHECK(world.cell_first == (3u | (4u << 16)));
    OA_CHECK((world.find("script") && world.find("script")->text == "MaybeBuilding"));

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
    OA_CHECK(world.chat == "UNITCHATTER_CANNOTGETTHERE");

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
    world.unit.script_bits = 2;
    OA_CHECK(orders::sim_order_mobile_build(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.order.pieces == 14u && world.activity_n == 0);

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
    OA_CHECK(world.queued.builder == nullptr);
    OA_CHECK(world.queued.extra[0] == 0u && world.queued.extra[1] == sum);
    OA_CHECK(
        (world.find("index") && world.find("index")->text == "PARK") || world.queued_name == "PARK"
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
    OA_CHECK(world.chat == "UNITCHATTER_RESURRECTFAILED");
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
    world.features[1].height = 4;
    world.defs[0].turn_in_place_rate = 0;
    world.located_over = {1, 1};
    world.located_out = {1, 1};
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.aim.y == 0x30000);
    OA_CHECK(world.aim.x == 0x180000 && world.aim.z == 0x180000);
    OA_CHECK(world.weapon == 3u);
    OA_CHECK(world.order.state == 1 && world.count("alloc") == 0);

    world.reset();
    world.order.state = 2;
    world.unit.script_bits = 1;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.pieces == 0);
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
    OA_CHECK(world.seen_name == std::string(63, 'a'));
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
    OA_CHECK(world.chat == "UNITCHATTER_RESURRECTFAILED");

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
    world.order.pos_x = 1 << 20;
    world.order.extra = 65537;
    world.pool.ratio = 1.f;
    world.plots[1].feature = 0xffffu;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.order.extra == 1);
    OA_CHECK(world.order.pieces == 2u);
    OA_CHECK(world.sleep_ticks == 1);
    OA_CHECK(world.unit.callback_cleared == 1000u + 0x12cu);
    OA_CHECK(world.find("emit") != nullptr && world.find("emit")->u0 == 12u);
    OA_CHECK(world.find("emit") && world.find("emit")->i0 == 42);
    OA_CHECK(world.count("decompose") == 0);

    world.reset();
    world.order.state = 4;
    world.order.pos_x = 1 << 20;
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
    world.order.pos_x = 1 << 20;
    world.order.extra = 65537;
    world.pool.ratio = 1.f;
    world.plots[1].feature = 0;
    world.plots[1].marks = 0;
    world.game.feature_def_count = 4;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 2);
    OA_CHECK(world.count("follow") == 0);

    world.reset();
    world.order.state = 4;
    world.order.pos_x = 1 << 20;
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
    world.order.pos_x = 1 << 20;
    world.plots[1].feature = 0xfffeu;
    world.plots[1].back_x = 1;
    world.plots[0].feature = 0xfffau;
    world.game.map_tiles_x = 4;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 8);
    OA_CHECK(world.activity_n == 0 && world.copied_pose == 0);

    world.reset();
    world.order.state = 5;
    world.order.limit = 0;
    world.order.pos_x = 1 << 20;
    world.order.pos_z = 1 << 20;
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
    OA_CHECK(world.count("help") == 0 && world.activity_bits == 8u);

    world.reset();
    world.order.state = 6;
    world.order.limit = 0;
    world.order.target = 1;
    world.seat.units_live = 1;
    world.seat.allied[0] = 1;
    world.can_result = 0;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.count("alloc") == 0);

    world.reset();
    world.order.state = 6;
    world.order.limit = 0;
    world.order.target = 1;
    world.seat.units_live = 1;
    world.seat.allied[0] = 1;
    world.script_byte = 6;
    OA_CHECK(orders::sim_order_from_feature(world.unit, world.order, 0u, world.env) == 5);
    OA_CHECK(world.allocated == 0x72u);
    OA_CHECK(
        world.filled_script == 6 && world.find("index") && world.find("index")->text == "REPAIRUNIT"
    );
    OA_CHECK(world.filled_heading == 0 && world.filled_subject == &world.target);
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
    OA_CHECK(world.chat == "UNITCHATTER_REPAIRSUNSUCCESSFULL");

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
    OA_CHECK(world.chat == "UNITCHATTER_REPAIRMISSIONFAILED");
    OA_CHECK(world.activity_n == 0);

    world.reset();
    world.order.target = 1;
    world.order.extra = 9;
    world.target.flags = k_alive | 1u;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.extra == 0);
    OA_CHECK((world.find("script") && world.find("script")->text == "MaybeBuilding"));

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
    OA_CHECK(world.chat == "UNITCHATTER_REPAIRSUNSUCCESSFULL");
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
    world.unit.script_bits = 1;
    OA_CHECK(orders::sim_order_repair(world.unit, world.order, 0u, world.env) == 1);
    OA_CHECK(world.order.pieces == 0 && world.activity_mode == 1u);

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

void call_unset_activity() {
    active->env.hooks.set_activity = nullptr;
    (void)orders::sim_order_build(active->unit, active->order, 2u, active->env);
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
    expect_end("not implemented: set activity\n", call_unset_activity);
    world.reset();
    bind(world);
    expect_end("not implemented: random state\n", call_unset_random);
    expect_end("not implemented: motion\n", [] {
        active->unit.motion = 0;
        active->order.state = 1;
        active->order.target = 1;
        (void)orders::sim_order_mobile_build(active->unit, active->order, 0, active->env);
    });
    expect_end("not implemented: match\n", [] {
        active->env.game = nullptr;
        (void)orders::sim_order_from_feature(active->unit, active->order, 0, active->env);
    });
    expect_end("not implemented: feature definitions\n", [] {
        active->env.feature_defs = nullptr;
        (void)orders::sim_order_from_feature(active->unit, active->order, 0, active->env);
    });
    expect_end("not implemented: feature animations\n", [] {
        active->order.state = 4;
        active->order.extra = 65537;
        active->plots[0].feature = 1;
        active->plots[0].marks = 2048;
        active->plots[0].back_z = 1;
        active->env.feature_anims = nullptr;
        (void)orders::sim_order_from_feature(active->unit, active->order, 0, active->env);
    });
}
#endif

} // namespace

int main() {
    check_layout();
    static World world;
    bind(world);
#ifndef _WIN32
    check_ends(world);
    if (oa::test::failed_checks() != 0)
        return oa::test::check_exit_status();
#endif
    check_records(world);
    if (oa::test::failed_checks() != 0)
        return oa::test::check_exit_status();
    check_build_gates(world);
    check_build_place(world);
    check_build_reach_and_block(world);
    check_build_pool_and_work(world);
    check_mobile(world);
    check_feature_open(world);
    check_feature_type_and_spend(world);
    check_feature_finish(world);
    check_repair(world);
    return oa::test::check_exit_status();
}

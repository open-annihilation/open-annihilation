// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build, mobile build, feature construction, and repair orders.

#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <string>
#include <string_view>
#include <cstring>
#include <initializer_list>
#include <iterator>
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
    /// Measures the heading between the two points instead of answering with a fixed one.
    bool measured = false;
    uint8_t goal_bytes[2 * orders::goal_slot_bytes]{};
    uint8_t goal_used[2]{};
    orders::GoalStore goals{goal_bytes, goal_used, 2, 0};
    orders::OrderTarget flown{};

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
    measured = false;
    goal_used[0] = goal_used[1] = 0;
    flown = {};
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
    if (active->measured)
        return oa::base::game_math::direction(from.x - to.x, from.z - to.z);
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

void hook_begin_flight(
    void*, KingdomsUnit& unit, KingdomsOrder& order, int32_t zero, int32_t zero_tail
) {
    OA_CHECK(&unit == &active->unit && &order == &active->order);
    active->hit("begin-flight", static_cast<uint32_t>(zero), static_cast<uint32_t>(zero_tail));
}

void hook_attach_goal(void*, KingdomsOrder& order, uint32_t token) {
    OA_CHECK(&order == &active->order);
    active->flown = active->goals.read<orders::OrderTarget>(token);
    active->hit("attach-goal");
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
    hooks.begin_flight = hook_begin_flight;
    hooks.attach_goal = hook_attach_goal;
    world.env.goals = &world.goals;
    world.env.goal_links.link_make =
        [](void*, oa::kingdoms::sim::movement::AirborneLink*, KingdomsUnit* unit, uint32_t) {
            OA_CHECK(unit == nullptr);
        };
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

// Reference cases, generated: set zgmhypwwmv, 29 cases. Do not edit by hand.
enum FlyingFeatureBuffer : int8_t { flying_feature_unit, flying_feature_order, flying_feature_target, flying_feature_defs, flying_feature_game, flying_feature_player, flying_feature_pool, flying_feature_motion, flying_feature_side, flying_feature_features, flying_feature_plot, flying_feature_anims, flying_feature_choice, flying_feature_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlyingFeatureRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FlyingFeatureCase {
    const char* name{};
    FlyingFeatureRef builder{};
    FlyingFeatureRef current{};
    uint32_t flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_quiet{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    FlyingFeatureRef order_target{};
    int32_t order_x{};
    int32_t order_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_extra{};
    int32_t order_limit{};
    int32_t order_y{};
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
    uint32_t defs_flies{};
    FlyingFeatureRef game_anims{};
    int32_t game_n{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t motion_mode{};
    uint16_t plot_feature{};
    uint16_t plot_slot{};
    uint16_t plot_marks{};
    FlyingFeatureRef match{};
    FlyingFeatureRef copy_name{};
    int32_t result{};
    /// Index into flying_feature_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flying_feature_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FlyingFeatureCase flying_feature_cases[] = {
    {"begin", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 1, 0, 1, 0, 5},
    {"face", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 2u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 1, 1, 0, 5, 7},
    {"mark", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 3u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 2, 1, 1, 12, 3},
    {"animate", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {-1, 0}, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 1, 2, 1, 15, 5},
    {"spent", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 7u, {-1, 0}, 0, 0, 0, 0, 65536, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 1, 3, 1, 20, 3},
    {"sparkle", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 7u, {-1, 0}, 0, 0, 0, 0, 65537, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 1u, 257u, 2048u, {flying_feature_game, 0}, {-1, 8942352}, 4, 4, 6, 23, 7},
    {"outside definitions", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 7u, {-1, 0}, 0, 0, 0, 0, 65537, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 2u, 0u, 2048u, {flying_feature_game, 0}, {-1, 8942352}, 4, 10, 5, 30, 6},
    {"empty animation", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 7u, {-1, 0}, 0, 0, 0, 0, 65537, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {-1, 0}, 2, 0x3f800000u, 0u, 1u, 0u, 2048u, {flying_feature_game, 0}, {-1, 8942352}, 4, 15, 5, 36, 6},
    {"wrap timer", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 7u, {-1, 0}, 0, 0, 0, 0, (-2147483647 - 1), 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 4, 20, 6, 42, 6},
    {"raise", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 8u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 1u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 1, 26, 3, 48, 12},
    {"no room", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 8u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 8, 29, 0, 60, 8},
    {"assist", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 9u, {flying_feature_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 5, 29, 0, 68, 5},
    {"unknown", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 10u, {flying_feature_target, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 7, 29, 0, 73, 0},
    {"no abilities", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 0u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 8, 29, 0, 73, 6},
    {"animate only", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536870912u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 1, 29, 1, 79, 7},
    {"name limit", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 1, 30, 1, 86, 7},
    {"name cut", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 4u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 1, 31, 1, 93, 7},
    {"reserved", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 7u, {-1, 0}, 0, 0, 0, 0, 65537, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 65531, 0x3f800000u, 0u, 65530u, 0u, 2048u, {flying_feature_game, 0}, {-1, 8942352}, 4, 32, 5, 100, 6},
    {"reserved anchor", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 8u, {-1, 0}, 3145727, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 65530u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 8, 37, 2, 106, 7},
    {"on foot", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 0u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 7, 39, 1, 113, 3},
    {"cancelled", {flying_feature_unit, 0}, {flying_feature_order, 0}, 2u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 5, 40, 0, 116, 1},
    {"no feature", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 0u, {-1, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 8, 40, 0, 117, 3},
    {"approach", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 1u, {-1, 0}, 2621440, 1572864, 0, 0, 0, 5, 458752, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 150u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 1, 40, 18, 120, 5},
    {"circle", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 19070976, 46465024, 0u, 0u, 16777216u, 5u, {-1, 0}, 2621440, 1572864, 0, 0, 0, 5, 458752, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 150u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 4, 58, 21, 125, 9},
    {"circle west", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, -19070976, 589824, 0u, 0u, 16777216u, 5u, {-1, 0}, 2621440, 1572864, 0, 0, 0, 5, 458752, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 40u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 4, 79, 20, 134, 9},
    {"interrupted", {flying_feature_unit, 0}, {flying_feature_order, 0}, 512u, 0, 0, 0u, 0u, 16777216u, 2u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 8, 99, 0, 143, 3},
    {"arrived", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777216u, 6u, {-1, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 4, 99, 1, 146, 3},
    {"under way", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777220u, 6u, {-1, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 1, 100, 0, 149, 4},
    {"turn early", {flying_feature_unit, 0}, {flying_feature_order, 0}, 0u, 0, 0, 0u, 0u, 16777224u, 6u, {-1, 0}, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0u, 0u, 0x3f800000u, 16777217u, 0u, 0, 0x00000000u, 0u, 536875008u, 0u, 0u, 2048u, {flying_feature_anims, 0}, 2, 0x3f800000u, 0u, 0u, 0u, 0u, {flying_feature_game, 0}, {-1, 8942352}, 4, 100, 1, 153, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlyingFeatureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FlyingFeatureChange flying_feature_changes[] = {
    {flying_feature_order, 86, 0x00},
    {flying_feature_order, 6, 0x06},
    {flying_feature_order, 84, 0x0a},
    {flying_feature_order, 84, 0x00},
    {flying_feature_unit, 204, 0x14},
    {flying_feature_unit, 205, 0x05},
    {flying_feature_order, 5, 0x06},
    {flying_feature_order, 6, 0x02},
    {flying_feature_order, 84, 0x00},
    {flying_feature_anims, 24732, 0x39},
    {flying_feature_unit, 204, 0x14},
    {flying_feature_unit, 205, 0x05},
    {flying_feature_order, 5, 0x06},
    {flying_feature_order, 6, 0x02},
    {flying_feature_order, 84, 0x00},
    {flying_feature_unit, 204, 0x14},
    {flying_feature_unit, 205, 0x05},
    {flying_feature_order, 5, 0x06},
    {flying_feature_order, 6, 0x02},
    {flying_feature_order, 84, 0x00},
    {flying_feature_unit, 204, 0x14},
    {flying_feature_unit, 205, 0x05},
    {flying_feature_order, 5, 0x06},
    {flying_feature_order, 6, 0x02},
    {flying_feature_order, 84, 0xff},
    {flying_feature_order, 85, 0x7f},
    {flying_feature_order, 23, 0x13},
    {flying_feature_order, 25, 0x38},
    {flying_feature_target, 268, 0x0a},
    {flying_feature_order, 86, 0x01},
    {flying_feature_order, 84, 0x03},
    {flying_feature_order, 84, 0x03},
    {flying_feature_unit, 204, 0x14},
    {flying_feature_unit, 205, 0x05},
    {flying_feature_order, 5, 0x06},
    {flying_feature_order, 6, 0x02},
    {flying_feature_order, 84, 0x00},
    {flying_feature_order, 23, 0x13},
    {flying_feature_order, 25, 0x38},
    {flying_feature_order, 86, 0x00},
    {flying_feature_order, 6, 0x00},
    {flying_feature_order, 7, 0x07},
    {flying_feature_made, 0, 0x10},
    {flying_feature_made, 1, 0xfb},
    {flying_feature_made, 2, 0xba},
    {flying_feature_made, 5, 0x12},
    {flying_feature_made, 7, 0x38},
    {flying_feature_made, 8, 0x30},
    {flying_feature_made, 10, 0x2c},
    {flying_feature_made, 11, 0x01},
    {flying_feature_made, 16, 0xff},
    {flying_feature_made, 17, 0xff},
    {flying_feature_made, 22, 0x10},
    {flying_feature_made, 23, 0x57},
    {flying_feature_made, 24, 0xcd},
    {flying_feature_made, 40, 0x28},
    {flying_feature_made, 44, 0x07},
    {flying_feature_made, 48, 0x18},
    {flying_feature_order, 5, 0x07},
    {flying_feature_made, 0, 0x10},
    {flying_feature_made, 1, 0xfb},
    {flying_feature_made, 2, 0xba},
    {flying_feature_made, 5, 0x12},
    {flying_feature_made, 7, 0x38},
    {flying_feature_made, 8, 0x60},
    {flying_feature_made, 14, 0xb3},
    {flying_feature_made, 15, 0x04},
    {flying_feature_made, 16, 0xff},
    {flying_feature_made, 17, 0xff},
    {flying_feature_made, 22, 0x10},
    {flying_feature_made, 23, 0x57},
    {flying_feature_made, 24, 0xcd},
    {flying_feature_made, 38, 0x08},
    {flying_feature_made, 39, 0xa5},
    {flying_feature_made, 40, 0x38},
    {flying_feature_made, 44, 0x07},
    {flying_feature_made, 46, 0x10},
    {flying_feature_made, 47, 0x14},
    {flying_feature_made, 48, 0xae},
    {flying_feature_order, 5, 0x07},
    {flying_feature_made, 0, 0x10},
    {flying_feature_made, 1, 0xfb},
    {flying_feature_made, 2, 0xba},
    {flying_feature_made, 5, 0x12},
    {flying_feature_made, 7, 0x38},
    {flying_feature_made, 8, 0x60},
    {flying_feature_made, 14, 0x8c},
    {flying_feature_made, 15, 0xb4},
    {flying_feature_made, 16, 0xff},
    {flying_feature_made, 17, 0xff},
    {flying_feature_made, 22, 0x10},
    {flying_feature_made, 23, 0x57},
    {flying_feature_made, 24, 0xcd},
    {flying_feature_made, 38, 0x20},
    {flying_feature_made, 39, 0x9f},
    {flying_feature_made, 44, 0x07},
    {flying_feature_made, 46, 0x30},
    {flying_feature_made, 47, 0x94},
    {flying_feature_made, 48, 0x0c},
    {flying_feature_order, 5, 0x05},
    {flying_feature_order, 5, 0x05},
};
enum FlyingFeatureCalled : uint8_t { flying_feature_calls_activity, flying_feature_calls_chat, flying_feature_calls_script, flying_feature_calls_sleep, flying_feature_calls_emit, flying_feature_calls_roll, flying_feature_calls_weapon, flying_feature_calls_start, flying_feature_calls_place, flying_feature_calls_rebind, flying_feature_calls_locate, flying_feature_calls_plot, flying_feature_calls_raise_kind, flying_feature_calls_animate, flying_feature_calls_ground, flying_feature_calls_count, flying_feature_calls_allow, flying_feature_calls_anchor, flying_feature_calls_feature_id, flying_feature_calls_mark_cell, flying_feature_calls_mission, flying_feature_calls_finish, flying_feature_calls_bind, flying_feature_calls_choose, flying_feature_calls_alloc, flying_feature_calls_fill, flying_feature_calls_attach, flying_feature_calls_copy, flying_feature_calls_def_id, flying_feature_calls_begin_flight, flying_feature_calls_attach_goal };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlyingFeatureCall {
    FlyingFeatureCalled called{};
    uint8_t argument_count{};
    FlyingFeatureRef arguments[13]{};
    FlyingFeatureRef result{};
};
inline constexpr FlyingFeatureCall flying_feature_calls[] = {
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_script, 4, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {flying_feature_calls_begin_flight, 4, {{flying_feature_unit, 0}, {flying_feature_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_weapon, 2, {{flying_feature_unit, 0}, {-1, 3}}, {-1, 0}},
    {flying_feature_calls_roll, 1, {{-1, 4}}, {-1, 3}},
    {flying_feature_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {flying_feature_calls_start, 3, {{flying_feature_unit, 0}, {flying_feature_order, 0}, {-1, 4294942720}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_animate, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_count, 2, {{-1, 4}, {-1, 1}}, {-1, 3}},
    {flying_feature_calls_allow, 3, {{-1, 4}, {-1, 939524097}, {-1, 3}}, {-1, 1}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 42}}, {-1, 0}},
    {flying_feature_calls_emit, 3, {{-1, 17}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {flying_feature_calls_sleep, 2, {{flying_feature_order, 0}, {-1, 1}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 42}}, {-1, 0}},
    {flying_feature_calls_sleep, 2, {{flying_feature_order, 0}, {-1, 1}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 42}}, {-1, 0}},
    {flying_feature_calls_sleep, 2, {{flying_feature_order, 0}, {-1, 1}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 42}}, {-1, 0}},
    {flying_feature_calls_sleep, 2, {{flying_feature_order, 0}, {-1, 1}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_place, 10, {{-1, 4}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {flying_feature_target, 0}},
    {flying_feature_calls_rebind, 2, {{flying_feature_order, 18}, {flying_feature_target, 0}}, {-1, 0}},
    {flying_feature_calls_anchor, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_feature_id, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_mark_cell, 2, {{flying_feature_plot, 0}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_mission, 1, {{-1, 0}}, {-1, 0}},
    {flying_feature_calls_finish, 3, {{flying_feature_unit, 0}, {flying_feature_target, 0}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_bind, 3, {{-1, 421}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_place, 10, {{-1, 4}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_rebind, 2, {{flying_feature_order, 18}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_count, 2, {{-1, 4}, {-1, 1}}, {-1, 3}},
    {flying_feature_calls_allow, 3, {{-1, 4}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {flying_feature_calls_activity, 3, {{flying_feature_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_choose, 6, {{-2, 0}, {-1, 8}, {flying_feature_unit, 0}, {flying_feature_target, 0}, {-1, 0}, {-1, 0}}, {flying_feature_choice, 0}},
    {flying_feature_calls_alloc, 1, {{-1, 114}}, {flying_feature_made, 0}},
    {flying_feature_calls_fill, 13, {{flying_feature_made, 0}, {-1, 960609798}, {flying_feature_target, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {flying_feature_made, 0}},
    {flying_feature_calls_attach, 2, {{flying_feature_unit, 0}, {flying_feature_made, 0}}, {-1, 0}},
    {flying_feature_calls_activity, 3, {{flying_feature_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_animate, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_activity, 3, {{flying_feature_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_animate, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_script, 4, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {flying_feature_calls_begin_flight, 4, {{flying_feature_unit, 0}, {flying_feature_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_copy, 3, {{-2, 0}, {flying_feature_features, 320}, {-1, 64}}, {-1, 0}},
    {flying_feature_calls_def_id, 1, {{-2, 0}}, {-1, 1}},
    {flying_feature_calls_count, 2, {{-1, 4}, {-1, 1}}, {-1, 3}},
    {flying_feature_calls_allow, 3, {{-1, 4}, {-2, 0}, {-1, 3}}, {-1, 1}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_copy, 3, {{-2, 0}, {flying_feature_features, 320}, {-1, 64}}, {-1, 0}},
    {flying_feature_calls_def_id, 1, {{-2, 0}}, {-1, 1}},
    {flying_feature_calls_count, 2, {{-1, 4}, {-1, 1}}, {-1, 3}},
    {flying_feature_calls_allow, 3, {{-1, 4}, {-2, 0}, {-1, 3}}, {-1, 1}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_emit, 3, {{-1, 12}, {-1, 0}, {-1, 42}}, {-1, 0}},
    {flying_feature_calls_sleep, 2, {{flying_feature_order, 0}, {-1, 1}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 28}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 28}}, {-1, 1}},
    {flying_feature_calls_place, 10, {{-1, 4}, {-2, 0}, {-1, 3145727}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {flying_feature_target, 0}},
    {flying_feature_calls_rebind, 2, {{flying_feature_order, 18}, {flying_feature_target, 0}}, {-1, 0}},
    {flying_feature_calls_anchor, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 14}},
    {flying_feature_calls_feature_id, 1, {{flying_feature_plot, 14}}, {-1, 65530}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_activity, 3, {{flying_feature_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65535}},
    {flying_feature_calls_chat, 2, {{flying_feature_unit, 0}, {-3, 0}}, {-1, 0}},
    {flying_feature_calls_activity, 3, {{flying_feature_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 84}},
    {flying_feature_calls_animate, 1, {{flying_feature_plot, 84}}, {-1, 1}},
    {flying_feature_calls_alloc, 1, {{-1, 54}}, {flying_feature_made, 0}},
    {flying_feature_calls_attach_goal, 2, {{flying_feature_order, 0}, {flying_feature_made, 0}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 84}},
    {flying_feature_calls_animate, 1, {{flying_feature_plot, 84}}, {-1, 1}},
    {flying_feature_calls_roll, 1, {{-1, 9362}}, {-1, 7445}},
    {flying_feature_calls_roll, 1, {{-1, 9362}}, {-1, 4985}},
    {flying_feature_calls_roll, 1, {{-1, 8}}, {-1, 1}},
    {flying_feature_calls_roll, 1, {{-1, 8}}, {-1, 2}},
    {flying_feature_calls_alloc, 1, {{-1, 54}}, {flying_feature_made, 0}},
    {flying_feature_calls_attach_goal, 2, {{flying_feature_order, 0}, {flying_feature_made, 0}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 84}},
    {flying_feature_calls_animate, 1, {{flying_feature_plot, 84}}, {-1, 1}},
    {flying_feature_calls_roll, 1, {{-1, 9362}}, {-1, 7445}},
    {flying_feature_calls_roll, 1, {{-1, 9362}}, {-1, 4985}},
    {flying_feature_calls_roll, 1, {{-1, 8}}, {-1, 1}},
    {flying_feature_calls_roll, 1, {{-1, 8}}, {-1, 2}},
    {flying_feature_calls_alloc, 1, {{-1, 54}}, {flying_feature_made, 0}},
    {flying_feature_calls_attach_goal, 2, {{flying_feature_order, 0}, {flying_feature_made, 0}}, {-1, 0}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_raise_kind, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_animate, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_animate, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_roll, 1, {{-1, 50}}, {-1, 7}},
    {flying_feature_calls_locate, 3, {{flying_feature_order, 34}, {-2, 0}, {-2, 0}}, {-1, 65537}},
    {flying_feature_calls_plot, 1, {{flying_feature_order, 34}}, {flying_feature_plot, 0}},
    {flying_feature_calls_animate, 1, {{flying_feature_plot, 0}}, {-1, 1}},
    {flying_feature_calls_roll, 1, {{-1, 50}}, {-1, 0}},
};
// End of reference cases zgmhypwwmv.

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
    if (name == "alloc" && a[0].offset == sizeof(orders::OrderTarget))
        return;
    const auto take = [&](std::string_view expected) -> const Hit* {
        while (next < w.hit_n) {
            const auto& hit = w.hits[next++];
            const std::string_view actual(hit.name);
            if (actual == "follow" || actual == "decompose" || actual == "pose" ||
                (actual == "heading" && w.measured))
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
        OA_CHECK(lookup && lookup->text == (w.measured ? "VTOL_HELPBUILD" : "HELPBUILD"));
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
    } else if (name == "start") {
        // The angle is a word. The upper half of the argument is left over from the heading.
        OA_CHECK(hit->u0 == static_cast<uint16_t>(a[2].offset));
    } else if (name == "finish") {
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
    } else if (name == "begin-flight") {
        OA_CHECK(hit->u0 == a[2].offset && hit->u1 == a[3].offset);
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
    if constexpr (requires { c.defs_flies; }) {
        w.measured = true;
        w.defs[0].trait_flags = c.defs_flies;
        w.order.pos_y = c.order_y;
        if (std::string_view(c.name) == "turn early")
            w.random_state = 50; // Its first roll of fifty is zero.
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
    orders::OrderTarget flown{};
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
        else if (change.buffer == build_made)
            reinterpret_cast<unsigned char*>(&flown)[offset] = change.value;
        else {
            OA_CHECK(change.buffer == build_anims);
            slot = static_cast<int>(offset / sizeof(FeatureAnimation));
            OA_CHECK(offset % sizeof(FeatureAnimation) == 60);
            decompose = change.value;
        }
    }
    if (changed_link)
        order.target = linked ? 1u : 0u;
    uint32_t random = w.random_state;
    const int32_t result = routine(w.unit, w.order, c.flags, w.env);
    OA_CHECK(result == c.result);
    // The owner and the link are references, which the two stores number differently.
    OA_CHECK(flown.flags == w.flown.flags && flown.arrival_radius == w.flown.arrival_radius);
    OA_CHECK(flown.altitude == w.flown.altitude && flown.bearing == w.flown.bearing);
    OA_CHECK(flown.query_point == w.flown.query_point && flown.stand_off == w.flown.stand_off);
    OA_CHECK(
        flown.position_x == w.flown.position_x && flown.position_y == w.flown.position_y &&
        flown.position_z == w.flown.position_z
    );
    if (std::string_view(c.name) == "name limit")
        OA_CHECK(w.seen_name == std::string(63, 'a'));
    if (std::string_view(c.name) == "name cut")
        OA_CHECK(w.seen_name == std::string(62, 'a'));
    OA_CHECK(std::memcmp(&order, &w.order, sizeof order) == 0);
    OA_CHECK(std::memcmp(&unit, &w.unit, sizeof unit) == 0);
    OA_CHECK(std::memcmp(&target, &w.target, sizeof target) == 0);
    OA_CHECK(w.decompose_slot == slot && w.decompose_stored == decompose);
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
    constexpr const char* flying_feature_names[] = {
        "activity",       "chat",         "script",  "sleep",  "emit",   "roll",
        "weapon",         "start",        "place",   "rebind", "locate", "plot",
        "resurrect-kind", "animate-kind", "ground",  "count",  "allow",  "anchor",
        "feature_id",     "mark-cell",    "mission", "finish", "bind",   "choose",
        "alloc",          "fill",         "attach",  "copy",   "def-id", "begin-flight",
        "attach-goal"
    };
    for (const auto& c : flying_feature_cases)
        check_record(
            world,
            c,
            flying_feature_calls,
            flying_feature_changes,
            flying_feature_names,
            orders::sim_order_vtol_resurrect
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

// Reference cases, generated: set mrgxvgzrtg, 5 cases. Do not edit by hand.
enum ScriptMarkBuffer : int8_t { script_mark_unit, script_mark_order };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScriptMarkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScriptMarkCase {
    ScriptMarkRef builder{};
    ScriptMarkRef current{};
    uint32_t mask{};
    uint8_t unit_bits{};
    uint32_t order_pieces{};
    int32_t result{};
    /// Index into script_mark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ScriptMarkCase script_mark_cases[] = {
    {{script_mark_unit, 0}, {script_mark_order, 0}, 2u, 0u, 4294967295u, 2, 0, 4},
    {{script_mark_unit, 0}, {script_mark_order, 0}, 2u, 1u, 128u, 1, 4, 0},
    {{script_mark_unit, 0}, {script_mark_order, 0}, 0u, 254u, 9u, 2, 4, 1},
    {{script_mark_unit, 0}, {script_mark_order, 0}, 2147483668u, 2u, 256u, 2, 5, 3},
    {{script_mark_unit, 0}, {script_mark_order, 0}, 10u, 255u, 4096u, 1, 8, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScriptMarkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScriptMarkChange script_mark_changes[] = {
    {script_mark_order, 6, 0x06},
    {script_mark_order, 7, 0x00},
    {script_mark_order, 8, 0x00},
    {script_mark_order, 9, 0x00},
    {script_mark_order, 6, 0x04},
    {script_mark_order, 6, 0x14},
    {script_mark_order, 7, 0x00},
    {script_mark_order, 9, 0x80},
};
// End of reference cases mrgxvgzrtg.

void check_script_mark() {
    for (const auto& c : script_mark_cases) {
        KingdomsUnit unit{};
        unit.script_bits = c.unit_bits;
        orders::KingdomsOrder order{};
        order.pieces = c.order_pieces;
        auto expected = order;
        auto bytes = std::as_writable_bytes(std::span{&expected, 1});
        for (const auto& change :
             std::span{script_mark_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == script_mark_order);
            bytes[change.offset] = std::byte{change.value};
        }
        OA_CHECK(orders::sim_mark_unless_script_bit(unit, order, c.mask) == c.result);
        OA_CHECK(std::memcmp(&order, &expected, sizeof(order)) == 0);
    }
}

// Reference cases, generated: set jtvkjrnykn, 40 cases. Do not edit by hand.
enum FactoryBuffer : int8_t {
    factory_unit,
    factory_order,
    factory_target,
    factory_defs,
    factory_seat,
    factory_game,
    factory_pool,
    factory_point
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FactoryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FactoryCase {
    const char* name{};
    FactoryRef worker{};
    FactoryRef job{};
    uint32_t events{};
    FactoryRef unit_def{};
    FactoryRef unit_seat{};
    uint32_t unit_script{};
    uint8_t unit_owner{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    FactoryRef order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int32_t order_kind{};
    int32_t order_extra{};
    uint32_t target_model{};
    /// Bit pattern.
    uint32_t target_remaining{};
    uint32_t target_flags{};
    /// Bit pattern.
    uint32_t defs_work{};
    int16_t defs_width{};
    int16_t defs_depth{};
    /// Bit pattern.
    uint32_t defs_income{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    uint8_t seat_index{};
    FactoryRef seat_pool{};
    uint8_t game_live{};
    FactoryRef game_defs{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    FactoryRef match{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into factory_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into factory_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FactoryCase factory_cases[] = {
    {"cancel no target",
     {factory_unit, 0},
     {factory_order, 0},
     2u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     1u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     5,
     false,
     0,
     0,
     0,
     0,
     1},
    {"cancel first",
     {factory_unit, 0},
     {factory_order, 0},
     10u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     3u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     5,
     false,
     0,
     0,
     0,
     1,
     3},
    {"interrupted",
     {factory_unit, 0},
     {factory_order, 0},
     8u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     1u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     (-2147483647 - 1),
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     0,
     false,
     0,
     0,
     6,
     4,
     2},
    {"dead",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     3u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     10000000,
     59u,
     0x3e800000u,
     0u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     0,
     false,
     0,
     6,
     2,
     6,
     2},
    {"held",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     3u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     9999999,
     59u,
     0x3e800000u,
     16781312u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     0,
     false,
     0,
     8,
     3,
     8,
     2},
    {"clear before refusing",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     16777217u,
     0u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     7,
     false,
     0,
     11,
     2,
     10,
     1},
    {"empty",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     0u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     0,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     5,
     false,
     0,
     13,
     0,
     11,
     2},
    {"negative",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     0u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     -1,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     5,
     false,
     0,
     13,
     0,
     13,
     2},
    {"last",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     0u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     1,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     13,
     2,
     15,
     2},
    {"armed",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     184549409u,
     0u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     15,
     0,
     17,
     3},
    {"waiting",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     2u,
     50331681u,
     1u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     2,
     false,
     0,
     15,
     2,
     20,
     0},
    {"ready",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     1u,
     50331681u,
     1u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     17,
     0,
     20,
     0},
    {"site busy",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     0,
     -234567,
     -1,
     {factory_game, 0},
     7u,
     2,
     true,
     117649u,
     17,
     10,
     20,
     4},
    {"rejected",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     8,
     false,
     0,
     27,
     8,
     24,
     8},
    {"no more units",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     4,
     false,
     0,
     35,
     10,
     32,
     9},
    {"allowed",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     45,
     10,
     41,
     12},
    {"missing piece",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331682u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     0,
     -234567,
     -1,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     55,
     11,
     53,
     12},
    {"low",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3e6b851fu,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     8,
     false,
     0,
     66,
     8,
     65,
     3},
    {"above",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3e75c28fu,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     74,
     10,
     68,
     12},
    {"income",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x3c343958u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3d4ccccdu,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     84,
     10,
     80,
     12},
    {"small income",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x3c1374bcu,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3d4ccccdu,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     8,
     false,
     0,
     94,
     8,
     92,
     3},
    {"unoccupied",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     0u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3d4ccccdu,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     102,
     10,
     95,
     12},
    {"human",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     1u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3d4ccccdu,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     112,
     10,
     107,
     12},
    {"empty roster",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     0u,
     {factory_defs, 0},
     0x3d4ccccdu,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     122,
     10,
     119,
     12},
    {"no check",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331649u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3d4ccccdu,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     132,
     10,
     131,
     12},
    {"outside",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     2u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     10u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3d4ccccdu,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     142,
     10,
     143,
     12},
    {"no target",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     3u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     7,
     false,
     0,
     152,
     0,
     155,
     0},
    {"working",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     3u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     2,
     false,
     0,
     152,
     1,
     155,
     4},
    {"no progress",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     3u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     2,
     false,
     0,
     153,
     1,
     159,
     2},
    {"finished",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     3u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x00000000u,
     16777216u,
     0x42910000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     1,
     false,
     0,
     154,
     0,
     161,
     3},
    {"finish one",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     4u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     1,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     0,
     false,
     0,
     154,
     3,
     164,
     3},
    {"finish repeat",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     4u,
     2048u,
     {factory_target, 0},
     8,
     9,
     10,
     1,
     10000000,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     0,
     false,
     0,
     157,
     2,
     167,
     3},
    {"finish null",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     4u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     7u,
     0,
     false,
     0,
     159,
     1,
     170,
     3},
    {"state 5",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     5u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     5u,
     1,
     true,
     84035u,
     160,
     1,
     173,
     1},
    {"state 6",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     6u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     6u,
     1,
     true,
     100842u,
     161,
     1,
     174,
     1},
    {"state 23",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     23u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     23u,
     1,
     true,
     386561u,
     162,
     1,
     175,
     1},
    {"state 24",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     24u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     24u,
     1,
     true,
     403368u,
     163,
     1,
     176,
     1},
    {"state 25",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     25u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     25u,
     4,
     false,
     0,
     164,
     1,
     177,
     0},
    {"state 26",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     26u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     26u,
     7,
     false,
     0,
     165,
     0,
     177,
     0},
    {"state 255",
     {factory_unit, 0},
     {factory_order, 0},
     0u,
     {factory_defs, 0},
     {factory_seat, 0},
     37u,
     2u,
     0u,
     50331681u,
     255u,
     2048u,
     {-1, 0},
     8,
     9,
     10,
     1,
     4,
     59u,
     0x3e800000u,
     16777216u,
     0x42c80000u,
     2,
     3,
     0x00000000u,
     1u,
     2u,
     2u,
     {factory_pool, 0},
     1u,
     {factory_defs, 0},
     0x3f800000u,
     4194304,
     -234567,
     6291456,
     {factory_game, 0},
     255u,
     7,
     false,
     0,
     165,
     0,
     177,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FactoryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FactoryChange factory_changes[] = {
    {factory_order, 23, 0x00}, {factory_order, 25, 0x00}, {factory_order, 82, 0xff},
    {factory_order, 83, 0xff}, {factory_order, 84, 0xff}, {factory_order, 85, 0x7f},
    {factory_order, 23, 0x00}, {factory_order, 25, 0x00}, {factory_order, 23, 0x00},
    {factory_order, 25, 0x00}, {factory_order, 82, 0x7e}, {factory_order, 23, 0x00},
    {factory_order, 25, 0x00}, {factory_order, 23, 0x00}, {factory_order, 25, 0x00},
    {factory_order, 6, 0x06},  {factory_order, 7, 0x00},  {factory_order, 6, 0x02},
    {factory_order, 34, 0x00}, {factory_order, 38, 0xb9}, {factory_order, 39, 0x6b},
    {factory_order, 40, 0xfc}, {factory_order, 41, 0xff}, {factory_order, 42, 0xff},
    {factory_order, 43, 0xff}, {factory_order, 44, 0xff}, {factory_order, 45, 0xff},
    {factory_order, 34, 0x00}, {factory_order, 36, 0x40}, {factory_order, 38, 0xb9},
    {factory_order, 39, 0x6b}, {factory_order, 40, 0xfc}, {factory_order, 41, 0xff},
    {factory_order, 42, 0x00}, {factory_order, 44, 0x60}, {factory_order, 5, 0x05},
    {factory_order, 6, 0x02},  {factory_order, 34, 0x00}, {factory_order, 36, 0x40},
    {factory_order, 38, 0xb9}, {factory_order, 39, 0x6b}, {factory_order, 40, 0xfc},
    {factory_order, 41, 0xff}, {factory_order, 42, 0x00}, {factory_order, 44, 0x60},
    {factory_order, 23, 0x13}, {factory_order, 25, 0x38}, {factory_order, 34, 0x00},
    {factory_order, 36, 0x40}, {factory_order, 38, 0xb9}, {factory_order, 39, 0x6b},
    {factory_order, 40, 0xfc}, {factory_order, 41, 0xff}, {factory_order, 42, 0x00},
    {factory_order, 44, 0x60}, {factory_order, 23, 0x13}, {factory_order, 25, 0x38},
    {factory_order, 34, 0x00}, {factory_order, 38, 0xb9}, {factory_order, 39, 0x6b},
    {factory_order, 40, 0xfc}, {factory_order, 41, 0xff}, {factory_order, 42, 0xff},
    {factory_order, 43, 0xff}, {factory_order, 44, 0xff}, {factory_order, 45, 0xff},
    {factory_order, 34, 0x00}, {factory_order, 36, 0x40}, {factory_order, 38, 0xb9},
    {factory_order, 39, 0x6b}, {factory_order, 40, 0xfc}, {factory_order, 41, 0xff},
    {factory_order, 42, 0x00}, {factory_order, 44, 0x60}, {factory_order, 23, 0x13},
    {factory_order, 25, 0x38}, {factory_order, 34, 0x00}, {factory_order, 36, 0x40},
    {factory_order, 38, 0xb9}, {factory_order, 39, 0x6b}, {factory_order, 40, 0xfc},
    {factory_order, 41, 0xff}, {factory_order, 42, 0x00}, {factory_order, 44, 0x60},
    {factory_order, 23, 0x13}, {factory_order, 25, 0x38}, {factory_order, 34, 0x00},
    {factory_order, 36, 0x40}, {factory_order, 38, 0xb9}, {factory_order, 39, 0x6b},
    {factory_order, 40, 0xfc}, {factory_order, 41, 0xff}, {factory_order, 42, 0x00},
    {factory_order, 44, 0x60}, {factory_order, 34, 0x00}, {factory_order, 36, 0x40},
    {factory_order, 38, 0xb9}, {factory_order, 39, 0x6b}, {factory_order, 40, 0xfc},
    {factory_order, 41, 0xff}, {factory_order, 42, 0x00}, {factory_order, 44, 0x60},
    {factory_order, 23, 0x13}, {factory_order, 25, 0x38}, {factory_order, 34, 0x00},
    {factory_order, 36, 0x40}, {factory_order, 38, 0xb9}, {factory_order, 39, 0x6b},
    {factory_order, 40, 0xfc}, {factory_order, 41, 0xff}, {factory_order, 42, 0x00},
    {factory_order, 44, 0x60}, {factory_order, 23, 0x13}, {factory_order, 25, 0x38},
    {factory_order, 34, 0x00}, {factory_order, 36, 0x40}, {factory_order, 38, 0xb9},
    {factory_order, 39, 0x6b}, {factory_order, 40, 0xfc}, {factory_order, 41, 0xff},
    {factory_order, 42, 0x00}, {factory_order, 44, 0x60}, {factory_order, 23, 0x13},
    {factory_order, 25, 0x38}, {factory_order, 34, 0x00}, {factory_order, 36, 0x40},
    {factory_order, 38, 0xb9}, {factory_order, 39, 0x6b}, {factory_order, 40, 0xfc},
    {factory_order, 41, 0xff}, {factory_order, 42, 0x00}, {factory_order, 44, 0x60},
    {factory_order, 23, 0x13}, {factory_order, 25, 0x38}, {factory_order, 34, 0x00},
    {factory_order, 36, 0x40}, {factory_order, 38, 0xb9}, {factory_order, 39, 0x6b},
    {factory_order, 40, 0xfc}, {factory_order, 41, 0xff}, {factory_order, 42, 0x00},
    {factory_order, 44, 0x60}, {factory_order, 23, 0x13}, {factory_order, 25, 0x38},
    {factory_order, 34, 0x00}, {factory_order, 36, 0x40}, {factory_order, 38, 0xb9},
    {factory_order, 39, 0x6b}, {factory_order, 40, 0xfc}, {factory_order, 41, 0xff},
    {factory_order, 42, 0x00}, {factory_order, 44, 0x60}, {factory_order, 6, 0x4a},
    {factory_order, 6, 0x4a},  {factory_order, 23, 0x00}, {factory_order, 25, 0x00},
    {factory_order, 82, 0x00}, {factory_order, 23, 0x00}, {factory_order, 25, 0x00},
    {factory_order, 82, 0x03}, {factory_order, 6, 0x02},  {factory_order, 6, 0x02},
    {factory_order, 6, 0x02},  {factory_order, 6, 0x02},  {factory_order, 5, 0x02},
};

enum FactoryCalled : uint8_t {
    factory_calls_complete,
    factory_calls_damage,
    factory_calls_activity,
    factory_calls_chat,
    factory_calls_bind,
    factory_calls_refresh,
    factory_calls_query,
    factory_calls_position,
    factory_calls_foot,
    factory_calls_sleep,
    factory_calls_place,
    factory_calls_count,
    factory_calls_allow,
    factory_calls_carry,
    factory_calls_lookup,
    factory_calls_queue,
    factory_calls_find,
    factory_calls_start,
    factory_calls_send,
    factory_calls_advance,
    factory_calls_nano,
    factory_calls_spark
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FactoryCall {
    FactoryCalled called{};
    uint8_t argument_count{};
    FactoryRef arguments[11]{};
    FactoryRef result{};
};

inline constexpr FactoryCall factory_calls[] = {
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 9}, {-1, 0}}, {-1, 0}},
    {factory_calls_complete, 3, {{factory_unit, 0}, {factory_target, 0}, {-1, 0}}, {-1, 0}},
    {factory_calls_damage,
     5,
     {{factory_unit, 0}, {factory_target, 0}, {-1, 30000}, {-1, 11}, {-1, 0}},
     {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 9}, {-1, 0}}, {-1, 0}},
    {factory_calls_chat, 2, {{factory_unit, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_chat, 2, {{factory_unit, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_chat, 2, {{factory_unit, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {factory_calls_refresh, 1, {{factory_unit, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 4294901759}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {factory_calls_sleep, 2, {{factory_order, 0}, {-1, 11}}, {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-3, 0},
      {-1, 4294732729},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_count, 2, {{-1, 2}, {-3, 0}}, {-1, 17}},
    {factory_calls_allow, 3, {{-3, 0}, {-1, 939524097}, {-1, 17}}, {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 9}, {-1, 0}}, {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-3, 0},
      {-1, 4294732729},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_count, 2, {{-1, 2}, {-3, 0}}, {-1, 17}},
    {factory_calls_allow, 3, {{-3, 0}, {-1, 939524097}, {-1, 17}}, {-1, 1}},
    {factory_calls_chat, 2, {{factory_unit, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_sleep, 2, {{factory_order, 0}, {-1, 1}}, {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-3, 0},
      {-1, 4294732729},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {factory_target, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {factory_target, 0}}, {-1, 0}},
    {factory_calls_carry,
     5,
     {{factory_target, 0}, {factory_unit, 0}, {-1, 6}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {factory_calls_lookup, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_queue,
     11,
     {{-1, 33},
      {-1, 1},
      {factory_target, 0},
      {factory_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {factory_calls_find, 2, {{-1, 37}, {-3, 0}}, {-1, 42}},
    {factory_calls_start,
     9,
     {{-1, 37}, {-1, 42}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_send,
     7,
     {{factory_unit, 0}, {-1, 42}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 4294967295}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 4294901759}, {-1, 2}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-1, 0},
      {-1, 4294732729},
      {-1, 4294967295},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {factory_target, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {factory_target, 0}}, {-1, 0}},
    {factory_calls_carry,
     5,
     {{factory_target, 0}, {factory_unit, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {factory_calls_lookup, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_queue,
     11,
     {{-1, 4294967073},
      {-1, 1},
      {factory_target, 0},
      {factory_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {factory_calls_find, 2, {{-1, 37}, {-3, 0}}, {-1, 42}},
    {factory_calls_start,
     9,
     {{-1, 37}, {-1, 42}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_send,
     7,
     {{factory_unit, 0}, {-1, 42}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-3, 0},
      {-1, 4294732729},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {factory_target, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {factory_target, 0}}, {-1, 0}},
    {factory_calls_carry,
     5,
     {{factory_target, 0}, {factory_unit, 0}, {-1, 6}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {factory_calls_lookup, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_queue,
     11,
     {{-1, 33},
      {-1, 1},
      {factory_target, 0},
      {factory_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {factory_calls_find, 2, {{-1, 37}, {-3, 0}}, {-1, 42}},
    {factory_calls_start,
     9,
     {{-1, 37}, {-1, 42}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_send,
     7,
     {{factory_unit, 0}, {-1, 42}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-3, 0},
      {-1, 4294732729},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {factory_target, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {factory_target, 0}}, {-1, 0}},
    {factory_calls_carry,
     5,
     {{factory_target, 0}, {factory_unit, 0}, {-1, 6}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {factory_calls_lookup, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_queue,
     11,
     {{-1, 33},
      {-1, 1},
      {factory_target, 0},
      {factory_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {factory_calls_find, 2, {{-1, 37}, {-3, 0}}, {-1, 42}},
    {factory_calls_start,
     9,
     {{-1, 37}, {-1, 42}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_send,
     7,
     {{factory_unit, 0}, {-1, 42}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-3, 0},
      {-1, 4294732729},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {factory_target, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {factory_target, 0}}, {-1, 0}},
    {factory_calls_carry,
     5,
     {{factory_target, 0}, {factory_unit, 0}, {-1, 6}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {factory_calls_lookup, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_queue,
     11,
     {{-1, 33},
      {-1, 1},
      {factory_target, 0},
      {factory_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {factory_calls_find, 2, {{-1, 37}, {-3, 0}}, {-1, 42}},
    {factory_calls_start,
     9,
     {{-1, 37}, {-1, 42}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_send,
     7,
     {{factory_unit, 0}, {-1, 42}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-3, 0},
      {-1, 4294732729},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {factory_target, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {factory_target, 0}}, {-1, 0}},
    {factory_calls_carry,
     5,
     {{factory_target, 0}, {factory_unit, 0}, {-1, 6}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {factory_calls_lookup, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_queue,
     11,
     {{-1, 33},
      {-1, 1},
      {factory_target, 0},
      {factory_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {factory_calls_find, 2, {{-1, 37}, {-3, 0}}, {-1, 42}},
    {factory_calls_start,
     9,
     {{-1, 37}, {-1, 42}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_send,
     7,
     {{factory_unit, 0}, {-1, 42}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-3, 0},
      {-1, 4294732729},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {factory_target, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {factory_target, 0}}, {-1, 0}},
    {factory_calls_carry,
     5,
     {{factory_target, 0}, {factory_unit, 0}, {-1, 6}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {factory_calls_lookup, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_queue,
     11,
     {{-1, 33},
      {-1, 1},
      {factory_target, 0},
      {factory_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {factory_calls_find, 2, {{-1, 37}, {-3, 0}}, {-1, 42}},
    {factory_calls_start,
     9,
     {{-1, 37}, {-1, 42}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_send,
     7,
     {{factory_unit, 0}, {-1, 42}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-3, 0},
      {-1, 4294732729},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {factory_target, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {factory_target, 0}}, {-1, 0}},
    {factory_calls_carry,
     5,
     {{factory_target, 0}, {factory_unit, 0}, {-1, 6}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {factory_calls_lookup, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_queue,
     11,
     {{-1, 33},
      {-1, 1},
      {factory_target, 0},
      {factory_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {factory_calls_find, 2, {{-1, 37}, {-3, 0}}, {-1, 42}},
    {factory_calls_start,
     9,
     {{-1, 37}, {-1, 42}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_send,
     7,
     {{factory_unit, 0}, {-1, 42}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_query, 6, {{-1, 37}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {factory_calls_position, 3, {{-2, 0}, {factory_unit, 0}, {-1, 6}}, {factory_point, 0}},
    {factory_calls_foot,
     5,
     {{factory_defs, 676}, {-1, 0}, {-1, 327683}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {factory_calls_place,
     10,
     {{-2, 0},
      {-1, 4294705153},
      {-3, 0},
      {-1, 4294732729},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 1},
      {-1, 0}},
     {factory_target, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {factory_target, 0}}, {-1, 0}},
    {factory_calls_carry,
     5,
     {{factory_target, 0}, {factory_unit, 0}, {-1, 6}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {factory_calls_lookup, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {factory_calls_queue,
     11,
     {{-1, 33},
      {-1, 1},
      {factory_target, 0},
      {factory_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {factory_calls_find, 2, {{-1, 37}, {-3, 0}}, {-1, 42}},
    {factory_calls_start,
     9,
     {{-1, 37}, {-1, 42}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_send,
     7,
     {{factory_unit, 0}, {-1, 42}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {factory_calls_advance, 3, {{factory_unit, 0}, {factory_target, 0}, {-1, 1079334228}}, {-1, 1}},
    {factory_calls_nano, 2, {{factory_unit, 0}, {-2, 0}}, {-1, 0}},
    {factory_calls_spark, 3, {{-1, 59}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {factory_calls_sleep, 2, {{factory_order, 0}, {-1, 1}}, {-1, 0}},
    {factory_calls_advance, 3, {{factory_unit, 0}, {factory_target, 0}, {-1, 1079334228}}, {-1, 0}},
    {factory_calls_sleep, 2, {{factory_order, 0}, {-1, 1}}, {-1, 0}},
    {factory_calls_advance, 3, {{factory_unit, 0}, {factory_target, 0}, {-1, 1075489450}}, {-1, 1}},
    {factory_calls_nano, 2, {{factory_unit, 0}, {-2, 0}}, {-1, 0}},
    {factory_calls_spark, 3, {{-1, 59}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {factory_calls_complete, 3, {{factory_unit, 0}, {factory_target, 0}, {-1, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {factory_calls_complete, 3, {{factory_unit, 0}, {factory_target, 0}, {-1, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_activity, 3, {{factory_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {factory_calls_complete, 3, {{factory_unit, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {factory_calls_bind, 2, {{factory_order, 18}, {-1, 0}}, {-1, 0}},
    {factory_calls_sleep, 2, {{factory_order, 0}, {-1, 12}}, {-1, 0}},
    {factory_calls_sleep, 2, {{factory_order, 0}, {-1, 19}}, {-1, 0}},
    {factory_calls_sleep, 2, {{factory_order, 0}, {-1, 18}}, {-1, 0}},
    {factory_calls_sleep, 2, {{factory_order, 0}, {-1, 10}}, {-1, 0}},
};
// End of reference cases jtvkjrnykn.

struct FactoryRun {
    const FactoryCase& input;
    std::span<const FactoryCall> calls;
    KingdomsUnit builder{};
    KingdomsUnit target{};
    KingdomsOrder order{};
    KingdomsPlayer seat{};
    KingdomsPlayerPool pool{};
    KingdomsUnitDef defs[2]{};
    MapPlot plots[144]{};

    FactoryRun(const FactoryCase& c)
        : input(c), calls(std::span{factory_calls}.subspan(c.first_call, c.call_count)) {}

    const FactoryCall& next(FactoryCalled op) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return factory_calls[0];
        const auto& call = calls.front();
        OA_CHECK(call.called == op);
        calls = calls.subspan(1);
        return call;
    }
};

FactoryRun& run(void* context) {
    return *static_cast<FactoryRun*>(context);
}

void check_factory(const FactoryCase& c) {
    using namespace oa::kingdoms::sim::orders;
    static KingdomsGame game{};
    FactoryRun f(c);
    auto& u = f.builder;
    u.flags = c.unit_flags;
    u.script = c.unit_script;
    u.script_bits = c.unit_bits;
    u.seat_byte = c.unit_owner;
    f.seat.index = c.seat_index;
    f.seat.occupied = c.seat_occupied;
    f.seat.status = c.seat_status;
    f.pool.ratio = std::bit_cast<float>(c.pool_ratio);
    f.defs[0].worker_time = std::bit_cast<float>(c.defs_work);
    f.defs[1].footprint_x = c.defs_width;
    f.defs[1].footprint_z = c.defs_depth;
    f.defs[1].mogrium_income = std::bit_cast<float>(c.defs_income);
    f.defs[1].bmcode = 1;
    f.target.flags = c.target_flags;
    f.target.script_machine = c.target_model;
    f.target.build_remaining = std::bit_cast<float>(c.target_remaining);
    game.players[2].units_live = c.game_live;
    game.unit_array_begin = 100;
    game.map_tiles_x = 12;
    game.map_tiles_y = 12;
    for (auto& p : f.plots)
        p.feature = 0xffff;
    auto& job = f.order;
    job.state = c.order_state;
    job.extra = c.order_extra;
    job.count = c.order_kind;
    job.target = c.order_target.buffer == factory_target ? 1 : 0;
    job.pieces = c.order_pieces;
    job.pos_x = c.order_x;
    job.pos_y = c.order_y;
    job.pos_z = c.order_z;
    auto expected = job;
    auto bytes = std::as_writable_bytes(std::span{&expected, 1});
    for (auto change : std::span{factory_changes}.subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == factory_order);
        // Unit links use a slot here. Rebuild them from the recorded rebind.
        if (change.offset >= offsetof(KingdomsOrder, target) &&
            change.offset < offsetof(KingdomsOrder, link_next))
            continue;
        bytes[change.offset] = std::byte{change.value};
    }
    for (const auto& call : f.calls) {
        if (call.called == factory_calls_bind)
            expected.target = call.arguments[1].buffer == factory_target ? 1 : 0;
        if (call.called == factory_calls_foot && call.arguments[3].offset == 1 &&
            call.result.offset == 1) {
            // Make only the recorded footprint pass the height check.
            for (auto& plot : f.plots)
                plot.high_height = 1;
            const auto origin = static_cast<uint32_t>(call.arguments[2].offset);
            for (int z = 0; z < c.defs_depth; ++z)
                for (int x = 0; x < c.defs_width; ++x)
                    f.plots[((origin >> 16) + z) * 12 + (origin & 65535) + x].high_height = 0;
        }
    }
    ConstructionEnv env{};
    env.game = &game;
    env.unit_defs = f.defs;
    env.map_world.game = &game;
    env.map_world.plots = f.plots;
    uint32_t random = c.seed;
    env.random_state = &random;
    auto& h = env.hooks;
    h.context = &f;
    h.unit_at = [](void* p, uint32_t link) {
        OA_CHECK(link == 1);
        return &run(p).target;
    };
    h.seat_of = [](void* p, const KingdomsUnit& unit) {
        OA_CHECK(&unit == &run(p).builder);
        return &run(p).seat;
    };
    h.pool_of = [](void* p, const KingdomsPlayer& seat) {
        OA_CHECK(&seat == &run(p).seat);
        return &run(p).pool;
    };
    h.definition_of = [](void* p, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
        OA_CHECK(&unit == &run(p).builder);
        return run(p).defs;
    };
    h.set_activity = [](void* p, KingdomsUnit& unit, uint32_t mask, uint32_t mode) {
        auto a = run(p).next(factory_calls_activity).arguments;
        OA_CHECK(&unit == &run(p).builder && mask == a[1].offset && mode == a[2].offset);
    };
    h.rebind = [](void* p, KingdomsOrder& o, KingdomsUnit* subject) {
        auto a = run(p).next(factory_calls_bind).arguments;
        OA_CHECK(&o == &run(p).order);
        OA_CHECK(subject == (a[1].buffer == factory_target ? &run(p).target : nullptr));
        o.target = subject ? 1 : 0;
    };
    h.unit_chatter = [](void* p, KingdomsUnit& unit, const char* key) {
        run(p).next(factory_calls_chat);
        OA_CHECK(&unit == &run(p).builder);
        OA_CHECK(
            std::string_view(key) == (run(p).input.order_state == 2
                                          ? "UNITCHATTER_NOMOREUNITS"
                                          : "UNITCHATTER_CONSTRUCTIONSTOPPED")
        );
    };
    h.sleep_order = [](void* p, KingdomsOrder& o, int32_t ticks) {
        auto a = run(p).next(factory_calls_sleep).arguments;
        OA_CHECK(&o == &run(p).order && ticks == a[1].offset);
    };
    h.place_unit = [](void* p, const PlaceCall& args) -> KingdomsUnit* {
        const auto& call = run(p).next(factory_calls_place);
        const auto& in = run(p).input;
        auto a = call.arguments;
        OA_CHECK(args.seat == in.unit_owner && args.type == static_cast<uint16_t>(a[1].offset));
        OA_CHECK(args.pos_x == in.point_x && args.pos_y == in.point_y && args.pos_z == in.point_z);
        OA_CHECK(
            args.zero_a == a[5].offset && args.one_a == a[6].offset && args.zero_b == a[7].offset &&
            args.one_b == a[8].offset && args.zero_c == a[9].offset
        );
        return call.result.buffer == factory_target ? &run(p).target : nullptr;
    };
    h.count_type = [](void* p, uint8_t seat, uint16_t type) {
        const auto& call = run(p).next(factory_calls_count);
        OA_CHECK(seat == call.arguments[0].offset && type == run(p).input.order_kind);
        return static_cast<uint32_t>(call.result.offset);
    };
    h.allow_type = [](void* p, uint8_t seat, uint16_t type, uint32_t count) {
        const auto& call = run(p).next(factory_calls_allow);
        OA_CHECK(
            seat == run(p).input.unit_owner &&
            type == static_cast<uint16_t>(call.arguments[1].offset) &&
            count == call.arguments[2].offset
        );
        return static_cast<uint32_t>(call.result.offset);
    };
    h.script_index = [](void* p, const char* name) {
        run(p).next(factory_calls_lookup);
        OA_CHECK(std::string_view(name) == "getbuilt");
        return uint8_t{33};
    };
    h.queue_script = [](void* p, const ScriptCall& q) {
        auto a = run(p).next(factory_calls_queue).arguments;
        OA_CHECK(
            q.index == static_cast<uint8_t>(a[0].offset) && q.one == a[1].offset &&
            q.subject == &run(p).target && q.builder == &run(p).builder
        );
        for (size_t i = 0; i < std::size(q.extra); ++i)
            OA_CHECK(q.extra[i] == a[i + 4].offset);
    };
    h.advance_build = [](void* p, KingdomsUnit& unit, KingdomsUnit& target, float amount) {
        const auto& call = run(p).next(factory_calls_advance);
        OA_CHECK(&unit == &run(p).builder && &target == &run(p).target);
        OA_CHECK(std::bit_cast<uint32_t>(amount) == call.arguments[2].offset);
        return static_cast<int32_t>(call.result.offset);
    };
    h.emit_effect = [](void* p, uint32_t model, int32_t direction, int32_t effect) {
        auto a = run(p).next(factory_calls_spark).arguments;
        OA_CHECK(model == a[0].offset && direction == a[1].offset && effect == a[2].offset);
    };
    FactoryHooks factory{};
    factory.context = &f;
    factory.complete = [](void* p, KingdomsUnit& unit, KingdomsUnit* subject, int32_t mode) {
        auto a = run(p).next(factory_calls_complete).arguments;
        OA_CHECK(
            &unit == &run(p).builder &&
            subject == (a[1].buffer == factory_target ? &run(p).target : nullptr) &&
            mode == a[2].offset
        );
    };
    factory.damage = [](void* p,
                        KingdomsUnit& unit,
                        KingdomsUnit& target,
                        int32_t amount,
                        int32_t kind,
                        int32_t direction) {
        auto a = run(p).next(factory_calls_damage).arguments;
        OA_CHECK(&unit == &run(p).builder && &target == &run(p).target);
        OA_CHECK(amount == a[2].offset && kind == a[3].offset && direction == a[4].offset);
    };
    factory.refresh_weapons = [](void* p, KingdomsUnit& unit) {
        run(p).next(factory_calls_refresh);
        OA_CHECK(&unit == &run(p).builder);
    };
    factory.query_piece = [](void* p, KingdomsUnit& unit) {
        auto a = run(p).next(factory_calls_query).arguments;
        OA_CHECK(unit.script == a[0].offset);
        return std::string_view(run(p).input.name) == "missing piece" ? -1 : 6;
    };
    factory.position = [](void* p, KingdomsUnit& unit, int32_t piece) {
        auto& r = run(p);
        auto a = r.next(factory_calls_position).arguments;
        OA_CHECK(&unit == &r.builder && static_cast<uint32_t>(piece) == a[2].offset);
        const auto& foot = r.next(factory_calls_foot);
        OA_CHECK((unit.flags & 3) == foot.arguments[3].offset);
        return CellPoint{r.input.point_x, r.input.point_y, r.input.point_z};
    };
    factory.carry = [](void* p,
                       KingdomsUnit& child,
                       KingdomsUnit* parent,
                       int32_t piece,
                       int32_t mode,
                       int32_t play) {
        auto a = run(p).next(factory_calls_carry).arguments;
        OA_CHECK(&child == &run(p).target && parent == &run(p).builder);
        OA_CHECK(
            static_cast<uint32_t>(piece) == a[2].offset && mode == a[3].offset &&
            play == a[4].offset
        );
    };
    factory.nano_piece = [](void* p, KingdomsUnit& unit) {
        run(p).next(factory_calls_nano);
        OA_CHECK(&unit == &run(p).builder);
    };
    OrderQueueEnv queue{};
    queue.game = &game;
    queue.units = &u;
    queue.unit_count = 1;
    queue.hooks.context = &f;
    queue.hooks.find_script = [](void* p, KingdomsUnit& unit, const char* name) {
        const auto& call = run(p).next(factory_calls_find);
        OA_CHECK(
            std::string_view(name) == "StartBuilding" && unit.script == call.arguments[0].offset
        );
        return static_cast<int32_t>(call.result.offset);
    };
    queue.hooks.start_script = [](void* p,
                                  KingdomsUnit& unit,
                                  int32_t id,
                                  int32_t b,
                                  int32_t d,
                                  int32_t n,
                                  int32_t x,
                                  int32_t y,
                                  int32_t z,
                                  int32_t w) {
        auto a = run(p).next(factory_calls_start).arguments;
        OA_CHECK(
            unit.script == a[0].offset && id == a[1].offset && b == a[2].offset &&
            d == a[3].offset && n == a[4].offset
        );
        OA_CHECK(x == a[5].offset && y == a[6].offset && z == a[7].offset && w == a[8].offset);
    };
    queue.hooks.send_script_call = [](void* p,
                                      uint32_t token,
                                      int32_t id,
                                      int32_t n,
                                      int32_t x,
                                      int32_t y,
                                      int32_t z,
                                      int32_t w) {
        auto a = run(p).next(factory_calls_send).arguments;
        OA_CHECK(token == 100 && id == a[1].offset && n == a[2].offset);
        OA_CHECK(x == a[3].offset && y == a[4].offset && z == a[5].offset && w == a[6].offset);
    };
    OA_CHECK(audio_chatter_for_construction(u, job, c.events, env, queue, factory) == c.result);
    OA_CHECK(random == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(f.calls.empty());
    OA_CHECK(std::memcmp(&expected, &job, sizeof(job)) == 0);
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

// Reference cases, generated: set hrngmshzyh, 28 cases. Do not edit by hand.
enum AdvanceBuildRemainingBuffer : int8_t {
    advance_build_remaining_builder,
    advance_build_remaining_seat,
    advance_build_remaining_pool,
    advance_build_remaining_target,
    advance_build_remaining_kind
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AdvanceBuildRemainingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AdvanceBuildRemainingCase {
    const char* name{};
    AdvanceBuildRemainingRef unit{};
    AdvanceBuildRemainingRef object{};
    /// Bit pattern.
    uint32_t amount{};
    AdvanceBuildRemainingRef builder_seat{};
    AdvanceBuildRemainingRef seat_pool{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    /// Bit pattern.
    uint32_t pool_produced{};
    /// Bit pattern.
    uint32_t pool_requested{};
    /// Bit pattern.
    uint64_t pool_total{};
    AdvanceBuildRemainingRef target_definition{};
    uint32_t target_dirty{};
    /// Bit pattern.
    uint32_t target_remaining{};
    uint16_t target_health{};
    uint32_t target_flags{};
    uint32_t kind_maximum{};
    /// Bit pattern.
    uint32_t kind_cost{};
    /// Bit pattern.
    uint32_t kind_rate{};
    int32_t result{};
    /// Index into advance_build_remaining_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into advance_build_remaining_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AdvanceBuildRemainingCase advance_build_remaining_cases[] = {
    {"finished",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x00000000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     0,
     0,
     0,
     0,
     0},
    {"build",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     0,
     7,
     0,
     0},
    {"no work",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x00000000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     0,
     7,
     1,
     0,
     0},
    {"no ratio",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x00000000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     0,
     8,
     1,
     0,
     0},
    {"delayed",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3e800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     9,
     8,
     0,
     0},
    {"negative ratio",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0xbf800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     0,
     17,
     1,
     0,
     0},
    {"limited",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x40000000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     18,
     9,
     0,
     0},
    {"negative pool",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0xbf800000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     27,
     4,
     0,
     0},
    {"empty",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x00000000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     31,
     4,
     0,
     0},
    {"covered",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x40f00000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     35,
     8,
     0,
     0},
    {"last",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3e000000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     43,
     6,
     0,
     1},
    {"extra",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3dc00000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     49,
     7,
     1,
     1},
    {"reclaim",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0xbf800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     0,
     56,
     9,
     2,
     0},
    {"dismantled",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0xc0000000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     0,
     65,
     2,
     2,
     1},
    {"reclaim over",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0xc0400000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     0,
     67,
     2,
     3,
     1},
    {"partial",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0xbf400000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3dcccccdu,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     0,
     69,
     10,
     4,
     0},
    {"zero rate",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x00000000u,
     1,
     79,
     3,
     4,
     0},
    {"free",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0x00000000u,
     0x3e000000u,
     1,
     82,
     5,
     4,
     0},
    {"negative cost",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     1000u,
     0xc0400000u,
     0x3e000000u,
     1,
     87,
     8,
     4,
     0},
    {"scaled",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x40554fdfu,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x4086147bu,
     0x3f3ba5e3u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f5d013bu,
     17u,
     1u,
     2300u,
     0x43e49000u,
     0x3d70a3d7u,
     1,
     95,
     15,
     4,
     0},
    {"large",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x40400000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f000000u,
     17u,
     1u,
     1179647u,
     0x40400000u,
     0x3d000000u,
     1,
     110,
     8,
     4,
     0},
    {"just under",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3e000001u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     118,
     9,
     4,
     0},
    {"just over",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3dffffffu,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     127,
     9,
     4,
     1},
    {"reclaim edge",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0xc07fffffu,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f000000u,
     17u,
     1u,
     1000u,
     0x42700000u,
     0x3e000000u,
     0,
     136,
     11,
     5,
     0},
    {"full flags",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     4294967295u,
     0x3f400000u,
     17u,
     4294967295u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     147,
     5,
     5,
     0},
    {"no flags",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     0u,
     0x3f400000u,
     17u,
     0u,
     1000u,
     0x42700000u,
     0x3e000000u,
     1,
     152,
     7,
     5,
     0},
    {"no health",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3f800000u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x42480000u,
     0x3f800000u,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f400000u,
     17u,
     1u,
     0u,
     0x42700000u,
     0x3e000000u,
     1,
     159,
     6,
     5,
     0},
    {"small",
     {advance_build_remaining_builder, 0},
     {advance_build_remaining_target, 0},
     0x3cc2f838u,
     {advance_build_remaining_seat, 0},
     {advance_build_remaining_pool, 0},
     0x435c0000u,
     0x3f79999au,
     0x40500000u,
     0x3f000000u,
     0x3ff4000000000000ull,
     {advance_build_remaining_kind, 0},
     42u,
     0x3f698c7eu,
     17u,
     1u,
     2000u,
     0x42a03333u,
     0x3c23d70au,
     1,
     165,
     11,
     5,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AdvanceBuildRemainingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AdvanceBuildRemainingChange advance_build_remaining_changes[] = {
    {advance_build_remaining_pool, 2, 0x2a},     {advance_build_remaining_pool, 19, 0x41},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 266, 0x20},
    {advance_build_remaining_target, 268, 0x77}, {advance_build_remaining_target, 269, 0x01},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_target, 211, 0x10},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_pool, 1, 0x80},
    {advance_build_remaining_pool, 2, 0x40},     {advance_build_remaining_pool, 19, 0x41},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 266, 0x38},
    {advance_build_remaining_target, 268, 0x19}, {advance_build_remaining_target, 269, 0x01},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_target, 211, 0x10},
    {advance_build_remaining_pool, 3, 0x00},     {advance_build_remaining_pool, 19, 0x41},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 264, 0x77},
    {advance_build_remaining_target, 265, 0x77}, {advance_build_remaining_target, 266, 0x37},
    {advance_build_remaining_target, 268, 0x1b}, {advance_build_remaining_target, 269, 0x01},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_pool, 19, 0x41},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 268, 0xfa},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_pool, 19, 0x41},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 268, 0xfa},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_pool, 2, 0x00},
    {advance_build_remaining_pool, 3, 0x00},     {advance_build_remaining_pool, 19, 0x41},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 266, 0x20},
    {advance_build_remaining_target, 268, 0x77}, {advance_build_remaining_target, 269, 0x01},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_pool, 2, 0x2a},
    {advance_build_remaining_pool, 19, 0x41},    {advance_build_remaining_target, 211, 0x10},
    {advance_build_remaining_target, 267, 0x00}, {advance_build_remaining_target, 268, 0xe8},
    {advance_build_remaining_target, 269, 0x03}, {advance_build_remaining_pool, 2, 0x2a},
    {advance_build_remaining_pool, 19, 0x41},    {advance_build_remaining_target, 211, 0x10},
    {advance_build_remaining_target, 266, 0x00}, {advance_build_remaining_target, 267, 0x00},
    {advance_build_remaining_target, 268, 0xe8}, {advance_build_remaining_target, 269, 0x03},
    {advance_build_remaining_pool, 2, 0x66},     {advance_build_remaining_pool, 14, 0x2c},
    {advance_build_remaining_pool, 15, 0x41},    {advance_build_remaining_pool, 29, 0x80},
    {advance_build_remaining_pool, 30, 0x21},    {advance_build_remaining_pool, 31, 0x40},
    {advance_build_remaining_target, 266, 0x60}, {advance_build_remaining_target, 268, 0x7d},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_target, 266, 0x80},
    {advance_build_remaining_target, 268, 0x00}, {advance_build_remaining_target, 266, 0x90},
    {advance_build_remaining_target, 268, 0x00}, {advance_build_remaining_pool, 1, 0x80},
    {advance_build_remaining_pool, 2, 0x5e},     {advance_build_remaining_pool, 14, 0x0e},
    {advance_build_remaining_pool, 15, 0x41},    {advance_build_remaining_pool, 29, 0x80},
    {advance_build_remaining_pool, 30, 0x1b},    {advance_build_remaining_pool, 31, 0x40},
    {advance_build_remaining_target, 266, 0x58}, {advance_build_remaining_target, 268, 0x9c},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_target, 211, 0x10},
    {advance_build_remaining_target, 268, 0xfa}, {advance_build_remaining_target, 305, 0x08},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 266, 0x20},
    {advance_build_remaining_target, 268, 0x77}, {advance_build_remaining_target, 269, 0x01},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_pool, 1, 0x80},
    {advance_build_remaining_pool, 2, 0x49},     {advance_build_remaining_pool, 19, 0x3e},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 266, 0x20},
    {advance_build_remaining_target, 268, 0x77}, {advance_build_remaining_target, 269, 0x01},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_pool, 0, 0x00},
    {advance_build_remaining_pool, 1, 0x00},     {advance_build_remaining_pool, 2, 0x00},
    {advance_build_remaining_pool, 3, 0x00},     {advance_build_remaining_pool, 16, 0xd1},
    {advance_build_remaining_pool, 17, 0x05},    {advance_build_remaining_pool, 18, 0xb4},
    {advance_build_remaining_pool, 19, 0x42},    {advance_build_remaining_target, 211, 0x10},
    {advance_build_remaining_target, 264, 0x87}, {advance_build_remaining_target, 265, 0xa8},
    {advance_build_remaining_target, 266, 0x5a}, {advance_build_remaining_target, 268, 0x4f},
    {advance_build_remaining_target, 269, 0x01}, {advance_build_remaining_target, 305, 0x08},
    {advance_build_remaining_pool, 2, 0x3a},     {advance_build_remaining_pool, 18, 0x18},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 266, 0xf0},
    {advance_build_remaining_target, 267, 0x3e}, {advance_build_remaining_target, 268, 0xff},
    {advance_build_remaining_target, 269, 0x8f}, {advance_build_remaining_target, 305, 0x08},
    {advance_build_remaining_pool, 2, 0x2a},     {advance_build_remaining_pool, 19, 0x41},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 264, 0x00},
    {advance_build_remaining_target, 266, 0x80}, {advance_build_remaining_target, 267, 0x32},
    {advance_build_remaining_target, 268, 0xe7}, {advance_build_remaining_target, 269, 0x03},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_pool, 2, 0x2a},
    {advance_build_remaining_pool, 19, 0x41},    {advance_build_remaining_target, 211, 0x10},
    {advance_build_remaining_target, 264, 0x00}, {advance_build_remaining_target, 265, 0x00},
    {advance_build_remaining_target, 266, 0x00}, {advance_build_remaining_target, 267, 0x00},
    {advance_build_remaining_target, 268, 0xe8}, {advance_build_remaining_target, 269, 0x03},
    {advance_build_remaining_pool, 2, 0xa0},     {advance_build_remaining_pool, 14, 0x05},
    {advance_build_remaining_pool, 15, 0x42},    {advance_build_remaining_pool, 27, 0xe0},
    {advance_build_remaining_pool, 28, 0xff},    {advance_build_remaining_pool, 29, 0x3f},
    {advance_build_remaining_pool, 30, 0x3f},    {advance_build_remaining_pool, 31, 0x40},
    {advance_build_remaining_target, 266, 0x80}, {advance_build_remaining_target, 268, 0x00},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_pool, 2, 0x2a},
    {advance_build_remaining_pool, 19, 0x41},    {advance_build_remaining_target, 266, 0x20},
    {advance_build_remaining_target, 268, 0x77}, {advance_build_remaining_target, 269, 0x01},
    {advance_build_remaining_pool, 2, 0x2a},     {advance_build_remaining_pool, 19, 0x41},
    {advance_build_remaining_target, 211, 0x10}, {advance_build_remaining_target, 266, 0x20},
    {advance_build_remaining_target, 268, 0x77}, {advance_build_remaining_target, 269, 0x01},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_pool, 2, 0x2a},
    {advance_build_remaining_pool, 19, 0x41},    {advance_build_remaining_target, 211, 0x10},
    {advance_build_remaining_target, 266, 0x20}, {advance_build_remaining_target, 268, 0x00},
    {advance_build_remaining_target, 305, 0x08}, {advance_build_remaining_pool, 0, 0x3e},
    {advance_build_remaining_pool, 1, 0xfb},     {advance_build_remaining_pool, 2, 0x5b},
    {advance_build_remaining_pool, 16, 0x5d},    {advance_build_remaining_pool, 17, 0xe1},
    {advance_build_remaining_pool, 18, 0x04},    {advance_build_remaining_target, 211, 0x10},
    {advance_build_remaining_target, 264, 0x49}, {advance_build_remaining_target, 265, 0x7d},
    {advance_build_remaining_target, 268, 0xaf}, {advance_build_remaining_target, 305, 0x08},
};

enum AdvanceBuildRemainingCalled : uint8_t {
    advance_build_remaining_calls_finish,
    advance_build_remaining_calls_damage
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AdvanceBuildRemainingCall {
    AdvanceBuildRemainingCalled called{};
    uint8_t argument_count{};
    AdvanceBuildRemainingRef arguments[5]{};
    AdvanceBuildRemainingRef result{};
};

inline constexpr AdvanceBuildRemainingCall advance_build_remaining_calls[] = {
    {advance_build_remaining_calls_finish,
     3,
     {{advance_build_remaining_builder, 0}, {advance_build_remaining_target, 0}, {-1, 0}},
     {-1, 71}},
    {advance_build_remaining_calls_finish,
     3,
     {{advance_build_remaining_builder, 0}, {advance_build_remaining_target, 0}, {-1, 0}},
     {-1, 71}},
    {advance_build_remaining_calls_damage,
     5,
     {{advance_build_remaining_target, 0},
      {advance_build_remaining_target, 0},
      {-1, 30000},
      {-1, 11},
      {-1, 0}},
     {-1, 11}},
    {advance_build_remaining_calls_damage,
     5,
     {{advance_build_remaining_target, 0},
      {advance_build_remaining_target, 0},
      {-1, 30000},
      {-1, 11},
      {-1, 0}},
     {-1, 11}},
    {advance_build_remaining_calls_finish,
     3,
     {{advance_build_remaining_builder, 0}, {advance_build_remaining_target, 0}, {-1, 0}},
     {-1, 71}},
};
// End of reference cases hrngmshzyh.

// clang-format off
// Reference cases, generated: set jpwsssjxmh, 28 cases. Do not edit by hand.
enum FinishConstructionBuffer : int8_t { finish_construction_worker, finish_construction_type, finish_construction_ids, finish_construction_unit, finish_construction_kind, finish_construction_seat };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FinishConstructionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FinishConstructionCase {
    const char* name{};
    FinishConstructionRef builder{};
    FinishConstructionRef target{};
    int32_t mode{};
    FinishConstructionRef worker_kind{};
    uint32_t worker_flags{};
    uint32_t type_count{};
    FinishConstructionRef type_ids{};
    uint32_t type_traits{};
    uint32_t type_cap{};
    uint16_t ids_a{};
    uint16_t ids_b{};
    uint16_t ids_c{};
    uint16_t unit_id{};
    uint32_t unit_carrier{};
    FinishConstructionRef unit_kind{};
    FinishConstructionRef unit_seat{};
    /// Bit pattern.
    uint32_t unit_remaining{};
    uint8_t unit_state{};
    uint32_t unit_flags{};
    uint32_t kind_traits{};
    uint32_t seat_active{};
    uint8_t seat_status{};
    /// Index into finish_construction_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into finish_construction_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FinishConstructionCase finish_construction_cases[] = {
    {"plain", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 0, 3, 0, 1},
    {"absent", {-1, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 3, 0, 1, 0},
    {"no target", {finish_construction_worker, 0}, {-1, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 3, 0, 1, 0},
    {"dead worker", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 0u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 3, 0, 1, 0},
    {"dead subject", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 0u, 0u, 1u, 1u, 3, 0, 1, 0},
    {"forced", {-1, 0}, {finish_construction_unit, 0}, 1, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 3, 3, 1, 0},
    {"forced dead", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 3, {finish_construction_type, 0}, 0u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 6, 3, 1, 0},
    {"wrong", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 0u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 9, 0, 1, 0},
    {"limited", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 33554432u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 9, 3, 1, 1},
    {"not in list", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 2u, {finish_construction_ids, 0}, 256u, 33554432u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 12, 0, 2, 0},
    {"no menu", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 0u, {finish_construction_ids, 0}, 256u, 33554432u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 12, 0, 2, 0},
    {"show", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 0u, 536870912u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 12, 3, 2, 1},
    {"restore", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 0u, 4096u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 15, 3, 3, 1},
    {"self", {finish_construction_unit, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 18, 3, 4, 1},
    {"activation", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 262144u, 1u, 1u, 21, 3, 5, 2},
    {"feature", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 16777216u, 1u, 1u, 24, 4, 7, 1},
    {"both", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 6u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 17039360u, 1u, 1u, 28, 4, 8, 3},
    {"attached", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 7u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 32, 3, 11, 2},
    {"attached immobile", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 2u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 50331648u, 0u, 1u, 1u, 35, 3, 13, 1},
    {"inactive", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 3u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 262144u, 0u, 1u, 38, 3, 14, 1},
    {"unassigned", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 3u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 0u, 41, 3, 15, 0},
    {"remote", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 2u, 44, 3, 15, 1},
    {"other seat", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 3u, 47, 3, 16, 0},
    {"forced attached", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 1, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 2u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 50, 3, 16, 1},
    {"all flags", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 4294967295u, 4294967295u, 1u, 1u, 53, 3, 17, 2},
    {"empty", {-1, 0}, {-1, 0}, 1, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 56, 0, 19, 0},
    {"self activate", {finish_construction_unit, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 3u, {finish_construction_ids, 0}, 256u, 0u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 262144u, 1u, 1u, 56, 3, 19, 2},
    {"limited restore", {finish_construction_worker, 0}, {finish_construction_unit, 0}, 0, {finish_construction_type, 0}, 16777216u, 0u, {finish_construction_ids, 0}, 256u, 33558528u, 1u, 3u, 17u, 17u, 0u, {finish_construction_kind, 0}, {finish_construction_seat, 0}, 0x3ec00000u, 5u, 16777216u, 0u, 1u, 1u, 59, 3, 21, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FinishConstructionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FinishConstructionChange finish_construction_changes[] = {
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 271, 0x09},
    {finish_construction_unit, 305, 0x18},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 271, 0x09},
    {finish_construction_unit, 305, 0x18},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 271, 0x09},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
    {finish_construction_unit, 266, 0x00},
    {finish_construction_unit, 267, 0x00},
    {finish_construction_unit, 305, 0x08},
};
enum FinishConstructionCalled : uint8_t { finish_construction_calls_reparent, finish_construction_calls_activity, finish_construction_calls_send };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FinishConstructionCall {
    FinishConstructionCalled called{};
    uint8_t argument_count{};
    FinishConstructionRef arguments[5]{};
    FinishConstructionRef result{};
};
inline constexpr FinishConstructionCall finish_construction_calls[] = {
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_unit, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_activity, 3, {{finish_construction_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_reparent, 5, {{finish_construction_unit, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {finish_construction_calls_activity, 3, {{finish_construction_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_reparent, 5, {{finish_construction_unit, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_activity, 3, {{finish_construction_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_reparent, 5, {{finish_construction_unit, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {finish_construction_calls_activity, 3, {{finish_construction_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_activity, 3, {{finish_construction_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_unit, 0}, {finish_construction_unit, 0}}, {-1, 0}},
    {finish_construction_calls_send, 2, {{finish_construction_worker, 0}, {finish_construction_unit, 0}}, {-1, 0}},
};
// End of reference cases jpwsssjxmh.
// clang-format on

struct Completion {
    KingdomsUnit worker{};
    KingdomsUnit unit{};
    KingdomsUnitDef type{};
    KingdomsUnitDef kind{};
    KingdomsPlayer seat{};
    int16_t ids[3]{};
    uint32_t call{};

    void check(FinishConstructionCalled name, std::initializer_list<FinishConstructionRef> args) {
        if (call >= std::size(finish_construction_calls)) {
            OA_CHECK(false);
            return;
        }
        const auto& expected = finish_construction_calls[call++];
        OA_CHECK(expected.called == name);
        OA_CHECK(expected.argument_count == args.size());
        size_t index = 0;
        for (auto arg : args) {
            OA_CHECK(arg.buffer == expected.arguments[index].buffer);
            OA_CHECK(arg.offset == expected.arguments[index].offset);
            ++index;
        }
    }

    FinishConstructionRef ref(const KingdomsUnit* value) const {
        if (value == &unit)
            return {finish_construction_unit, 0};
        if (value == &worker)
            return {finish_construction_worker, 0};
        OA_CHECK(value == nullptr);
        return {-1, 0};
    }
};

void check_completion() {
    for (const auto& row : finish_construction_cases) {
        Completion world{};
        world.call = row.first_call;
        world.worker.flags = row.worker_flags;
        world.type.build_list_a = row.type_count;
        world.type.trait_flags = row.type_traits;
        world.type.capability_flags = row.type_cap;
        world.ids[0] = static_cast<int16_t>(row.ids_a);
        world.ids[1] = static_cast<int16_t>(row.ids_b);
        world.ids[2] = static_cast<int16_t>(row.ids_c);
        world.kind.trait_flags = row.kind_traits;
        world.seat.occupied = row.seat_active;
        world.seat.status = row.seat_status;
        auto& unit = world.unit;
        unit.type_index = row.unit_id;
        unit.carrier = row.unit_carrier;
        unit.build_remaining = std::bit_cast<float>(row.unit_remaining);
        unit.credit_state = row.unit_state;
        unit.flags = row.unit_flags;
        auto expected = unit;
        const auto worker = world.worker;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& edit = finish_construction_changes[row.first_change + i];
            OA_CHECK(edit.buffer == finish_construction_unit);
            OA_CHECK(edit.offset < sizeof expected);
            if (edit.offset < sizeof expected)
                reinterpret_cast<unsigned char*>(&expected)[edit.offset] = edit.value;
        }
        orders::ConstructionEnv env{};
        auto& hooks = env.hooks;
        hooks.context = &world;
        hooks.definition_of = [](void* ctx, const KingdomsUnit& actor) -> const KingdomsUnitDef* {
            auto& data = *static_cast<Completion*>(ctx);
            return &actor == &data.unit ? &data.kind : &data.type;
        };
        hooks.seat_of = [](void* ctx, const KingdomsUnit& actor) {
            auto& data = *static_cast<Completion*>(ctx);
            OA_CHECK(&actor == &data.unit);
            return &data.seat;
        };
        hooks.build_ids = [](void* ctx, const KingdomsUnitDef& type) -> std::span<const int16_t> {
            auto& data = *static_cast<Completion*>(ctx);
            OA_CHECK(&type == &data.type);
            return data.ids;
        };
        hooks.carry_link = [](void* ctx,
                              KingdomsUnit& child,
                              KingdomsUnit* parent,
                              int32_t piece,
                              int32_t mode,
                              int32_t play) {
            auto& data = *static_cast<Completion*>(ctx);
            data.check(
                finish_construction_calls_reparent,
                {data.ref(&child),
                 data.ref(parent),
                 {-1, static_cast<uint32_t>(piece)},
                 {-1, mode},
                 {-1, play}}
            );
        };
        hooks.set_activity = [](void* ctx, KingdomsUnit& actor, uint32_t bits, uint32_t mode) {
            auto& data = *static_cast<Completion*>(ctx);
            data.check(
                finish_construction_calls_activity, {data.ref(&actor), {-1, bits}, {-1, mode}}
            );
        };
        hooks.send_complete = [](void* ctx, KingdomsUnit& actor, KingdomsUnit& subject) {
            auto& data = *static_cast<Completion*>(ctx);
            data.check(finish_construction_calls_send, {data.ref(&actor), data.ref(&subject)});
        };
        auto* builder = row.builder.buffer == finish_construction_worker ? &world.worker
                        : row.builder.buffer == finish_construction_unit ? &unit
                                                                         : nullptr;
        orders::sim_finish_construction(
            builder, row.target.buffer == finish_construction_unit ? &unit : nullptr, row.mode, env
        );
        OA_CHECK(world.call == row.first_call + row.call_count);
        OA_CHECK(std::memcmp(&worker, &world.worker, sizeof worker) == 0);
        OA_CHECK(std::memcmp(&expected, &unit, sizeof unit) == 0);
    }
}

void check_progress() {
    for (const auto& c : advance_build_remaining_cases) {
        KingdomsUnit builder{};
        KingdomsUnit target{};
        KingdomsUnitDef type{};
        KingdomsPlayerPool pool{};
        target.dirty_bits = c.target_dirty;
        target.build_remaining = std::bit_cast<float>(c.target_remaining);
        target.health = static_cast<int16_t>(c.target_health);
        target.flags = c.target_flags;
        type.max_damage = c.kind_maximum;
        type.build_cost = std::bit_cast<float>(c.kind_cost);
        type.build_rate = std::bit_cast<float>(c.kind_rate);
        pool.level = std::bit_cast<float>(c.pool_level);
        pool.ratio = std::bit_cast<float>(c.pool_ratio);
        pool.produced = std::bit_cast<float>(c.pool_produced);
        pool.requested = std::bit_cast<float>(c.pool_requested);
        pool.total = std::bit_cast<double>(c.pool_total);
        auto expected = target;
        auto expected_pool = pool;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& edit = advance_build_remaining_changes[c.first_change + i];
            if (edit.buffer == advance_build_remaining_target)
                reinterpret_cast<uint8_t*>(&expected)[edit.offset] = edit.value;
            else {
                OA_CHECK(edit.buffer == advance_build_remaining_pool);
                reinterpret_cast<uint8_t*>(&expected_pool)[edit.offset] = edit.value;
            }
        }

        struct Events {
            KingdomsUnit* builder{};
            KingdomsUnit* target{};
            uint32_t next{};
        } events{&builder, &target, c.first_call};

        orders::BuildTransitions hooks{&events};
        hooks.finish = [](void* owner, KingdomsUnit& worker, KingdomsUnit& object, int32_t flag) {
            auto& e = *static_cast<Events*>(owner);
            const auto& call = advance_build_remaining_calls[e.next++];
            OA_CHECK(call.called == advance_build_remaining_calls_finish);
            OA_CHECK(
                &worker == e.builder && &object == e.target && flag == call.arguments[2].offset
            );
        };
        hooks.damage = [](void* owner,
                          KingdomsUnit& actor,
                          KingdomsUnit& object,
                          int32_t hit,
                          int32_t kind,
                          int32_t flag) {
            auto& e = *static_cast<Events*>(owner);
            const auto& call = advance_build_remaining_calls[e.next++];
            OA_CHECK(call.called == advance_build_remaining_calls_damage);
            OA_CHECK(&actor == e.target && &object == e.target && hit == call.arguments[2].offset);
            OA_CHECK(kind == call.arguments[3].offset && flag == call.arguments[4].offset);
        };
        const auto result = orders::sim_advance_build_remaining(
            builder, target, std::bit_cast<float>(c.amount), type, pool, hooks
        );
        OA_CHECK(result == c.result);
        OA_CHECK(events.next == c.first_call + c.call_count);
        OA_CHECK(std::memcmp(&target, &expected, sizeof target) == 0);
        OA_CHECK(std::memcmp(&pool, &expected_pool, sizeof pool) == 0);
    }
}

// clang-format off
// Reference cases, generated: set zvqwwjtjkh, 24 cases. Do not edit by hand.
enum HealBuffer : int8_t { heal_actor, heal_target, heal_definition, heal_player, heal_pool };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HealRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HealCase {
    const char* name{};
    HealRef source{};
    HealRef destination{};
    /// Bit pattern.
    uint32_t amount{};
    uint32_t charge{};
    HealRef actor_seat{};
    HealRef target_def{};
    int16_t target_health{};
    uint8_t target_extra{};
    uint32_t definition_maximum{};
    /// Bit pattern.
    uint32_t definition_cost{};
    /// Bit pattern.
    uint32_t definition_rate{};
    HealRef player_resources{};
    /// Bit pattern.
    uint32_t pool_available{};
    /// Bit pattern.
    uint32_t pool_scale{};
    /// Bit pattern.
    uint32_t pool_requested{};
    int32_t result{};
    /// Index into heal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into heal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr HealCase heal_cases[] = {
    {"full", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 100, 240u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 0, 0, 0, 0, 0},
    {"above", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 0u, {heal_player, 0}, {heal_definition, 0}, 101, 0u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 0, 0, 0, 0, 0},
    {"negative", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, -1, 0u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 0, 0, 0, 0, 0},
    {"zero cap", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 0, 0u, 0u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 0, 0, 0, 0, 0},
    {"free", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 0u, {heal_player, 0}, {heal_definition, 0}, 20, 0u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 0, 1, 0, 1},
    {"free byte", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 256u, {heal_player, 0}, {heal_definition, 0}, 20, 76u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 1, 1, 1, 1},
    {"free carry", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 0u, {heal_player, 0}, {heal_definition, 0}, 20, 128u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 2, 1, 2, 1},
    {"free tiny", {heal_actor, 0}, {heal_target, 0}, 0x39800000u, 0u, {heal_player, 0}, {heal_definition, 0}, 20, 255u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 3, 0, 3, 1},
    {"free negative", {heal_actor, 0}, {heal_target, 0}, 0xbe800000u, 0u, {heal_player, 0}, {heal_definition, 0}, 20, 1u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 3, 1, 4, 1},
    {"free overflow", {heal_actor, 0}, {heal_target, 0}, 0x40000000u, 0u, {heal_player, 0}, {heal_definition, 0}, 20, 0u, 32768u, 0x42a00000u, 0x3f800000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 4, 0, 5, 1},
    {"paid", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 20, 0u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 4, 4, 6, 1},
    {"paid byte", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 128u, {heal_player, 0}, {heal_definition, 0}, 20, 192u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 8, 4, 7, 1},
    {"exact", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 20, 0u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x40a00000u, 0x3f000000u, 0x3fc00000u, 1, 12, 5, 8, 1},
    {"partial", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 20, 33u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x40000000u, 0x3f000000u, 0x3fc00000u, 1, 17, 4, 9, 1},
    {"empty", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 20, 184u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x00000000u, 0x3f000000u, 0x3fc00000u, 1, 21, 2, 10, 1},
    {"debt", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 20, 120u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0xc0800000u, 0x3f000000u, 0x3fc00000u, 1, 23, 2, 11, 1},
    {"zero cost", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 20, 255u, 100u, 0x00000000u, 0x3e000000u, {heal_pool, 0}, 0x00000000u, 0x3f000000u, 0x3fc00000u, 1, 25, 1, 12, 1},
    {"zero scale", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 20, 22u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x00000000u, 0x3fc00000u, 1, 26, 2, 13, 1},
    {"zero amount", {heal_actor, 0}, {heal_target, 0}, 0x00000000u, 1u, {heal_player, 0}, {heal_definition, 0}, 20, 27u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 28, 0, 14, 1},
    {"reverse", {heal_actor, 0}, {heal_target, 0}, 0xbe800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 20, 79u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 28, 4, 15, 1},
    {"overheal", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 1u, {heal_player, 0}, {heal_definition, 0}, 99, 252u, 100u, 0x42a00000u, 0x3e000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 32, 4, 16, 1},
    {"signed high", {heal_actor, 0}, {heal_target, 0}, 0x3f800000u, 0u, {heal_player, 0}, {heal_definition, 0}, 20, 0u, 32768u, 0x42a00000u, 0x3f800000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 36, 0, 17, 1},
    {"fraction", {heal_actor, 0}, {heal_target, 0}, 0x3fa66666u, 1u, {heal_player, 0}, {heal_definition, 0}, 20, 128u, 1157u, 0x443b8000u, 0x3c8ce704u, {heal_pool, 0}, 0x41973333u, 0x3eae147bu, 0x42f60000u, 1, 36, 8, 18, 1},
    {"cap boundary", {heal_actor, 0}, {heal_target, 0}, 0x37800000u, 0u, {heal_player, 0}, {heal_definition, 0}, 20, 5u, 2147483649u, 0x42a00000u, 0x3f000000u, {heal_pool, 0}, 0x42200000u, 0x3f000000u, 0x3fc00000u, 1, 44, 0, 19, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HealChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HealChange heal_changes[] = {
    {heal_target, 270, 0x80},
    {heal_target, 270, 0xcc},
    {heal_target, 270, 0x00},
    {heal_target, 270, 0xe1},
    {heal_target, 270, 0x40},
    {heal_pool, 2, 0x0c},
    {heal_pool, 18, 0x38},
    {heal_pool, 19, 0x41},
    {heal_target, 270, 0x00},
    {heal_pool, 2, 0x0c},
    {heal_pool, 18, 0x38},
    {heal_pool, 19, 0x41},
    {heal_target, 270, 0x40},
    {heal_pool, 2, 0x00},
    {heal_pool, 3, 0x00},
    {heal_pool, 18, 0x38},
    {heal_pool, 19, 0x41},
    {heal_target, 270, 0xa1},
    {heal_pool, 3, 0x00},
    {heal_pool, 18, 0x38},
    {heal_pool, 19, 0x41},
    {heal_pool, 18, 0x38},
    {heal_pool, 19, 0x41},
    {heal_pool, 18, 0x38},
    {heal_pool, 19, 0x41},
    {heal_target, 270, 0x3f},
    {heal_pool, 18, 0x38},
    {heal_pool, 19, 0x41},
    {heal_target, 270, 0xbf},
    {heal_pool, 2, 0x25},
    {heal_pool, 18, 0x80},
    {heal_pool, 19, 0xbf},
    {heal_target, 270, 0x3c},
    {heal_pool, 2, 0x0c},
    {heal_pool, 18, 0x38},
    {heal_pool, 19, 0x41},
    {heal_target, 270, 0x4b},
    {heal_pool, 0, 0xd3},
    {heal_pool, 1, 0x2b},
    {heal_pool, 2, 0x53},
    {heal_pool, 16, 0x1f},
    {heal_pool, 17, 0xc5},
    {heal_pool, 18, 0x0b},
    {heal_pool, 19, 0x43},
};
enum HealCalled : uint8_t { heal_calls_hit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HealCall {
    HealCalled called{};
    uint8_t argument_count{};
    HealRef arguments[5]{};
    HealRef result{};
};
inline constexpr HealCall heal_calls[] = {
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 12}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 12}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 13}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 0}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 4294967292}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 0}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 6}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 7}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 6}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 2}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 0}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 0}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 7}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 0}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 0}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 4294967294}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 7}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 4294934528}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 9}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {heal_calls_hit, 5, {{heal_actor, 0}, {heal_target, 0}, {-1, 16384}, {-1, 12}, {-1, 0}}, {-1, 0}},
};
// End of reference cases zvqwwjtjkh.
// clang-format on

void check_healing() {
    for (const auto& c : heal_cases) {
        KingdomsUnit builder{};
        KingdomsUnit target{};
        KingdomsUnitDef type{};
        KingdomsPlayerPool pool{};
        target.health = c.target_health;
        target.health_extra = c.target_extra;
        type.max_damage = c.definition_maximum;
        type.build_cost = std::bit_cast<float>(c.definition_cost);
        type.build_rate = std::bit_cast<float>(c.definition_rate);
        pool.level = std::bit_cast<float>(c.pool_available);
        pool.ratio = std::bit_cast<float>(c.pool_scale);
        pool.requested = std::bit_cast<float>(c.pool_requested);
        const auto original = builder;
        auto expected = target;
        auto expected_pool = pool;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& edit = heal_changes[c.first_change + i];
            if (edit.buffer == heal_target)
                reinterpret_cast<uint8_t*>(&expected)[edit.offset] = edit.value;
            else {
                OA_CHECK(edit.buffer == heal_pool);
                reinterpret_cast<uint8_t*>(&expected_pool)[edit.offset] = edit.value;
            }
        }

        struct Trace {
            const HealCase& sample;
            KingdomsUnit& builder;
            KingdomsUnit& target;
            uint32_t calls{};
        } trace{c, builder, target};

        orders::BuildTransitions hooks{&trace};
        hooks.damage = [](void* context,
                          KingdomsUnit& actor,
                          KingdomsUnit& unit,
                          int32_t amount,
                          int32_t kind,
                          int32_t direction) {
            auto& event = *static_cast<Trace*>(context);
            OA_CHECK(event.calls < event.sample.call_count);
            if (event.calls >= event.sample.call_count)
                return;
            const auto& call = heal_calls[event.sample.first_call + event.calls++];
            OA_CHECK(call.called == heal_calls_hit && call.argument_count == 5);
            OA_CHECK(&actor == &event.builder && call.arguments[0].buffer == heal_actor);
            OA_CHECK(&unit == &event.target && call.arguments[1].buffer == heal_target);
            OA_CHECK(unit.health_extra == event.sample.target_extra);
            OA_CHECK(static_cast<uint32_t>(amount) == call.arguments[2].offset);
            OA_CHECK(kind == call.arguments[3].offset && direction == call.arguments[4].offset);
        };
        const auto paid = static_cast<uint8_t>(c.charge);
        const auto result = orders::sim_apply_scaled_repair(
            builder,
            target,
            std::bit_cast<float>(c.amount),
            paid,
            type,
            paid ? &pool : nullptr,
            hooks
        );
        OA_CHECK(result == c.result);
        OA_CHECK(trace.calls == c.call_count);
        OA_CHECK(std::memcmp(&builder, &original, sizeof builder) == 0);
        OA_CHECK(std::memcmp(&target, &expected, sizeof target) == 0);
        OA_CHECK(std::memcmp(&pool, &expected_pool, sizeof pool) == 0);
    }
}

} // namespace

int main() {
    check_healing();
    check_completion();
    check_progress();
    check_layout();
    check_script_mark();
    for (const auto& c : factory_cases)
        check_factory(c);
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

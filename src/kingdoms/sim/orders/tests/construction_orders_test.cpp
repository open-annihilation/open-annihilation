// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build, mobile build, feature construction, and repair orders.

#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstdint>
#include <string>
#include <string_view>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <limits>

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
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/construction_orders_test.txt"};

enum BuildBuffer : int8_t { build_unit, build_order, build_target, build_defs, build_game, build_player, build_pool, build_motion, build_side, build_features, build_plot, build_anims, build_choice, build_made };

struct BuildCase {
    const char* name{};
    oa::test::Ref builder{};
    oa::test::Ref current{};
    uint32_t flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_quiet{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    oa::test::Ref order_target{};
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
    oa::test::Ref game_anims{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t motion_mode{};
    uint16_t plot_feature{};
    uint16_t plot_slot{};
    uint16_t plot_marks{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BuildCalled : uint8_t { build_calls_activity, build_calls_chat, build_calls_script, build_calls_store, build_calls_sleep, build_calls_emit, build_calls_roll, build_calls_bound, build_calls_weapon, build_calls_heading, build_calls_start, build_calls_build, build_calls_foot, build_calls_snap, build_calls_place, build_calls_rebind, build_calls_index, build_calls_queue };

inline const auto& build_cases = reference_file.cases<BuildCase, 17>("build");
inline const auto& build_changes = reference_file.changes<32>("build");
inline const auto& build_calls = reference_file.calls<BuildCalled, 11, 66>("build");

enum MobileBuffer : int8_t { mobile_unit, mobile_order, mobile_target, mobile_defs, mobile_game, mobile_player, mobile_pool, mobile_motion, mobile_side, mobile_features, mobile_plot, mobile_anims, mobile_choice, mobile_made };

struct MobileCase {
    const char* name{};
    oa::test::Ref builder{};
    oa::test::Ref current{};
    uint32_t flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_quiet{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    oa::test::Ref order_target{};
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
    oa::test::Ref game_anims{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t motion_mode{};
    uint16_t plot_feature{};
    uint16_t plot_slot{};
    uint16_t plot_marks{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into mobile_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mobile_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MobileCalled : uint8_t { mobile_calls_activity, mobile_calls_chat, mobile_calls_script, mobile_calls_store, mobile_calls_sleep, mobile_calls_emit, mobile_calls_roll, mobile_calls_bound, mobile_calls_weapon, mobile_calls_heading, mobile_calls_start, mobile_calls_build, mobile_calls_mobile, mobile_calls_rebind, mobile_calls_index, mobile_calls_retarget, mobile_calls_queue, mobile_calls_alloc, mobile_calls_attach };

inline const auto& mobile_cases = reference_file.cases<MobileCase, 11>("mobile");
inline const auto& mobile_changes = reference_file.changes<10>("mobile");
inline const auto& mobile_calls = reference_file.calls<MobileCalled, 11, 36>("mobile");

enum FeatureBuffer : int8_t { feature_unit, feature_order, feature_target, feature_defs, feature_game, feature_player, feature_pool, feature_motion, feature_side, feature_features, feature_plot, feature_anims, feature_choice, feature_made };

struct FeatureCase {
    const char* name{};
    oa::test::Ref builder{};
    oa::test::Ref current{};
    uint32_t flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_quiet{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    oa::test::Ref order_target{};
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
    oa::test::Ref game_anims{};
    int32_t game_n{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t motion_mode{};
    uint16_t plot_feature{};
    uint16_t plot_slot{};
    uint16_t plot_marks{};
    oa::test::Ref match{};
    oa::test::Ref copy_name{};
    int32_t result{};
    /// Index into feature_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FeatureCalled : uint8_t { feature_calls_activity, feature_calls_chat, feature_calls_script, feature_calls_store, feature_calls_sleep, feature_calls_emit, feature_calls_roll, feature_calls_weapon, feature_calls_heading, feature_calls_start, feature_calls_place, feature_calls_rebind, feature_calls_locate, feature_calls_plot, feature_calls_raise_kind, feature_calls_animate, feature_calls_ground, feature_calls_count, feature_calls_allow, feature_calls_anchor, feature_calls_feature_id, feature_calls_mark_cell, feature_calls_mission, feature_calls_finish, feature_calls_bind, feature_calls_choose, feature_calls_alloc, feature_calls_fill, feature_calls_attach, feature_calls_copy, feature_calls_def_id };

inline const auto& feature_cases = reference_file.cases<FeatureCase, 19>("feature");
inline const auto& feature_changes = reference_file.changes<38>("feature");
inline const auto& feature_calls = reference_file.calls<FeatureCalled, 13, 114>("feature");

enum RepairBuffer : int8_t { repair_unit, repair_order, repair_target, repair_defs, repair_game, repair_player, repair_pool, repair_motion, repair_side, repair_features, repair_plot, repair_anims, repair_choice, repair_made };

struct RepairCase {
    const char* name{};
    oa::test::Ref builder{};
    oa::test::Ref current{};
    uint32_t flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_quiet{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    oa::test::Ref order_target{};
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
    oa::test::Ref game_anims{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t motion_mode{};
    uint16_t plot_feature{};
    uint16_t plot_slot{};
    uint16_t plot_marks{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into repair_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into repair_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RepairCalled : uint8_t { repair_calls_activity, repair_calls_chat, repair_calls_script, repair_calls_store, repair_calls_sleep, repair_calls_emit, repair_calls_roll, repair_calls_bound, repair_calls_weapon, repair_calls_heading, repair_calls_start, repair_calls_repair, repair_calls_repair_step, repair_calls_clear };

inline const auto& repair_cases = reference_file.cases<RepairCase, 22>("repair");
inline const auto& repair_changes = reference_file.changes<25>("repair");
inline const auto& repair_calls = reference_file.calls<RepairCalled, 4, 41>("repair");

enum FlyingFeatureBuffer : int8_t { flying_feature_unit, flying_feature_order, flying_feature_target, flying_feature_defs, flying_feature_game, flying_feature_player, flying_feature_pool, flying_feature_motion, flying_feature_side, flying_feature_features, flying_feature_plot, flying_feature_anims, flying_feature_choice, flying_feature_made };

struct FlyingFeatureCase {
    const char* name{};
    oa::test::Ref builder{};
    oa::test::Ref current{};
    uint32_t flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_quiet{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    oa::test::Ref order_target{};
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
    oa::test::Ref game_anims{};
    int32_t game_n{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t motion_mode{};
    uint16_t plot_feature{};
    uint16_t plot_slot{};
    uint16_t plot_marks{};
    oa::test::Ref match{};
    oa::test::Ref copy_name{};
    int32_t result{};
    /// Index into flying_feature_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flying_feature_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlyingFeatureCalled : uint8_t { flying_feature_calls_activity, flying_feature_calls_chat, flying_feature_calls_script, flying_feature_calls_sleep, flying_feature_calls_emit, flying_feature_calls_roll, flying_feature_calls_weapon, flying_feature_calls_start, flying_feature_calls_place, flying_feature_calls_rebind, flying_feature_calls_locate, flying_feature_calls_plot, flying_feature_calls_raise_kind, flying_feature_calls_animate, flying_feature_calls_ground, flying_feature_calls_count, flying_feature_calls_allow, flying_feature_calls_anchor, flying_feature_calls_feature_id, flying_feature_calls_mark_cell, flying_feature_calls_mission, flying_feature_calls_finish, flying_feature_calls_bind, flying_feature_calls_choose, flying_feature_calls_alloc, flying_feature_calls_fill, flying_feature_calls_attach, flying_feature_calls_copy, flying_feature_calls_def_id, flying_feature_calls_begin_flight, flying_feature_calls_attach_goal };

inline const auto& flying_feature_cases = reference_file.cases<FlyingFeatureCase, 29>("flying_feature");
inline const auto& flying_feature_changes = reference_file.changes<101>("flying_feature");
inline const auto& flying_feature_calls = reference_file.calls<FlyingFeatureCalled, 13, 157>("flying_feature");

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

enum ScriptMarkBuffer : int8_t { script_mark_unit, script_mark_order };

struct ScriptMarkCase {
    oa::test::Ref builder{};
    oa::test::Ref current{};
    uint32_t mask{};
    uint8_t unit_bits{};
    uint32_t order_pieces{};
    int32_t result{};
    /// Index into script_mark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& script_mark_cases = reference_file.cases<ScriptMarkCase, 5>("script_mark");
inline const auto& script_mark_changes = reference_file.changes<8>("script_mark");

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

struct FactoryCase {
    const char* name{};
    oa::test::Ref worker{};
    oa::test::Ref job{};
    uint32_t events{};
    oa::test::Ref unit_def{};
    oa::test::Ref unit_seat{};
    uint32_t unit_script{};
    uint8_t unit_owner{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    oa::test::Ref order_target{};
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
    oa::test::Ref seat_pool{};
    uint8_t game_live{};
    oa::test::Ref game_defs{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    oa::test::Ref match{};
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

using FactoryCall = oa::test::Call<FactoryCalled, 11>;

inline const auto& factory_cases = reference_file.cases<FactoryCase, 40>("factory");
inline const auto& factory_changes = reference_file.changes<165>("factory");
inline const auto& factory_calls = reference_file.calls<FactoryCalled, 11, 177>("factory");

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
    oa::test::expect_not_implemented("set activity", call_unset_activity);
    world.reset();
    bind(world);
    oa::test::expect_not_implemented("random state", call_unset_random);
    oa::test::expect_not_implemented("motion", [] {
        active->unit.motion = 0;
        active->order.state = 1;
        active->order.target = 1;
        (void)orders::sim_order_mobile_build(active->unit, active->order, 0, active->env);
    });
    oa::test::expect_not_implemented("match", [] {
        active->env.game = nullptr;
        (void)orders::sim_order_from_feature(active->unit, active->order, 0, active->env);
    });
    oa::test::expect_not_implemented("feature definitions", [] {
        active->env.feature_defs = nullptr;
        (void)orders::sim_order_from_feature(active->unit, active->order, 0, active->env);
    });
    oa::test::expect_not_implemented("feature animations", [] {
        active->order.state = 4;
        active->order.extra = 65537;
        active->plots[0].feature = 1;
        active->plots[0].marks = 2048;
        active->plots[0].back_z = 1;
        active->env.feature_anims = nullptr;
        (void)orders::sim_order_from_feature(active->unit, active->order, 0, active->env);
    });
}

enum AdvanceBuildRemainingBuffer : int8_t {
    advance_build_remaining_builder,
    advance_build_remaining_seat,
    advance_build_remaining_pool,
    advance_build_remaining_target,
    advance_build_remaining_kind
};

struct AdvanceBuildRemainingCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref object{};
    /// Bit pattern.
    uint32_t amount{};
    oa::test::Ref builder_seat{};
    oa::test::Ref seat_pool{};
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
    oa::test::Ref target_definition{};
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

enum AdvanceBuildRemainingCalled : uint8_t {
    advance_build_remaining_calls_finish,
    advance_build_remaining_calls_damage
};

inline const auto& advance_build_remaining_cases =
    reference_file.cases<AdvanceBuildRemainingCase, 28>("advance_build_remaining");
inline const auto& advance_build_remaining_changes =
    reference_file.changes<176>("advance_build_remaining");
inline const auto& advance_build_remaining_calls =
    reference_file.calls<AdvanceBuildRemainingCalled, 5, 5>("advance_build_remaining");

// clang-format off
enum FinishConstructionBuffer : int8_t { finish_construction_worker, finish_construction_type, finish_construction_ids, finish_construction_unit, finish_construction_kind, finish_construction_seat };

struct FinishConstructionCase {
    const char* name{};
    oa::test::Ref builder{};
    oa::test::Ref target{};
    int32_t mode{};
    oa::test::Ref worker_kind{};
    uint32_t worker_flags{};
    uint32_t type_count{};
    oa::test::Ref type_ids{};
    uint32_t type_traits{};
    uint32_t type_cap{};
    uint16_t ids_a{};
    uint16_t ids_b{};
    uint16_t ids_c{};
    uint16_t unit_id{};
    uint32_t unit_carrier{};
    oa::test::Ref unit_kind{};
    oa::test::Ref unit_seat{};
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

enum FinishConstructionCalled : uint8_t { finish_construction_calls_reparent, finish_construction_calls_activity, finish_construction_calls_send };

inline const auto& finish_construction_cases = reference_file.cases<FinishConstructionCase, 28>("finish_construction");
inline const auto& finish_construction_changes = reference_file.changes<62>("finish_construction");
inline const auto& finish_construction_calls = reference_file.calls<FinishConstructionCalled, 5, 22>("finish_construction");

// clang-format on

struct Completion {
    KingdomsUnit worker{};
    KingdomsUnit unit{};
    KingdomsUnitDef type{};
    KingdomsUnitDef kind{};
    KingdomsPlayer seat{};
    int16_t ids[3]{};
    uint32_t call{};

    void check(FinishConstructionCalled name, std::initializer_list<oa::test::Ref> args) {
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

    oa::test::Ref ref(const KingdomsUnit* value) const {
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
enum HealBuffer : int8_t { heal_actor, heal_target, heal_definition, heal_player, heal_pool };

struct HealCase {
    const char* name{};
    oa::test::Ref source{};
    oa::test::Ref destination{};
    /// Bit pattern.
    uint32_t amount{};
    uint32_t charge{};
    oa::test::Ref actor_seat{};
    oa::test::Ref target_def{};
    int16_t target_health{};
    uint8_t target_extra{};
    uint32_t definition_maximum{};
    /// Bit pattern.
    uint32_t definition_cost{};
    /// Bit pattern.
    uint32_t definition_rate{};
    oa::test::Ref player_resources{};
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

enum HealCalled : uint8_t { heal_calls_hit };

inline const auto& heal_cases = reference_file.cases<HealCase, 24>("heal");
inline const auto& heal_changes = reference_file.changes<44>("heal");
inline const auto& heal_calls = reference_file.calls<HealCalled, 5, 20>("heal");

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

/// What the hacks let one step heal, in 1/65536 of a hit point carried from no fraction.
void check_healing_rules() {
    using oa::data::match_rules::RepairRateMode;
    oa::data::match_rules::RepairRules rules{};
    const auto healed = [&](float work, uint8_t paid) {
        KingdomsUnit builder{};
        KingdomsUnit target{};
        KingdomsUnitDef type{};
        KingdomsPlayerPool pool{};
        target.health = 1;
        type.max_damage = 100;
        type.build_rate = 1.0f;
        pool.level = 1000.0f;
        pool.ratio = 1.0f;
        int32_t whole = 0;
        orders::BuildTransitions hits{&whole};
        hits.damage = [](
                          void* sum, KingdomsUnit&, KingdomsUnit&, int32_t points, int32_t, int32_t
                      ) { *static_cast<int32_t*>(sum) = points; };
        (void)orders::sim_apply_scaled_repair(
            builder, target, work, paid, type, &pool, hits, rules
        );
        return whole * 256 + target.health_extra;
    };
    constexpr int32_t half = 128;
    constexpr int32_t one = 256;
    constexpr float slow = 0.005f;
    constexpr float fast = 0.0625f;
    OA_CHECK(healed(slow, 1) == half - 1 && healed(fast, 1) == 6 * one + 64);

    rules.rate = {true, RepairRateMode::clamp_min_1};
    OA_CHECK(healed(slow, 1) == one && healed(fast, 1) == 6 * one + 64 && healed(0.0f, 1) == 0);
    rules.rate.mode = RepairRateMode::clamp_max_1;
    OA_CHECK(healed(slow, 1) == half - 1 && healed(fast, 1) == one);

    // Only work somebody pays for goes faster.
    rules.speed = {true, 3};
    OA_CHECK(healed(fast, 1) == 3 * one && healed(fast, 0) == one);

    KingdomsUnit unit{};
    unit.health_extra = half;
    int32_t whole = 0;
    orders::BuildTransitions hits{&whole};
    hits.damage =
        [](void* sum, KingdomsUnit& from, KingdomsUnit& to, int32_t points, int32_t, int32_t) {
            OA_CHECK(&from == &to);
            *static_cast<int32_t*>(sum) = points;
        };
    orders::sim_restore_health(unit, 0x18000, hits);
    OA_CHECK(whole == 2 && unit.health_extra == 0);
}

} // namespace

/// Factory Repeat: with a control off, a factory's order opens the building, and its last step
/// takes one from the count. Pause holds the order at each step that starts or works on a unit,
/// which changes nothing. Repeat queues the unit once more before the count falls.
void check_factory_controls() {
    using namespace oa::kingdoms::sim::orders;
    namespace controls = oa::sim::factory_controls;
    constexpr uint16_t slot = 1;
    constexpr uint8_t opens = 0, places = 2, works = 3, finishes = 4;
    constexpr int32_t next = 1, waits = 2, again = 0;

    struct Seen {
        KingdomsUnit target{};
        int activities{};
        int sleeps{};
        int added{};
    };

    struct Step {
        int32_t result;
        int32_t left;
        int activities;
        int added;
    };

    const auto step = [&](uint8_t state, bool repeat, bool pause, bool keep = true) {
        static KingdomsGame game{};
        Seen seen{};
        seen.target.flags = OA_KINGDOMS_UNIT_ALIVE;
        seen.target.build_remaining = 0.5F;
        KingdomsUnit factory{};
        factory.slot_index = slot;
        factory.flags = OA_KINGDOMS_UNIT_STRUCTURE;
        KingdomsOrder order{};
        order.state = state;
        order.extra = 2;
        order.count = 7;
        order.target = state >= works ? 1 : 0;
        oa::sim::rule_state::RuleState tables;
        controls::FactoryControls flags;
        OA_CHECK(flags.start(slot + 1, tables));
        flags.set_repeating(slot, repeat);
        flags.set_paused(slot, pause);
        ConstructionEnv env{};
        env.game = &game;
        env.factories = keep ? &flags : nullptr;
        auto& hooks = env.hooks;
        hooks.context = &seen;
        hooks.unit_at = [](void* p, uint32_t) { return &static_cast<Seen*>(p)->target; };
        hooks.set_activity = [](void* p, KingdomsUnit&, uint32_t, uint32_t) {
            ++static_cast<Seen*>(p)->activities;
        };
        hooks.sleep_order = [](void* p, KingdomsOrder&, int32_t) {
            ++static_cast<Seen*>(p)->sleeps;
        };
        hooks.rebind = [](void*, KingdomsOrder& piece, KingdomsUnit* unit) {
            piece.target = unit ? 1 : 0;
        };
        FactoryHooks building{};
        building.context = &seen;
        building.complete = [](void*, KingdomsUnit&, KingdomsUnit*, int32_t) {};
        building.queue_again = [](void* p, KingdomsUnit&, uint8_t, uint32_t type) {
            OA_CHECK(type == 7);
            ++static_cast<Seen*>(p)->added;
        };
        OrderQueueEnv queue{};
        const auto result = audio_chatter_for_construction(factory, order, 0, env, queue, building);
        OA_CHECK(seen.sleeps == (result == waits ? 1 : 0));
        OA_CHECK(order.state == state && seen.target.build_remaining == 0.5F);
        return Step{result, order.extra, seen.activities, seen.added};
    };
    const auto open = step(opens, false, false);
    OA_CHECK(open.result == next && open.left == 2 && open.activities == 1);
    const auto without = step(opens, false, true, false);
    OA_CHECK(without.result == next && without.activities == 1);
    for (const auto state : {opens, places, works}) {
        const auto held = step(state, true, true);
        OA_CHECK(held.result == waits && held.left == 2 && held.activities == 0);
    }
    const auto once = step(finishes, false, false);
    OA_CHECK(once.result == again && once.left == 1 && once.added == 0);
    const auto repeated = step(finishes, true, false);
    OA_CHECK(repeated.result == again && repeated.left == 1 && repeated.added == 1);
}

int main() {
    check_factory_controls();
    check_healing();
    check_healing_rules();
    check_completion();
    check_progress();
    check_script_mark();
    for (const auto& c : factory_cases)
        check_factory(c);
    static World world;
    bind(world);
    check_ends(world);
    if (oa::test::failed_checks() != 0)
        return oa::test::check_exit_status();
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

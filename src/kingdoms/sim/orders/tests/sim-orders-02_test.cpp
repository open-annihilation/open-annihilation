// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Suppress, chase, and follow. Each check states the order's result.

#include "oa/kingdoms/sim/orders/chase_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

using oa::base::game_math::cosine_scaled;
using oa::base::game_math::direction;
using oa::base::game_math::sine_scaled;
using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::orders::ChaseEnv;
using oa::kingdoms::sim::orders::KingdomsOrder;
using oa::kingdoms::sim::orders::FormationDraft;
using oa::kingdoms::sim::map::CellPoint;
using oa::kingdoms::sim::orders::chase_orders_not_implemented;
using oa::kingdoms::sim::orders::sim_order_attack_chase;
using oa::kingdoms::sim::orders::sim_order_follow_ground;
using oa::kingdoms::sim::orders::sim_order_suppress;

namespace {

constexpr uint32_t k_alive = OA_KINGDOMS_UNIT_ALIVE;
constexpr uint32_t k_armed = OA_KINGDOMS_UNIT_ARMED;
constexpr uint32_t k_select = OA_KINGDOMS_UNIT_WEAPON_SELECT;
constexpr uint32_t k_move = OA_KINGDOMS_UNIT_MOVE_ORDER;
constexpr uint32_t k_has_weapons = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
constexpr uint32_t k_can_fly = OA_KINGDOMS_TRAIT_CAN_FLY;
constexpr uint32_t k_to_air = OA_KINGDOMS_WEAPON_TO_AIR;
constexpr uint32_t k_no_air = OA_KINGDOMS_WEAPON_NO_AIR;
constexpr uint32_t k_blocking = OA_KINGDOMS_FEATURE_BLOCKING;
constexpr uint32_t k_decays = OA_KINGDOMS_FEATURE_DECAYS;

struct World {
    KingdomsGame game{};
    KingdomsUnit attacker{};
    KingdomsUnit pool[3]{};
    KingdomsUnit neighbour{};
    KingdomsUnitDef defs[3]{};
    KingdomsWeapon weapons[2]{};
    KingdomsFeature features[4]{};
    KingdomsOrder order{};
    KingdomsOrder formation{};
    KingdomsOrder parents[1]{};
    MapPlot plots[64]{};
    ChaseEnv env{};
    uint32_t rng = 1;
    uint8_t behavior_default = 0;
    uint8_t answers[8]{};
    int answer_n = 0;
    int answer_i = 0;
    uint32_t methods[8]{};
    int method_n = 0;
    const char* scripts[4]{};
    int script_n = 0;
    uint8_t script_byte = 1;
    uint8_t applied = 0;
    int applied_n = 0;
    FormationDraft draft{};
    int queued = 0;
    int destroyed = 0;
    int slept = 0;
    int32_t sleep_ticks = -1;
    int left = 0;
    int replaced = 0;
    int32_t replace_value = -1;
    int circles = 0;
    CellPoint circle_at{};
    int32_t circle_radius = -1;
    int rings = 0;
    CellPoint ring_at{};
    int32_t ring_outer = -1;
    int32_t ring_inner = -1;
    int rects = 0;
    uint32_t rect_cell = 0;
    uint32_t rect_foot = 0;
    int span_n = 0;
    int32_t span_mode = -1;
    int32_t span_limit = -1;
    int32_t span_result = 0;
    int damage_n = 0;
    int32_t damage_result = 1;
    int32_t hit = 0;
    int32_t blocked = 0;
    int32_t range = 10;
    int32_t minimum = 0;
    int range_n = 0;
    int assigned = 0;
    int cleared = 0;
    int32_t clear_which = -1;
    int busy_n = 0;
    int32_t busy_which = -1;
    int aims = 0;
    int32_t aim_slot[4]{};
    int accepts_i = 0;
    int32_t accept_seq[128]{};
    int accept_n = 0;
    KingdomsUnit* nearby = nullptr;
    int nearby_n = 0;
    KingdomsUnit* aimed = nullptr;
    int rebound = 0;
    KingdomsUnit* rebound_at = nullptr;
    int32_t feature_word = 3;
    uint32_t feature_cell = 0x00020001;
    uint32_t feature_foot = 0x00030004;
    bool feature_writes = true;
    bool motion_open = false;
    int selected_n = 0;
    uint8_t selected = 0;

    struct Seen {
        const char* name{};
        int32_t a{};
        int32_t b{};
    };

    Seen seen[12]{};
    int seen_n = 0;
    int32_t allocated = -1;
    int released = 0;
};

World& world() {
    static World held;
    return held;
}

World* active = nullptr;

uint32_t step_bounded(uint32_t& state, uint32_t bound) {
    if (static_cast<int32_t>(bound) < 2)
        return 0;
    state = state * 16807u - (state / 127773u) * 0x7fffffffu;
    if (static_cast<int32_t>(state) < 1)
        state += 0x7fffffffu;
    return state % bound;
}

uint32_t find_seed(const int32_t* bounds, const uint32_t* wants, int count) {
    for (uint32_t seed = 1; seed < 20000000u; ++seed) {
        uint32_t state = seed;
        bool ok = true;
        for (int i = 0; i < count; ++i) {
            if (step_bounded(state, static_cast<uint32_t>(bounds[i])) != wants[i]) {
                ok = false;
                break;
            }
        }
        if (ok)
            return seed;
    }
    return 0;
}

void saw(const char* name, int32_t a = 0, int32_t b = 0) {
    if (active->seen_n < 12)
        active->seen[active->seen_n++] = World::Seen{name, a, b};
}

void script_id(void*, uint8_t* slot, const char* name) {
    saw("script_id", 0, 0);
    if (active->script_n < 4)
        active->scripts[active->script_n++] = name;
    *slot = active->script_byte;
}

void apply_script(void*, KingdomsOrder& order, uint8_t script) {
    active->applied = script;
    active->applied_n += 1;
    order.kind = script;
}

KingdomsOrder* allocate_order(void*, uint32_t bytes) {
    active->allocated = static_cast<int32_t>(bytes);
    saw("allocate", static_cast<int32_t>(bytes), 0);
    return &active->formation;
}

void release_order(void*, KingdomsOrder*) {
    active->released += 1;
    saw("release", 0, 0);
}

KingdomsOrder* make_order(void*, KingdomsOrder& slot, const FormationDraft& draft) {
    active->draft = draft;
    saw("make_order", draft.script, draft.counter);
    slot = {};
    slot.kind = draft.script;
    return &slot;
}

void queue_order(void*, KingdomsUnit&, KingdomsOrder&) {
    active->queued += 1;
    saw("queue", 0, 0);
}

void destroy_order(void*, KingdomsOrder&) {
    active->destroyed += 1;
    saw("destroy", 0, 0);
}

void sleep_order(void*, KingdomsOrder&, int32_t ticks) {
    active->slept += 1;
    active->sleep_ticks = ticks;
    saw("sleep", ticks, 0);
}

void replace_bound(void*, KingdomsOrder&, int32_t value) {
    active->replaced += 1;
    active->replace_value = value;
    saw("replace", value, 0);
}

void circle_goal(void*, KingdomsOrder&, const CellPoint& point, int32_t radius) {
    active->circles += 1;
    active->circle_at = point;
    active->circle_radius = radius;
}

void ring_goal(void*, KingdomsOrder&, const CellPoint& point, int32_t outer, int32_t inner) {
    active->rings += 1;
    active->ring_at = point;
    active->ring_outer = outer;
    active->ring_inner = inner;
}

void rect_goal(void*, KingdomsOrder&, uint32_t cell, uint32_t footprint) {
    active->rects += 1;
    active->rect_cell = cell;
    active->rect_foot = footprint;
}

uint8_t selected_weapon(void*, KingdomsUnit&) {
    active->selected_n += 1;
    return active->selected;
}

uint8_t behavior_query(void*, const KingdomsWeapon&, uint32_t method) {
    saw("behavior", static_cast<int32_t>(method), 0);
    if (active->method_n < 8)
        active->methods[active->method_n++] = method;
    if (active->answer_i < active->answer_n)
        return active->answers[active->answer_i++];
    return active->behavior_default;
}

int32_t damage_accepts(void*, const KingdomsWeapon&, KingdomsUnit&) {
    active->damage_n += 1;
    saw("damage", 0, 0);
    return active->damage_result;
}

int32_t within_span(void*, KingdomsUnit&, int32_t mode, int32_t limit) {
    active->span_n += 1;
    active->span_mode = mode;
    active->span_limit = limit;
    saw("span", mode, limit);
    return active->span_result;
}

void leave_squad(void*, KingdomsUnit&) {
    active->left += 1;
}

int32_t weapon_range(void*, KingdomsUnit&, int32_t slot) {
    active->range_n += 1;
    saw("range", slot, 0);
    return active->range;
}

int32_t weapon_min_range(void*, KingdomsUnit&, int32_t slot) {
    saw("minrange", slot, 0);
    return active->minimum;
}

int32_t can_hit(void*, KingdomsUnit&, KingdomsUnit&, int32_t slot) {
    saw("can_hit", slot, 0);
    return active->hit;
}

int32_t inside_min_range(void*, KingdomsUnit&, KingdomsUnit&, int32_t) {
    return active->blocked;
}

int32_t accepts_point(void*, KingdomsUnit&, const CellPoint&, int32_t) {
    const int32_t value =
        active->accepts_i < active->accept_n ? active->accept_seq[active->accepts_i] : 0;
    active->accepts_i += 1;
    return value;
}

void aim_ground(void*, KingdomsUnit&, const CellPoint&, int32_t slot) {
    if (active->aims < 4)
        active->aim_slot[active->aims] = slot;
    active->aims += 1;
}

void assign_target(void*, KingdomsUnit&, KingdomsUnit&, int32_t slot) {
    active->assigned += 1;
    saw("assign", slot, 0);
}

KingdomsUnit* weapon_target(void*, KingdomsUnit&, int32_t) {
    return active->aimed;
}

void set_busy(void*, KingdomsUnit&, int32_t which) {
    active->busy_n += 1;
    active->busy_which = which;
}

void clear_busy(void*, KingdomsUnit&, int32_t which) {
    active->cleared += 1;
    active->clear_which = which;
    saw("clear_busy", which, 0);
}

KingdomsUnit* nearby_builder(void*, KingdomsUnit&) {
    active->nearby_n += 1;
    return active->nearby;
}

void rebind(void*, KingdomsOrder&, KingdomsUnit* unit) {
    active->rebound += 1;
    active->rebound_at = unit;
}

int32_t feature_cell(void*, const CellPoint&, uint32_t& cell, uint32_t& footprint) {
    if (!active->feature_writes)
        return active->feature_word;
    cell = active->feature_cell;
    footprint = active->feature_foot;
    return active->feature_word;
}

bool movement_open(void*, const KingdomsUnit&) {
    return active->motion_open;
}

void prepare() {
    World& w = world();
    w = {};
    active = &w;
    w.env.hooks.script_id_of = script_id;
    w.env.hooks.apply_script = apply_script;
    w.env.hooks.allocate_order = allocate_order;
    w.env.hooks.release_order = release_order;
    w.env.hooks.make_order = make_order;
    w.env.hooks.queue_order = queue_order;
    w.env.hooks.destroy_order = destroy_order;
    w.env.hooks.sleep_order = sleep_order;
    w.env.hooks.replace_bound = replace_bound;
    w.env.hooks.circle_goal = circle_goal;
    w.env.hooks.ring_goal = ring_goal;
    w.env.hooks.rect_goal = rect_goal;
    w.env.hooks.selected_weapon = selected_weapon;
    w.env.hooks.behavior_query = behavior_query;
    w.env.hooks.damage_accepts = damage_accepts;
    w.env.hooks.within_span = within_span;
    w.env.hooks.leave_squad = leave_squad;
    w.env.hooks.weapon_range = weapon_range;
    w.env.hooks.weapon_min_range = weapon_min_range;
    w.env.hooks.can_hit = can_hit;
    w.env.hooks.inside_min_range = inside_min_range;
    w.env.hooks.accepts_point = accepts_point;
    w.env.hooks.aim_ground = aim_ground;
    w.env.hooks.assign_target = assign_target;
    w.env.hooks.weapon_target = weapon_target;
    w.env.hooks.set_busy = set_busy;
    w.env.hooks.clear_busy = clear_busy;
    w.env.hooks.nearby_builder = nearby_builder;
    w.env.hooks.rebind = rebind;
    w.env.hooks.feature_cell = feature_cell;
    w.env.hooks.movement_open = movement_open;
    w.env.random_state = &w.rng;
    w.env.units = &w.pool[1];
    w.env.unit_count = 1;
    w.env.units_begin = w.pool;
    w.env.units_end = &w.pool[1];
    w.env.definitions = w.defs;
    w.env.definition_count = 3;
    w.env.weapons = w.weapons;
    w.env.weapon_count = 2;
    w.env.features = w.features;
    w.env.feature_count = 4;
    w.env.game = &w.game;
    w.env.plots = w.plots;
    w.env.orders = w.parents;
    w.env.order_count = 1;
    w.env.formation = &w.formation;
    w.attacker.flags = k_alive | k_armed | k_select;
    w.attacker.motion = 1;
    w.attacker.def = 1;
    w.defs[1].weapon_1 = 1;
    w.pool[1].flags = k_alive | 1u;
    w.pool[1].def = 2;
    w.pool[1].motion = 1;
    w.order.target = 1;
    w.order.state = 0;
    w.damage_result = 1;
    w.game.feature_def_count = 8;
    w.game.map_tiles_x = 8;
    w.game.map_tiles_y = 8;
    w.feature_writes = true;
    w.rng = 1;
}

void seed(const int32_t* bounds, const uint32_t* wants, int count) {
    world().rng = find_seed(bounds, wants, count);
    OA_CHECK(world().rng != 0);
}

int32_t fixed(int32_t cells) {
    return cells << 16;
}

int16_t snap_cell(int32_t coord, int16_t footprint) {
    const int32_t shifted = coord - (static_cast<int32_t>(footprint) << 19);
    return static_cast<int16_t>((shifted + 0x80000) >> 20);
}

void match_cells() {
    World& w = world();
    w.pool[1].cell[0] = snap_cell(w.order.pos_x, w.pool[1].footprint_x);
    w.pool[1].cell[1] = snap_cell(w.order.pos_z, w.pool[1].footprint_z);
}

int32_t suppress() {
    World& w = world();
    return sim_order_suppress(w.env, w.attacker, w.order, 0);
}

int32_t suppress_events(uint32_t events) {
    World& w = world();
    return sim_order_suppress(w.env, w.attacker, w.order, events);
}

int32_t chase() {
    World& w = world();
    return sim_order_attack_chase(w.env, w.attacker, w.order, 0);
}

int32_t chase_events(uint32_t events) {
    World& w = world();
    return sim_order_attack_chase(w.env, w.attacker, w.order, events);
}

int32_t follow() {
    World& w = world();
    return sim_order_follow_ground(w.env, w.attacker, w.order, 0);
}

int32_t follow_events(uint32_t events) {
    World& w = world();
    return sim_order_follow_ground(w.env, w.attacker, w.order, events);
}

void place(int32_t x, int32_t z) {
    world().attacker.pos_x = fixed(x);
    world().attacker.pos_z = fixed(z);
}

void expect_seen(int index, const char* name, int32_t a, int32_t b) {
    OA_CHECK(index < world().seen_n);
    OA_CHECK(std::strcmp(world().seen[index].name, name) == 0);
    OA_CHECK(world().seen[index].a == a);
    OA_CHECK(world().seen[index].b == b);
}

void test_empty_list() {
    OA_CHECK(chase_orders_not_implemented.size() == 0);
}

// clang-format off
// Reference cases, generated: set tvyqhxjqry, 1 case. Do not edit by hand.
enum AttackChaseOrderBuffer : int8_t { attack_chase_order_unit, attack_chase_order_target, attack_chase_order_definition, attack_chase_order_target_definition, attack_chase_order_weapon, attack_chase_order_behavior, attack_chase_order_methods, attack_chase_order_motion, attack_chase_order_target_motion, attack_chase_order_order, attack_chase_order_made, attack_chase_order_game, attack_chase_order_features };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AttackChaseOrderRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AttackChaseOrderCase {
    const char* name{};
    AttackChaseOrderRef unit_ref{};
    AttackChaseOrderRef order_ref{};
    uint32_t events{};
    AttackChaseOrderRef unit_motion{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_cell_x{};
    int16_t unit_cell_z{};
    int16_t unit_foot_x{};
    int16_t unit_foot_z{};
    AttackChaseOrderRef unit_definition{};
    uint32_t unit_flags{};
    AttackChaseOrderRef target_motion{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    int16_t target_cell_x{};
    int16_t target_cell_z{};
    int16_t target_foot_x{};
    int16_t target_foot_z{};
    AttackChaseOrderRef target_definition{};
    uint32_t target_flags{};
    AttackChaseOrderRef definition_weapon{};
    uint32_t definition_traits{};
    uint32_t target_definition_traits{};
    AttackChaseOrderRef weapon_behavior{};
    uint32_t weapon_flags{};
    AttackChaseOrderRef behavior_methods{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    AttackChaseOrderRef order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint8_t made_kind{};
    AttackChaseOrderRef game_units_begin{};
    AttackChaseOrderRef game_units_end{};
    int32_t game_feature_defs{};
    int32_t game_feature_count{};
    AttackChaseOrderRef game_features{};
    AttackChaseOrderRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into attack_chase_order_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into attack_chase_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AttackChaseOrderCase attack_chase_order_cases[] = {
    {"phase 2 aim covers and the draw is not zero", {attack_chase_order_unit, 0}, {attack_chase_order_order, 0}, 0u, {attack_chase_order_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {attack_chase_order_definition, 0}, 150994945u, {attack_chase_order_target_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {attack_chase_order_target_definition, 0}, 16777217u, {attack_chase_order_weapon, 0}, 0u, 0u, {attack_chase_order_behavior, 0}, 0u, {attack_chase_order_methods, 0}, 2u, 0u, {attack_chase_order_target, 0}, 0, 0, 0, 0, 50, 0, 0u, 0u, {attack_chase_order_target, 0}, {-1, 939529016}, 8, 8, {attack_chase_order_features, 0}, {attack_chase_order_game, 0}, 1u, 2, false, 0, 0, 1, 0, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AttackChaseOrderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AttackChaseOrderChange attack_chase_order_changes[] = {
    {attack_chase_order_order, 7, 0x07},
};
enum AttackChaseOrderCalled : uint8_t { attack_chase_order_calls_selected, attack_chase_order_calls_beh14, attack_chase_order_calls_beh1c, attack_chase_order_calls_beh20, attack_chase_order_calls_script_id, attack_chase_order_calls_apply_script, attack_chase_order_calls_alloc, attack_chase_order_calls_make_order, attack_chase_order_calls_queue, attack_chase_order_calls_destroy, attack_chase_order_calls_free, attack_chase_order_calls_sleep, attack_chase_order_calls_replace_bound, attack_chase_order_calls_circle, attack_chase_order_calls_ring, attack_chase_order_calls_rect, attack_chase_order_calls_damage, attack_chase_order_calls_span, attack_chase_order_calls_leave, attack_chase_order_calls_weapon_range, attack_chase_order_calls_minrange, attack_chase_order_calls_can_hit, attack_chase_order_calls_inside_min, attack_chase_order_calls_accepts, attack_chase_order_calls_aim_ground, attack_chase_order_calls_assign, attack_chase_order_calls_weapon_target, attack_chase_order_calls_set_busy, attack_chase_order_calls_clear_busy, attack_chase_order_calls_nearby, attack_chase_order_calls_rebind, attack_chase_order_calls_reach, attack_chase_order_calls_plot_world, attack_chase_order_calls_plot_cell, attack_chase_order_calls_feature_cell, attack_chase_order_calls_random, attack_chase_order_calls_direction, attack_chase_order_calls_sin, attack_chase_order_calls_cos };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AttackChaseOrderCall {
    AttackChaseOrderCalled called{};
    uint8_t argument_count{};
    AttackChaseOrderRef arguments[3]{};
    AttackChaseOrderRef result{};
};
inline constexpr AttackChaseOrderCall attack_chase_order_calls[] = {
    {attack_chase_order_calls_beh14, 1, {{attack_chase_order_behavior, 0}}, {-1, 0}},
    {attack_chase_order_calls_beh1c, 1, {{attack_chase_order_behavior, 0}}, {-1, 0}},
    {attack_chase_order_calls_beh20, 1, {{attack_chase_order_behavior, 0}}, {-1, 0}},
    {attack_chase_order_calls_damage, 2, {{attack_chase_order_weapon, 0}, {attack_chase_order_target, 0}}, {-1, 1}},
    {attack_chase_order_calls_span, 3, {{attack_chase_order_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {attack_chase_order_calls_random, 1, {{-1, 6}}, {-1, 1}},
    {attack_chase_order_calls_sleep, 2, {{attack_chase_order_order, 0}, {-1, 4}}, {-1, 0}},
};
// End of reference cases tvyqhxjqry.
// clang-format on

// clang-format off
// Reference cases, generated: set wrzjznjxzt, 1 case. Do not edit by hand.
enum AttackMeleeOrderBuffer : int8_t { attack_melee_order_unit, attack_melee_order_target, attack_melee_order_definition, attack_melee_order_target_definition, attack_melee_order_weapon, attack_melee_order_behavior, attack_melee_order_methods, attack_melee_order_motion, attack_melee_order_target_motion, attack_melee_order_order, attack_melee_order_made, attack_melee_order_game, attack_melee_order_features };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AttackMeleeOrderRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AttackMeleeOrderCase {
    const char* name{};
    AttackMeleeOrderRef unit_ref{};
    AttackMeleeOrderRef order_ref{};
    uint32_t events{};
    AttackMeleeOrderRef unit_motion{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_cell_x{};
    int16_t unit_cell_z{};
    int16_t unit_foot_x{};
    int16_t unit_foot_z{};
    AttackMeleeOrderRef unit_definition{};
    uint32_t unit_flags{};
    AttackMeleeOrderRef target_motion{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    int16_t target_cell_x{};
    int16_t target_cell_z{};
    int16_t target_foot_x{};
    int16_t target_foot_z{};
    AttackMeleeOrderRef target_definition{};
    uint32_t target_flags{};
    AttackMeleeOrderRef definition_weapon{};
    uint32_t definition_traits{};
    uint32_t target_definition_traits{};
    AttackMeleeOrderRef weapon_behavior{};
    uint32_t weapon_flags{};
    AttackMeleeOrderRef behavior_methods{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    AttackMeleeOrderRef order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint8_t made_kind{};
    AttackMeleeOrderRef game_units_begin{};
    AttackMeleeOrderRef game_units_end{};
    int32_t game_feature_defs{};
    int32_t game_feature_count{};
    AttackMeleeOrderRef game_features{};
    AttackMeleeOrderRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into attack_melee_order_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into attack_melee_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AttackMeleeOrderCase attack_melee_order_cases[] = {
    {"phase 0 can hit", {attack_melee_order_unit, 0}, {attack_melee_order_order, 0}, 0u, {attack_melee_order_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {attack_melee_order_definition, 0}, 150994945u, {attack_melee_order_target_motion, 0}, 4, 5, 6, 0, 0, 0, 0, {attack_melee_order_target_definition, 0}, 16777217u, {attack_melee_order_weapon, 0}, 0u, 0u, {attack_melee_order_behavior, 0}, 0u, {attack_melee_order_methods, 0}, 0u, 0u, {attack_melee_order_target, 0}, 0, 0, 0, 0, 0, 0, 0u, 0u, {attack_melee_order_target, 0}, {-1, 939529016}, 8, 8, {attack_melee_order_features, 0}, {attack_melee_order_game, 0}, 1u, 1, false, 0, 0, 3, 0, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AttackMeleeOrderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AttackMeleeOrderChange attack_melee_order_changes[] = {
    {attack_melee_order_order, 34, 0x04},
    {attack_melee_order_order, 38, 0x05},
    {attack_melee_order_order, 42, 0x06},
};
enum AttackMeleeOrderCalled : uint8_t { attack_melee_order_calls_selected, attack_melee_order_calls_beh14, attack_melee_order_calls_beh1c, attack_melee_order_calls_beh20, attack_melee_order_calls_script_id, attack_melee_order_calls_apply_script, attack_melee_order_calls_alloc, attack_melee_order_calls_make_order, attack_melee_order_calls_queue, attack_melee_order_calls_destroy, attack_melee_order_calls_free, attack_melee_order_calls_sleep, attack_melee_order_calls_replace_bound, attack_melee_order_calls_circle, attack_melee_order_calls_ring, attack_melee_order_calls_rect, attack_melee_order_calls_damage, attack_melee_order_calls_span, attack_melee_order_calls_leave, attack_melee_order_calls_weapon_range, attack_melee_order_calls_minrange, attack_melee_order_calls_can_hit, attack_melee_order_calls_inside_min, attack_melee_order_calls_accepts, attack_melee_order_calls_aim_ground, attack_melee_order_calls_assign, attack_melee_order_calls_weapon_target, attack_melee_order_calls_set_busy, attack_melee_order_calls_clear_busy, attack_melee_order_calls_nearby, attack_melee_order_calls_rebind, attack_melee_order_calls_reach, attack_melee_order_calls_plot_world, attack_melee_order_calls_plot_cell, attack_melee_order_calls_feature_cell, attack_melee_order_calls_random, attack_melee_order_calls_direction, attack_melee_order_calls_sin, attack_melee_order_calls_cos };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AttackMeleeOrderCall {
    AttackMeleeOrderCalled called{};
    uint8_t argument_count{};
    AttackMeleeOrderRef arguments[3]{};
    AttackMeleeOrderRef result{};
};
inline constexpr AttackMeleeOrderCall attack_melee_order_calls[] = {
    {attack_melee_order_calls_beh14, 1, {{attack_melee_order_behavior, 0}}, {-1, 1}},
    {attack_melee_order_calls_damage, 2, {{attack_melee_order_weapon, 0}, {attack_melee_order_target, 0}}, {-1, 1}},
    {attack_melee_order_calls_can_hit, 3, {{attack_melee_order_unit, 0}, {attack_melee_order_target, 0}, {-1, 0}}, {-1, 1}},
    {attack_melee_order_calls_span, 3, {{attack_melee_order_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {attack_melee_order_calls_clear_busy, 2, {{attack_melee_order_unit, 0}, {-1, 0}}, {-1, 0}},
    {attack_melee_order_calls_assign, 3, {{attack_melee_order_unit, 0}, {attack_melee_order_target, 0}, {-1, 0}}, {-1, 0}},
    {attack_melee_order_calls_replace_bound, 2, {{attack_melee_order_order, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases wrzjznjxzt.
// clang-format on

// clang-format off
// Reference cases, generated: set msxkzzsmsw, 2 cases. Do not edit by hand.
enum SuppressOrderBuffer : int8_t { suppress_order_unit, suppress_order_target, suppress_order_definition, suppress_order_target_definition, suppress_order_weapon, suppress_order_behavior, suppress_order_methods, suppress_order_motion, suppress_order_target_motion, suppress_order_order, suppress_order_made, suppress_order_game, suppress_order_features };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SuppressOrderRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SuppressOrderCase {
    const char* name{};
    SuppressOrderRef unit_ref{};
    SuppressOrderRef order_ref{};
    uint32_t events{};
    SuppressOrderRef unit_motion{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_cell_x{};
    int16_t unit_cell_z{};
    int16_t unit_foot_x{};
    int16_t unit_foot_z{};
    SuppressOrderRef unit_definition{};
    uint32_t unit_flags{};
    SuppressOrderRef target_motion{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    int16_t target_cell_x{};
    int16_t target_cell_z{};
    int16_t target_foot_x{};
    int16_t target_foot_z{};
    SuppressOrderRef target_definition{};
    uint32_t target_flags{};
    SuppressOrderRef definition_weapon{};
    uint32_t definition_traits{};
    uint32_t target_definition_traits{};
    SuppressOrderRef weapon_behavior{};
    uint32_t weapon_flags{};
    SuppressOrderRef behavior_methods{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    SuppressOrderRef order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint8_t made_kind{};
    SuppressOrderRef game_units_begin{};
    SuppressOrderRef game_units_end{};
    int32_t game_feature_defs{};
    int32_t game_feature_count{};
    SuppressOrderRef game_features{};
    SuppressOrderRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into suppress_order_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into suppress_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SuppressOrderCase suppress_order_cases[] = {
    {"phase 0 stores the range gap", {suppress_order_unit, 0}, {suppress_order_order, 0}, 0u, {suppress_order_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {suppress_order_definition, 0}, 150994945u, {suppress_order_target_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {suppress_order_target_definition, 0}, 16777217u, {suppress_order_weapon, 0}, 0u, 0u, {suppress_order_behavior, 0}, 0u, {suppress_order_methods, 0}, 0u, 0u, {suppress_order_target, 0}, 0, 0, 0, 0, 0, 0, 0u, 0u, {suppress_order_target, 0}, {-1, 939529016}, 8, 8, {suppress_order_features, 0}, {suppress_order_game, 0}, 1u, 1, false, 0, 0, 1, 0, 3},
    {"off the span queues a formation with counter zero", {suppress_order_unit, 0}, {suppress_order_order, 0}, 0u, {suppress_order_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {suppress_order_definition, 0}, 150994945u, {suppress_order_target_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {suppress_order_target_definition, 0}, 16777217u, {suppress_order_weapon, 0}, 0u, 0u, {suppress_order_behavior, 0}, 0u, {suppress_order_methods, 0}, 0u, 0u, {suppress_order_target, 0}, 0, 0, 0, 0, 150, 5, 0u, 0u, {suppress_order_target, 0}, {-1, 939529016}, 8, 8, {suppress_order_features, 0}, {suppress_order_game, 0}, 1u, 0, false, 0, 1, 2, 3, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SuppressOrderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SuppressOrderChange suppress_order_changes[] = {
    {suppress_order_order, 82, 0x05},
    {suppress_order_order, 93, 0x08},
    {suppress_order_made, 4, 0x03},
};
enum SuppressOrderCalled : uint8_t { suppress_order_calls_selected, suppress_order_calls_beh14, suppress_order_calls_beh1c, suppress_order_calls_beh20, suppress_order_calls_script_id, suppress_order_calls_apply_script, suppress_order_calls_alloc, suppress_order_calls_make_order, suppress_order_calls_queue, suppress_order_calls_destroy, suppress_order_calls_free, suppress_order_calls_sleep, suppress_order_calls_replace_bound, suppress_order_calls_circle, suppress_order_calls_ring, suppress_order_calls_rect, suppress_order_calls_damage, suppress_order_calls_span, suppress_order_calls_leave, suppress_order_calls_weapon_range, suppress_order_calls_minrange, suppress_order_calls_can_hit, suppress_order_calls_inside_min, suppress_order_calls_accepts, suppress_order_calls_aim_ground, suppress_order_calls_assign, suppress_order_calls_weapon_target, suppress_order_calls_set_busy, suppress_order_calls_clear_busy, suppress_order_calls_nearby, suppress_order_calls_rebind, suppress_order_calls_reach, suppress_order_calls_plot_world, suppress_order_calls_plot_cell, suppress_order_calls_feature_cell, suppress_order_calls_random, suppress_order_calls_direction, suppress_order_calls_sin, suppress_order_calls_cos };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SuppressOrderCall {
    SuppressOrderCalled called{};
    uint8_t argument_count{};
    SuppressOrderRef arguments[13]{};
    SuppressOrderRef result{};
};
inline constexpr SuppressOrderCall suppress_order_calls[] = {
    {suppress_order_calls_span, 3, {{suppress_order_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {suppress_order_calls_minrange, 2, {{suppress_order_unit, 0}, {-1, 0}}, {-1, 4}},
    {suppress_order_calls_weapon_range, 2, {{suppress_order_unit, 0}, {-1, 0}}, {-1, 9}},
    {suppress_order_calls_span, 3, {{suppress_order_unit, 0}, {-1, 1}, {-1, 4}}, {-1, 1}},
    {suppress_order_calls_alloc, 1, {{-1, 114}}, {suppress_order_made, 0}},
    {suppress_order_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {suppress_order_calls_make_order, 13, {{suppress_order_made, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967293}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {suppress_order_made, 0}},
    {suppress_order_calls_queue, 2, {{suppress_order_unit, 0}, {suppress_order_made, 0}}, {-1, 0}},
};
// End of reference cases msxkzzsmsw.

// Reference cases, generated: set xkkzzrwhzp, 4 cases. Do not edit by hand.
enum OpeningSelectionBuffer : int8_t { opening_selection_unit, opening_selection_target, opening_selection_definition, opening_selection_target_definition, opening_selection_weapon, opening_selection_behavior, opening_selection_methods, opening_selection_motion, opening_selection_target_motion, opening_selection_order, opening_selection_made, opening_selection_game, opening_selection_features };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpeningSelectionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OpeningSelectionCase {
    const char* name{};
    OpeningSelectionRef unit_ref{};
    OpeningSelectionRef order_ref{};
    uint32_t events{};
    OpeningSelectionRef unit_motion{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_cell_x{};
    int16_t unit_cell_z{};
    int16_t unit_foot_x{};
    int16_t unit_foot_z{};
    OpeningSelectionRef unit_definition{};
    uint32_t unit_flags{};
    OpeningSelectionRef unit_spell0{};
    OpeningSelectionRef unit_spell1{};
    OpeningSelectionRef unit_spell2{};
    OpeningSelectionRef target_motion{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    int16_t target_cell_x{};
    int16_t target_cell_z{};
    int16_t target_foot_x{};
    int16_t target_foot_z{};
    OpeningSelectionRef target_definition{};
    uint32_t target_flags{};
    OpeningSelectionRef definition_weapon{};
    uint32_t definition_traits{};
    uint32_t target_definition_traits{};
    OpeningSelectionRef weapon_behavior{};
    uint32_t weapon_flags{};
    OpeningSelectionRef behavior_methods{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    OpeningSelectionRef order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint8_t made_kind{};
    OpeningSelectionRef game_units_begin{};
    OpeningSelectionRef game_units_end{};
    int32_t game_feature_defs{};
    int32_t game_feature_count{};
    OpeningSelectionRef game_features{};
    OpeningSelectionRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into opening_selection_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into opening_selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OpeningSelectionCase opening_selection_cases[] = {
    {"first equipped", {opening_selection_unit, 0}, {opening_selection_order, 0}, 0u, {opening_selection_motion, 0}, 65536, 0, 131072, 0, 0, 0, 0, {opening_selection_definition, 0}, 150994945u, {opening_selection_weapon, 0}, {-1, 0}, {-1, 0}, {opening_selection_target_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {opening_selection_target_definition, 0}, 16777217u, {opening_selection_weapon, 0}, 0u, 0u, {opening_selection_behavior, 0}, 0u, {opening_selection_methods, 0}, 0u, 0u, {opening_selection_target, 0}, 0, 0, 0, 0, 0, 0, 0u, 0u, {opening_selection_target, 0}, {-1, 939529016}, 8, 8, {opening_selection_features, 0}, {opening_selection_game, 0}, 1u, 1, false, 0, 0, 2, 0, 5},
    {"second equipped", {opening_selection_unit, 0}, {opening_selection_order, 0}, 0u, {opening_selection_motion, 0}, 65536, 0, 131072, 0, 0, 0, 0, {opening_selection_definition, 0}, 150994945u, {-1, 0}, {opening_selection_weapon, 0}, {-1, 0}, {opening_selection_target_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {opening_selection_target_definition, 0}, 16777217u, {opening_selection_weapon, 0}, 0u, 0u, {opening_selection_behavior, 0}, 0u, {opening_selection_methods, 0}, 0u, 0u, {opening_selection_target, 0}, 0, 0, 0, 0, 0, 0, 0u, 0u, {opening_selection_target, 0}, {-1, 939529016}, 8, 8, {opening_selection_features, 0}, {opening_selection_game, 0}, 1u, 1, false, 0, 2, 3, 5, 5},
    {"third equipped", {opening_selection_unit, 0}, {opening_selection_order, 0}, 0u, {opening_selection_motion, 0}, 65536, 0, 131072, 0, 0, 0, 0, {opening_selection_definition, 0}, 150994945u, {-1, 0}, {-1, 0}, {opening_selection_weapon, 0}, {opening_selection_target_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {opening_selection_target_definition, 0}, 16777217u, {opening_selection_weapon, 0}, 0u, 0u, {opening_selection_behavior, 0}, 0u, {opening_selection_methods, 0}, 0u, 0u, {opening_selection_target, 0}, 0, 0, 0, 0, 0, 0, 0u, 0u, {opening_selection_target, 0}, {-1, 939529016}, 8, 8, {opening_selection_features, 0}, {opening_selection_game, 0}, 1u, 1, false, 0, 5, 3, 10, 5},
    {"automatic selection", {opening_selection_unit, 0}, {opening_selection_order, 0}, 0u, {opening_selection_motion, 0}, 65536, 0, 131072, 0, 0, 0, 0, {opening_selection_definition, 0}, 3372220417u, {-1, 0}, {opening_selection_weapon, 0}, {-1, 0}, {opening_selection_target_motion, 0}, 0, 0, 0, 0, 0, 0, 0, {opening_selection_target_definition, 0}, 16777217u, {opening_selection_weapon, 0}, 65536u, 0u, {opening_selection_behavior, 0}, 0u, {opening_selection_methods, 0}, 0u, 0u, {opening_selection_target, 0}, 0, 0, 0, 0, 0, 0, 0u, 0u, {opening_selection_target, 0}, {-1, 939529016}, 8, 8, {opening_selection_features, 0}, {opening_selection_game, 0}, 1u, 1, false, 0, 8, 3, 15, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpeningSelectionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OpeningSelectionChange opening_selection_changes[] = {
    {opening_selection_order, 36, 0x01},
    {opening_selection_order, 44, 0x02},
    {opening_selection_order, 36, 0x01},
    {opening_selection_order, 44, 0x02},
    {opening_selection_order, 78, 0x01},
    {opening_selection_order, 36, 0x01},
    {opening_selection_order, 44, 0x02},
    {opening_selection_order, 78, 0x02},
    {opening_selection_order, 36, 0x01},
    {opening_selection_order, 44, 0x02},
    {opening_selection_order, 78, 0x01},
};
enum OpeningSelectionCalled : uint8_t { opening_selection_calls_beh14, opening_selection_calls_beh1c, opening_selection_calls_beh20, opening_selection_calls_script_id, opening_selection_calls_apply_script, opening_selection_calls_alloc, opening_selection_calls_make_order, opening_selection_calls_queue, opening_selection_calls_destroy, opening_selection_calls_free, opening_selection_calls_sleep, opening_selection_calls_replace_bound, opening_selection_calls_circle, opening_selection_calls_ring, opening_selection_calls_rect, opening_selection_calls_damage, opening_selection_calls_span, opening_selection_calls_leave, opening_selection_calls_weapon_range, opening_selection_calls_minrange, opening_selection_calls_can_hit, opening_selection_calls_inside_min, opening_selection_calls_accepts, opening_selection_calls_aim_ground, opening_selection_calls_assign, opening_selection_calls_weapon_target, opening_selection_calls_set_busy, opening_selection_calls_clear_busy, opening_selection_calls_nearby, opening_selection_calls_rebind, opening_selection_calls_reach, opening_selection_calls_plot_world, opening_selection_calls_plot_cell, opening_selection_calls_feature_cell, opening_selection_calls_random, opening_selection_calls_direction, opening_selection_calls_sin, opening_selection_calls_cos };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpeningSelectionCall {
    OpeningSelectionCalled called{};
    uint8_t argument_count{};
    OpeningSelectionRef arguments[3]{};
    OpeningSelectionRef result{};
};
inline constexpr OpeningSelectionCall opening_selection_calls[] = {
    {opening_selection_calls_beh14, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_beh1c, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_beh20, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_damage, 2, {{opening_selection_weapon, 0}, {opening_selection_target, 0}}, {-1, 1}},
    {opening_selection_calls_span, 3, {{opening_selection_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {opening_selection_calls_beh14, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_beh1c, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_beh20, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_damage, 2, {{opening_selection_weapon, 0}, {opening_selection_target, 0}}, {-1, 1}},
    {opening_selection_calls_span, 3, {{opening_selection_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {opening_selection_calls_beh14, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_beh1c, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_beh20, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_damage, 2, {{opening_selection_weapon, 0}, {opening_selection_target, 0}}, {-1, 1}},
    {opening_selection_calls_span, 3, {{opening_selection_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {opening_selection_calls_beh14, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_beh1c, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_beh20, 1, {{opening_selection_behavior, 0}}, {-1, 0}},
    {opening_selection_calls_damage, 2, {{opening_selection_weapon, 0}, {opening_selection_target, 0}}, {-1, 1}},
    {opening_selection_calls_span, 3, {{opening_selection_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
};
// End of reference cases xkkzzrwhzp.
// clang-format on

template <class Change>
void expect_record(
    const char* label,
    const void* after_ptr,
    const uint8_t* before,
    std::size_t size,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int buffer
) {
    const auto* after = static_cast<const uint8_t*>(after_ptr);
    bool listed[128]{};
    for (uint32_t n = 0; n < count; ++n) {
        const Change& change = changes[first + n];
        if (static_cast<int>(change.buffer) != buffer)
            continue;
        OA_CHECK(change.offset < size);
        if (change.offset >= size)
            continue;
        if (after[change.offset] != change.value) {
            std::printf(
                "%s byte %u is %u, recorded %u\n",
                label,
                change.offset,
                after[change.offset],
                change.value
            );
        }
        OA_CHECK(after[change.offset] == change.value);
        if (change.offset < 128)
            listed[change.offset] = true;
    }
    for (std::size_t i = 0; i < size; ++i) {
        if (after[i] == before[i] || listed[i])
            continue;
        std::printf("%s byte %zu changed to %u with no record\n", label, i, after[i]);
        OA_CHECK(listed[i]);
    }
}

void test_program_cases() {
    for (const auto& row : opening_selection_cases) {
        prepare();
        auto& w = world();
        w.attacker.flags = row.unit_flags;
        w.attacker.pos_x = row.unit_pos_x;
        w.attacker.pos_y = row.unit_pos_y;
        w.attacker.pos_z = row.unit_pos_z;
        w.attacker.weapons[0].weapon = row.unit_spell0.buffer == opening_selection_weapon;
        w.attacker.weapons[1].weapon = row.unit_spell1.buffer == opening_selection_weapon;
        w.attacker.weapons[2].weapon = row.unit_spell2.buffer == opening_selection_weapon;
        w.defs[1].trait_flags = row.definition_traits;
        w.pool[1].flags = row.target_flags;
        w.order.state = row.order_state;
        w.order.count = row.order_count;
        w.env.hooks.selected_weapon = [](void*, KingdomsUnit& unit) {
            ++active->selected_n;
            return static_cast<uint8_t>(
                oa::kingdoms::sim::combat::sim_selected_spell(unit, active->defs[unit.def])
            );
        };
        uint8_t before[sizeof(KingdomsOrder)];
        std::memcpy(before, &w.order, sizeof before);
        OA_CHECK(suppress_events(row.events) == row.result);
        OA_CHECK(w.selected_n == 1);
        expect_record(
            row.name,
            &w.order,
            before,
            sizeof before,
            opening_selection_changes,
            row.first_change,
            row.change_count,
            opening_selection_order
        );
        OA_CHECK(w.seen_n == static_cast<int>(row.call_count));
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = opening_selection_calls[row.first_call + i];
            const auto index = static_cast<int>(i);
            switch (call.called) {
            case opening_selection_calls_beh14:
                expect_seen(index, "behavior", 0x14, 0);
                break;
            case opening_selection_calls_beh1c:
                expect_seen(index, "behavior", 0x1c, 0);
                break;
            case opening_selection_calls_beh20:
                expect_seen(index, "behavior", 0x20, 0);
                break;
            case opening_selection_calls_damage:
                expect_seen(index, "damage", 0, 0);
                break;
            case opening_selection_calls_span:
                expect_seen(
                    index,
                    "span",
                    static_cast<int32_t>(call.arguments[1].offset),
                    static_cast<int32_t>(call.arguments[2].offset)
                );
                break;
            default:
                OA_CHECK(false);
            }
        }
    }

    const AttackChaseOrderCase& chase_case = attack_chase_order_cases[0];
    int32_t bound = 0;
    uint32_t drawn = 0;
    bool found_draw = false;
    for (uint32_t i = 0; i < chase_case.call_count; ++i) {
        const AttackChaseOrderCall& call = attack_chase_order_calls[chase_case.first_call + i];
        if (call.called != attack_chase_order_calls_random)
            continue;
        bound = static_cast<int32_t>(call.arguments[0].offset);
        drawn = static_cast<uint32_t>(call.result.offset);
        found_draw = true;
    }
    OA_CHECK(found_draw);
    prepare();
    world().order.state = chase_case.order_state;
    world().order.extra = chase_case.order_extra;
    world().order.limit = chase_case.order_limit;
    for (uint32_t i = 0; i < chase_case.call_count; ++i) {
        const AttackChaseOrderCall& call = attack_chase_order_calls[chase_case.first_call + i];
        const int32_t result = static_cast<int32_t>(call.result.offset);
        if (call.called == attack_chase_order_calls_damage)
            world().damage_result = result;
        if (call.called == attack_chase_order_calls_span)
            world().span_result = result;
    }
    const int32_t bounds[] = {bound};
    const uint32_t wants[] = {drawn};
    seed(bounds, wants, 1);
    uint8_t before[sizeof(KingdomsOrder)];
    std::memcpy(before, &world().order, sizeof before);
    OA_CHECK(suppress() == chase_case.result);
    expect_record(
        "attack chase",
        &world().order,
        before,
        sizeof before,
        attack_chase_order_changes,
        chase_case.first_change,
        chase_case.change_count,
        attack_chase_order_order
    );
    int got = 0;
    for (uint32_t i = 0; i < chase_case.call_count; ++i) {
        const AttackChaseOrderCall& call = attack_chase_order_calls[chase_case.first_call + i];
        const int32_t a1 = static_cast<int32_t>(call.arguments[1].offset);
        const int32_t a2 = static_cast<int32_t>(call.arguments[2].offset);
        if (call.called == attack_chase_order_calls_beh14)
            expect_seen(got++, "behavior", 0x14, 0);
        else if (call.called == attack_chase_order_calls_beh1c)
            expect_seen(got++, "behavior", 0x1c, 0);
        else if (call.called == attack_chase_order_calls_beh20)
            expect_seen(got++, "behavior", 0x20, 0);
        else if (call.called == attack_chase_order_calls_damage)
            expect_seen(got++, "damage", 0, 0);
        else if (call.called == attack_chase_order_calls_span)
            expect_seen(got++, "span", a1, a2);
        else if (call.called == attack_chase_order_calls_random)
            continue;
        else if (call.called == attack_chase_order_calls_sleep)
            expect_seen(got++, "sleep", a1, 0);
        else
            OA_CHECK(call.called == attack_chase_order_calls_sleep);
    }
    OA_CHECK(world().seen_n == got);

    const AttackMeleeOrderCase& melee = attack_melee_order_cases[0];
    prepare();
    world().order.state = melee.order_state;
    world().order.extra = melee.order_extra;
    world().order.limit = melee.order_limit;
    world().pool[1].pos_x = melee.target_pos_x;
    world().pool[1].pos_y = melee.target_pos_y;
    world().pool[1].pos_z = melee.target_pos_z;
    for (uint32_t i = 0; i < melee.call_count; ++i) {
        const AttackMeleeOrderCall& call = attack_melee_order_calls[melee.first_call + i];
        const int32_t result = static_cast<int32_t>(call.result.offset);
        if (call.called == attack_melee_order_calls_beh14)
            world().behavior_default = static_cast<uint8_t>(result);
        if (call.called == attack_melee_order_calls_damage)
            world().damage_result = result;
        if (call.called == attack_melee_order_calls_span)
            world().span_result = result;
        if (call.called == attack_melee_order_calls_can_hit)
            world().hit = result;
    }
    std::memcpy(before, &world().order, sizeof before);
    OA_CHECK(chase() == melee.result);
    expect_record(
        "attack melee",
        &world().order,
        before,
        sizeof before,
        attack_melee_order_changes,
        melee.first_change,
        melee.change_count,
        attack_melee_order_order
    );
    got = 0;
    for (uint32_t i = 0; i < melee.call_count; ++i) {
        const AttackMeleeOrderCall& call = attack_melee_order_calls[melee.first_call + i];
        const int32_t a1 = static_cast<int32_t>(call.arguments[1].offset);
        const int32_t a2 = static_cast<int32_t>(call.arguments[2].offset);
        if (call.called == attack_melee_order_calls_beh14)
            expect_seen(got++, "behavior", 0x14, 0);
        else if (call.called == attack_melee_order_calls_damage)
            expect_seen(got++, "damage", 0, 0);
        else if (call.called == attack_melee_order_calls_can_hit)
            expect_seen(got++, "can_hit", a2, 0);
        else if (call.called == attack_melee_order_calls_span)
            expect_seen(got++, "span", a1, a2);
        else if (call.called == attack_melee_order_calls_clear_busy)
            expect_seen(got++, "clear_busy", a1, 0);
        else if (call.called == attack_melee_order_calls_assign)
            expect_seen(got++, "assign", a2, 0);
        else if (call.called == attack_melee_order_calls_replace_bound)
            expect_seen(got++, "replace", a1, 0);
        else
            OA_CHECK(call.called == attack_melee_order_calls_replace_bound);
    }
    OA_CHECK(world().seen_n == got);

    for (const SuppressOrderCase& held : suppress_order_cases) {
        prepare();
        world().order.state = held.order_state;
        world().order.extra = held.order_extra;
        world().order.limit = held.order_limit;
        world().order.count = held.order_count;
        for (uint32_t n = 0; n < held.change_count; ++n) {
            const SuppressOrderChange& change = suppress_order_changes[held.first_change + n];
            if (change.buffer == suppress_order_made && change.offset == 4)
                world().script_byte = change.value;
        }
        for (uint32_t i = 0; i < held.call_count; ++i) {
            const SuppressOrderCall& call = suppress_order_calls[held.first_call + i];
            const int32_t result = static_cast<int32_t>(call.result.offset);
            if (call.called == suppress_order_calls_span)
                world().span_result = result;
            if (call.called == suppress_order_calls_minrange)
                world().minimum = result;
            if (call.called == suppress_order_calls_weapon_range)
                world().range = result;
        }
        uint8_t made_before[sizeof(KingdomsOrder)]{};
        std::memcpy(before, &world().order, sizeof before);
        std::memcpy(made_before, &world().formation, sizeof made_before);
        OA_CHECK(follow() == held.result);
        expect_record(
            "suppress",
            &world().order,
            before,
            sizeof before,
            suppress_order_changes,
            held.first_change,
            held.change_count,
            suppress_order_order
        );
        expect_record(
            "suppress made",
            &world().formation,
            made_before,
            sizeof made_before,
            suppress_order_changes,
            held.first_change,
            held.change_count,
            suppress_order_made
        );
        got = 0;
        for (uint32_t i = 0; i < held.call_count; ++i) {
            const SuppressOrderCall& call = suppress_order_calls[held.first_call + i];
            const int32_t a0 = static_cast<int32_t>(call.arguments[0].offset);
            const int32_t a1 = static_cast<int32_t>(call.arguments[1].offset);
            const int32_t a2 = static_cast<int32_t>(call.arguments[2].offset);
            if (call.called == suppress_order_calls_span)
                expect_seen(got++, "span", a1, a2);
            else if (call.called == suppress_order_calls_minrange)
                expect_seen(got++, "minrange", a1, 0);
            else if (call.called == suppress_order_calls_weapon_range)
                expect_seen(got++, "range", a1, 0);
            else if (call.called == suppress_order_calls_alloc)
                expect_seen(got++, "allocate", a0, 0);
            else if (call.called == suppress_order_calls_script_id) {
                expect_seen(got++, "script_id", 0, 0);
                OA_CHECK(std::strcmp(world().scripts[0], "Move_Ground_Formation") == 0);
            } else if (call.called == suppress_order_calls_make_order) {
                const int32_t counter = static_cast<int32_t>(call.arguments[5].offset);
                const int32_t leash =
                    static_cast<int32_t>(static_cast<uint32_t>(call.arguments[6].offset));
                OA_CHECK(world().draft.counter == counter);
                OA_CHECK(world().draft.leash == leash);
                expect_seen(got++, "make_order", world().script_byte, counter);
            } else if (call.called == suppress_order_calls_queue)
                expect_seen(got++, "queue", 0, 0);
            else
                OA_CHECK(call.called == suppress_order_calls_queue);
        }
        OA_CHECK(world().seen_n == got);
        OA_CHECK(world().released == 0);
    }
}

void test_suppress_rejects() {
    prepare();
    world().defs[1].weapon_1 = 0;
    OA_CHECK(suppress() == 7);
    OA_CHECK(world().method_n == 0);

    prepare();
    world().attacker.motion = 0;
    OA_CHECK(suppress() == 7);

    prepare();
    world().defs[1].trait_flags = k_can_fly;
    world().order.state = 0;
    OA_CHECK(suppress() == 7);

    prepare();
    world().attacker.flags = k_alive | k_select;
    OA_CHECK(suppress() == 7);

    prepare();
    world().answers[0] = 1;
    world().answer_n = 1;
    OA_CHECK(suppress() == 5);
    OA_CHECK(world().methods[0] == 0x14);

    prepare();
    OA_CHECK(suppress_events(0x40000) == 5);

    prepare();
    world().order.target = 0;
    OA_CHECK(suppress() == 5);

    prepare();
    world().pool[1].flags = 1u;
    OA_CHECK(suppress() == 5);

    prepare();
    world().pool[1].flags = k_alive | 1u | 0x1000u;
    OA_CHECK(suppress() == 5);

    prepare();
    world().pool[1].activity = 4;
    OA_CHECK(suppress() == 5);

    prepare();
    world().pool[1].flags = k_alive;
    OA_CHECK(suppress() == 5);

    prepare();
    OA_CHECK(suppress_events(0x8) == 5);
    prepare();
    OA_CHECK(suppress_events(0x20) == 5);
    prepare();
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed;
    OA_CHECK(suppress_events(0x10) == 1);

    prepare();
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed | 1u;
    world().attacker.motion = 1;
    world().answers[0] = 1;
    world().answer_n = 1;
    world().script_byte = 9;
    OA_CHECK(suppress() == 0);
    OA_CHECK(std::strcmp(world().scripts[0], "Attack_Melee") == 0);
    OA_CHECK(world().applied == 9);
    OA_CHECK(world().queued == 0);
}

void test_suppress_special_and_leash() {
    prepare();
    world().answers[0] = 0;
    world().answers[1] = 1;
    world().answers[2] = 0;
    world().answer_n = 3;
    world().defs[2].special_flags = 2;
    OA_CHECK(suppress() == 5);
    OA_CHECK(world().methods[1] == 0x1c);

    prepare();
    world().answers[0] = 0;
    world().answers[1] = 0;
    world().answers[2] = 1;
    world().answer_n = 3;
    world().defs[2].special_flags = 4;
    OA_CHECK(suppress() == 5);
    OA_CHECK(world().methods[2] == 0x20);

    prepare();
    world().answers[0] = 0;
    world().answers[1] = 1;
    world().answer_n = 2;
    world().defs[2].special_flags = 0;
    world().order.count = 1;
    world().defs[1].weapon_2 = 1;
    OA_CHECK(suppress() == 1);

    prepare();
    place(3, 4);
    world().order.limit = 5;
    OA_CHECK(suppress() == 5);
    prepare();
    place(3, 4);
    world().order.limit = 6;
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed;
    OA_CHECK(suppress() == 1);
    prepare();
    place(2, 2);
    world().order.limit = 2;
    OA_CHECK(suppress() == 5);
    prepare();
    place(2, 2);
    world().order.limit = 3;
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed;
    OA_CHECK(suppress() == 1);

    prepare();
    world().damage_result = 0;
    OA_CHECK(suppress() == 5);
    OA_CHECK(world().span_n == 0);

    prepare();
    world().weapons[1].flags = k_to_air;
    world().pool[1].flags = k_alive | 1u;
    OA_CHECK(suppress() == 5);
    prepare();
    world().weapons[1].flags = k_to_air;
    world().pool[1].flags = k_alive | 2u;
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed;
    OA_CHECK(suppress() == 1);

    prepare();
    world().weapons[1].flags = k_no_air;
    world().pool[1].flags = k_alive | 2u;
    OA_CHECK(suppress() == 5);
    prepare();
    world().weapons[1].flags = k_no_air;
    world().pool[1].flags = k_alive | 1u;
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed;
    OA_CHECK(suppress() == 1);
}

void test_suppress_formation() {
    prepare();
    world().span_result = 1;
    world().script_byte = 4;
    world().order.extra = 50;
    world().order.limit = 3;
    OA_CHECK(suppress() == 0);
    OA_CHECK(world().span_mode == 1);
    OA_CHECK(world().span_limit == 5);
    OA_CHECK(std::strcmp(world().scripts[0], "Move_Ground_Formation") == 0);
    OA_CHECK(world().draft.leash == -4);
    OA_CHECK(world().draft.counter == 0);
    OA_CHECK(world().draft.script == 4);
    OA_CHECK(world().queued == 1);
    OA_CHECK(world().order.marks == 0x08000000u);

    prepare();
    world().span_result = 1;
    world().order.extra = 100;
    world().order.limit = 3;
    OA_CHECK(suppress() == 0);
    OA_CHECK(world().draft.counter == 1);

    prepare();
    world().span_result = 1;
    world().order.extra = 100;
    world().order.limit = 0;
    OA_CHECK(suppress() == 0);
    OA_CHECK(world().draft.counter == -1);

    prepare();
    world().span_result = 1;
    world().order.extra = 99;
    OA_CHECK(suppress() == 0);
    OA_CHECK(world().draft.counter == 0);

    prepare();
    world().span_result = 1;
    world().script_byte = 0;
    OA_CHECK(suppress() == 7);
    OA_CHECK(world().queued == 0);
    OA_CHECK(world().destroyed == 1);

    const int32_t give_bounds[] = {3};
    const uint32_t give_wants[] = {0};
    prepare();
    world().span_result = 1;
    world().order.marks = 0x08000000u;
    seed(give_bounds, give_wants, 1);
    OA_CHECK(suppress() == 8);
    OA_CHECK(world().left == 1);
    OA_CHECK(world().queued == 0);

    prepare();
    world().span_result = 1;
    world().order.marks = 0x08000000u;
    world().order.next = 1;
    world().parents[0].marks = 0x01000000u;
    seed(give_bounds, give_wants, 1);
    OA_CHECK(suppress() == 8);
    OA_CHECK(world().left == 0);

    prepare();
    world().span_result = 1;
    world().order.marks = 0x08000000u;
    world().order.next = 1;
    world().parents[0].marks = 0x01000000u | 0x04000000u;
    seed(give_bounds, give_wants, 1);
    OA_CHECK(suppress() == 8);
    OA_CHECK(world().left == 1);

    const int32_t keep_bounds[] = {3};
    const uint32_t keep_wants[] = {1};
    prepare();
    world().span_result = 1;
    world().order.marks = 0x08000000u;
    seed(keep_bounds, keep_wants, 1);
    OA_CHECK(suppress() == 0);
    OA_CHECK(world().queued == 1);

    const int32_t clear_bounds[] = {0xf};
    const uint32_t clear_wants[] = {0};
    prepare();
    world().order.marks = 0x08000000u;
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed;
    seed(clear_bounds, clear_wants, 1);
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().order.marks == 0);
}

void test_suppress_phase0_and_switch() {
    prepare();
    world().attacker.pos_x = 9;
    world().attacker.pos_y = 8;
    world().attacker.pos_z = 7;
    world().order.extra = 40;
    world().order.count = 1;
    world().defs[1].weapon_2 = 1;
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().order.extra == 100);
    OA_CHECK(world().order.pos_x == 9);
    OA_CHECK(world().order.pos_y == 8);
    OA_CHECK(world().order.pos_z == 7);
    OA_CHECK(world().order.count == 1);
    OA_CHECK(world().selected_n == 0);

    prepare();
    world().order.extra = 0;
    world().order.count = 1;
    world().defs[1].weapon_2 = 1;
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().order.extra == 0);
    OA_CHECK(world().order.count == 1);
    OA_CHECK(world().selected_n == 0);

    prepare();
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed;
    world().attacker.motion = 1;
    world().selected = 0;
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().selected_n == 2);

    prepare();
    world().order.state = 3;
    OA_CHECK(suppress() == 7);
    prepare();
    world().order.state = 5;
    OA_CHECK(suppress() == 7);
}

void test_suppress_phase2_cases() {
    const int32_t retreat[] = {6, 6};
    const uint32_t retreat_wants[] = {0, 1};
    prepare();
    world().order.state = 2;
    world().order.extra = 105;
    world().pool[1].cell[0] = 5;
    world().hit = 1;
    seed(retreat, retreat_wants, 2);
    OA_CHECK(suppress() == 4);
    OA_CHECK(world().order.state == 1);
    OA_CHECK(world().slept == 1);
    OA_CHECK(world().sleep_ticks == 1);
    OA_CHECK(world().order.extra == 105);
    OA_CHECK(world().range_n == 0);

    const int32_t one[] = {6};
    const uint32_t two[] = {2};
    prepare();
    world().order.state = 2;
    world().order.extra = 1000;
    world().range = 40;
    world().minimum = 0;
    match_cells();
    seed(one, two, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().order.extra == 0);
    OA_CHECK(world().circles == 1);
    OA_CHECK(world().circle_radius == 40);
    OA_CHECK(world().order.pieces == 0x700);
    OA_CHECK(world().sleep_ticks == 5);

    prepare();
    world().order.state = 2;
    world().order.extra = 1000;
    world().range = 40;
    world().minimum = 7;
    match_cells();
    seed(one, two, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().rings == 1);
    OA_CHECK(world().ring_outer == 40);
    OA_CHECK(world().ring_inner == 7);
    OA_CHECK(world().circles == 0);

    prepare();
    world().order.state = 2;
    world().order.extra = 1005;
    world().order.pos_x = 1;
    world().order.pos_y = 1;
    world().order.pos_z = 1;
    world().attacker.pos_x = 1;
    world().attacker.pos_y = 1;
    world().attacker.pos_z = 1;
    world().pool[1].pos_x = 9;
    match_cells();
    OA_CHECK(suppress_events(0x700) == 4);
    OA_CHECK(world().order.extra == 4);
    OA_CHECK(world().order.state == 1);
    OA_CHECK(world().sleep_ticks == 1);
    OA_CHECK(world().order.pos_x == 1);

    prepare();
    world().order.state = 2;
    world().order.extra = 5;
    world().order.pos_x = 1;
    world().pool[1].cell[0] = 9;
    world().pool[1].cell[1] = 9;
    world().blocked = 1;
    seed(one, two, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().circles == 0);
    OA_CHECK(world().rings == 0);
    OA_CHECK(world().order.pieces == 0x700);

    prepare();
    world().order.state = 2;
    world().order.extra = 6;
    world().pool[1].cell[0] = 9;
    world().blocked = 1;
    OA_CHECK(suppress() == 7);
    OA_CHECK(world().slept == 0);

    prepare();
    world().order.state = 2;
    world().order.extra = 106;
    world().pool[1].cell[0] = 9;
    world().blocked = 1;
    OA_CHECK(suppress() == 7);

    prepare();
    world().order.state = 2;
    world().order.extra = -1;
    world().pool[1].cell[0] = 9;
    world().blocked = 1;
    OA_CHECK(suppress() == 7);

    prepare();
    world().order.state = 2;
    world().order.extra = 99;
    world().pool[1].cell[0] = 9;
    world().blocked = 1;
    OA_CHECK(suppress() == 7);

    prepare();
    world().order.state = 2;
    world().order.extra = 105;
    world().pool[1].cell[0] = 9;
    world().blocked = 1;
    seed(one, two, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().circles == 0);

    const int32_t band[] = {30, 30, 11, 3, 6};
    const uint32_t band_wants[] = {0, 0, 0, 1, 2};
    prepare();
    world().order.state = 2;
    world().order.extra = 2;
    world().range = 90;
    world().minimum = 0;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 90);
    world().order.pos_x = 0;
    world().order.pos_z = 0;
    seed(band, band_wants, 5);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().order.extra == 3);
    OA_CHECK(world().circle_radius == 90);
    OA_CHECK(world().sleep_ticks == 5);

    prepare();
    world().order.state = 2;
    world().order.extra = 2;
    world().range = 90;
    world().minimum = 0;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 91);
    world().order.pos_x = 0;
    world().order.pos_z = 0;
    seed(band, band_wants, 5);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().order.extra == 2);

    const int32_t on_band[] = {26, 26, 10};
    const uint32_t on_wants[] = {15, 15, 0};
    prepare();
    world().order.state = 2;
    world().order.extra = 2;
    world().range = 90;
    world().minimum = 10;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 0);
    seed(on_band, on_wants, 3);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().ring_outer == 60);
    OA_CHECK(world().ring_inner == 10);

    const int32_t off_band[] = {26, 26, 10};
    const uint32_t off_wants[] = {16, 15, 0};
    prepare();
    world().order.state = 2;
    world().order.extra = 2;
    world().range = 90;
    world().minimum = 10;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 0);
    seed(off_band, off_wants, 3);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().ring_outer == 64);
    OA_CHECK(world().ring_inner == 10);

    const int32_t under_span[] = {24, 24, 9};
    const uint32_t under_wants[] = {23, 23, 0};
    prepare();
    world().order.state = 2;
    world().order.extra = 2;
    world().range = 84;
    world().minimum = 10;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 0);
    seed(under_span, under_wants, 3);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().ring_outer == 84);
    OA_CHECK(world().ring_inner == 10);

    const int32_t over_span[] = {25, 25, 9};
    const uint32_t over_wants[] = {24, 24, 0};
    prepare();
    world().order.state = 2;
    world().order.extra = 2;
    world().range = 85;
    world().minimum = 10;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 0);
    seed(over_span, over_wants, 3);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().ring_outer == 60);
    OA_CHECK(world().ring_inner == 10);

    const int32_t quarter[] = {30, 3, 6};
    const uint32_t quarter_wants[] = {0, 1, 1};
    prepare();
    world().order.state = 2;
    world().order.extra = 3;
    world().range = 120;
    world().minimum = 0;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 10);
    seed(quarter, quarter_wants, 3);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().circle_radius == 30);
    OA_CHECK(world().order.extra == 4);

    const int32_t gap_eq[] = {50};
    const uint32_t gap_eq_wants[] = {0};
    prepare();
    world().order.state = 2;
    world().order.extra = 3;
    world().range = 210;
    world().minimum = 10;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 0);
    seed(gap_eq, gap_eq_wants, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().ring_outer == 60);
    OA_CHECK(world().ring_inner == 10);

    const int32_t gap_under[] = {50};
    const uint32_t gap_under_wants[] = {1};
    prepare();
    world().order.state = 2;
    world().order.extra = 3;
    world().range = 210;
    world().minimum = 10;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 0);
    seed(gap_under, gap_under_wants, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().ring_outer == 110);
    OA_CHECK(world().ring_inner == 10);

    const int32_t just_under[] = {24};
    const uint32_t just_under_wants[] = {0};
    prepare();
    world().order.state = 2;
    world().order.extra = 3;
    world().range = 139;
    world().minimum = 40;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 0);
    seed(just_under, just_under_wants, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().ring_outer == 139);
    OA_CHECK(world().ring_inner == 40);

    const int32_t at_hundred[] = {25};
    const uint32_t at_hundred_wants[] = {0};
    prepare();
    world().order.state = 2;
    world().order.extra = 3;
    world().range = 180;
    world().minimum = 80;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 0);
    seed(at_hundred, at_hundred_wants, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().ring_outer == 130);
    OA_CHECK(world().ring_inner == 80);
}

void test_suppress_flank_and_phase1() {
    const int32_t flank_bounds[] = {0x5555, 2, 8, 6};
    const uint32_t flank_wants[] = {10, 0, 0, 4};
    prepare();
    world().order.state = 2;
    world().order.extra = 4;
    world().range = 20;
    world().minimum = 4;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    world().attacker.pos_x = 0;
    world().attacker.pos_z = 0;
    world().pool[1].pos_x = fixed(4);
    world().pool[1].pos_y = 11;
    world().pool[1].pos_z = 0;
    seed(flank_bounds, flank_wants, 4);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().order.marks == 0x10000000u);
    OA_CHECK(world().order.extra == 5);
    OA_CHECK(world().circle_radius == 0x10);
    OA_CHECK(world().circle_at.x == 130144);
    OA_CHECK(world().circle_at.y == 11);
    OA_CHECK(world().circle_at.z == -226496);
    OA_CHECK(world().order.pieces == 0x700);
    OA_CHECK(world().sleep_ticks == 7);

    prepare();
    world().order.state = 1;
    world().order.extra = 20;
    world().blocked = 0;
    world().hit = 1;
    world().aimed = &world().pool[1];
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().replaced == 1);
    OA_CHECK(world().replace_value == 0);
    OA_CHECK(world().cleared == 0);
    OA_CHECK(world().assigned == 1);
    OA_CHECK(world().order.pieces == 0x1f40068);
    OA_CHECK(world().order.extra == 20);

    prepare();
    world().order.state = 1;
    world().blocked = 0;
    world().hit = 1;
    world().aimed = &world().neighbour;
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().cleared == 1);
    OA_CHECK(world().clear_which == 0);

    const int32_t shed[] = {2, 4, 2};
    const uint32_t shed_wants[] = {0, 2, 0};
    prepare();
    world().order.state = 1;
    world().order.extra = 103;
    world().blocked = 1;
    seed(shed, shed_wants, 3);
    OA_CHECK(suppress_events(0x1000000) == 1);
    OA_CHECK(world().order.extra == 1101);
    OA_CHECK(world().replaced == 0);

    const int32_t bump[] = {2};
    const uint32_t bump_wants[] = {1};
    prepare();
    world().order.state = 1;
    world().order.extra = 104;
    world().blocked = 1;
    seed(bump, bump_wants, 1);
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().order.extra == 1104);

    prepare();
    world().order.state = 1;
    world().order.extra = 102;
    world().blocked = 1;
    seed(bump, bump_wants, 1);
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().order.extra == 1103);

    prepare();
    world().order.state = 2;
    world().order.extra = 150;
    world().attacker.flags |= k_move;
    world().nearby = &world().neighbour;
    match_cells();
    const int32_t builder[] = {51};
    const uint32_t builder_wants[] = {1};
    seed(builder, builder_wants, 1);
    OA_CHECK(suppress() == 4);
    OA_CHECK(world().order.state == 0);
    OA_CHECK(world().rebound == 1);
    OA_CHECK(world().rebound_at == &world().neighbour);

    prepare();
    world().order.state = 2;
    world().order.pos_x = 1;
    world().order.pos_y = 1;
    world().order.pos_z = 1;
    world().attacker.pos_x = 1;
    world().attacker.pos_y = 1;
    world().attacker.pos_z = 1;
    world().pool[1].pos_x = 9;
    world().pool[1].pos_y = 8;
    world().pool[1].pos_z = 7;
    world().pool[1].cell[0] = 4;
    world().pool[1].cell[1] = 4;
    world().order.extra = 6;
    world().blocked = 1;
    OA_CHECK(suppress() == 7);
    OA_CHECK(world().order.pos_x == 9);
    OA_CHECK(world().order.pos_y == 8);
    OA_CHECK(world().order.pos_z == 7);
    OA_CHECK((world().order.marks & 0x10000000u) == 0);
}

void test_chase_gate_and_formation() {
    prepare();
    world().behavior_default = 1;
    world().attacker.motion = 0;
    OA_CHECK(chase() == 7);
    OA_CHECK(world().method_n == 0);

    prepare();
    world().behavior_default = 1;
    world().defs[1].trait_flags = k_can_fly;
    OA_CHECK(chase() == 7);

    prepare();
    world().behavior_default = 1;
    world().attacker.flags = k_alive | k_select;
    OA_CHECK(chase() == 7);

    prepare();
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed;
    world().attacker.motion = 1;
    world().answers[0] = 0;
    world().answer_n = 1;
    world().script_byte = 6;
    OA_CHECK(chase() == 0);
    OA_CHECK(std::strcmp(world().scripts[0], "Attack_Chase") == 0);
    OA_CHECK(world().applied == 6);

    prepare();
    world().behavior_default = 1;
    world().defs[1].weapon_1 = 0;
    OA_CHECK(chase() == 7);

    prepare();
    world().behavior_default = 0;
    OA_CHECK(chase() == 5);

    prepare();
    world().behavior_default = 1;
    place(3, 4);
    world().order.limit = 5;
    OA_CHECK(chase() == 5);
    prepare();
    world().behavior_default = 1;
    place(3, 4);
    world().order.limit = 6;
    OA_CHECK(chase() == 1);

    prepare();
    world().behavior_default = 1;
    world().pool[1].flags = k_alive | 2u;
    OA_CHECK(chase() == 5);
    OA_CHECK(world().damage_n == 0);

    prepare();
    world().behavior_default = 1;
    world().damage_result = 0;
    OA_CHECK(chase() == 5);

    prepare();
    world().behavior_default = 1;
    world().span_result = 1;
    world().script_byte = 3;
    OA_CHECK(chase() == 0);
    OA_CHECK(world().span_limit == 5);
    OA_CHECK(world().draft.leash == -4);

    const int32_t roll[] = {2};
    const uint32_t roll_wants[] = {0};
    prepare();
    world().behavior_default = 1;
    world().span_result = 1;
    world().order.marks = 0x08000000u;
    seed(roll, roll_wants, 1);
    OA_CHECK(chase() == 8);
    OA_CHECK(world().left == 1);

    const int32_t clear[] = {0x19};
    const uint32_t clear_wants[] = {0};
    prepare();
    world().behavior_default = 1;
    world().order.marks = 0x08000000u;
    seed(clear, clear_wants, 1);
    OA_CHECK(chase() == 1);
    OA_CHECK(world().order.marks == 0);

    prepare();
    world().behavior_default = 1;
    OA_CHECK(chase_events(0x28) == 5);
    prepare();
    world().behavior_default = 1;
    world().pool[1].activity = 4;
    OA_CHECK(chase() == 5);
}

void test_chase_phases() {
    prepare();
    // The same target can be addressed by a packed link into a match pool.
    world().order.target = 1 + sizeof(KingdomsUnit);
    world().env.hooks.context = &world();
    world().env.hooks.target_unit = [](void* owner, uint32_t link) {
        OA_CHECK(owner == &world());
        OA_CHECK(link == 1 + sizeof(KingdomsUnit));
        return &static_cast<World*>(owner)->pool[1];
    };
    world().behavior_default = 1;
    world().hit = 1;
    world().pool[1].pos_x = 4;
    world().pool[1].pos_y = 5;
    world().pool[1].pos_z = 6;
    OA_CHECK(chase() == 1);
    OA_CHECK(world().cleared == 1);
    OA_CHECK(world().assigned == 1);
    OA_CHECK(world().replaced == 1);
    OA_CHECK(world().circles == 0);
    OA_CHECK(world().order.pos_x == 4);
    OA_CHECK(world().order.pos_y == 5);
    OA_CHECK(world().order.pos_z == 6);

    prepare();
    world().behavior_default = 1;
    world().hit = 0;
    world().pool[1].motion = 1;
    world().pool[1].pos_x = 4;
    OA_CHECK(chase() == 1);
    OA_CHECK(world().circles == 1);
    OA_CHECK(world().circle_radius == 0);
    OA_CHECK(world().circle_at.x == 4);
    OA_CHECK(world().replaced == 0);

    prepare();
    world().behavior_default = 1;
    world().hit = 0;
    world().pool[1].motion = 0;
    world().pool[1].cell[0] = 3;
    world().pool[1].cell[1] = 5;
    world().pool[1].footprint_x = 2;
    world().pool[1].footprint_z = 4;
    OA_CHECK(chase() == 1);
    OA_CHECK(world().rects == 1);
    OA_CHECK(world().rect_cell == 0x00050003u);
    OA_CHECK(world().rect_foot == 0x00040002u);

    prepare();
    world().behavior_default = 1;
    world().order.state = 1;
    world().hit = 1;
    world().attacker.footprint_x = 1;
    world().pool[1].footprint_x = 5;
    match_cells();
    world().attacker.cell[0] = world().pool[1].cell[0];
    world().attacker.cell[1] = world().pool[1].cell[1];
    world().defs[1].speed_byte = 0;
    OA_CHECK(chase() == 1);
    OA_CHECK(world().order.pieces == 0x140068u);
    OA_CHECK(world().circles == 0);
    OA_CHECK(world().sleep_ticks == 1);

    prepare();
    world().behavior_default = 1;
    world().order.state = 1;
    world().hit = 0;
    world().attacker.footprint_x = 2;
    world().pool[1].footprint_x = 2;
    match_cells();
    world().attacker.cell[0] = static_cast<int16_t>(world().pool[1].cell[0] + 5);
    world().attacker.cell[1] = world().pool[1].cell[1];
    const int32_t far[] = {5, 5};
    const uint32_t far_wants[] = {1, 2};
    seed(far, far_wants, 2);
    OA_CHECK(chase() == 1);
    OA_CHECK(world().order.pieces == 0x40068u);
    OA_CHECK(world().sleep_ticks == 7);

    const int32_t quick[] = {8, 6, 6};
    const uint32_t quick_wants[] = {4, 0, 2};
    prepare();
    world().behavior_default = 1;
    world().order.state = 1;
    world().attacker.footprint_x = 2;
    world().pool[1].footprint_x = 2;
    match_cells();
    world().attacker.cell[0] = world().pool[1].cell[0];
    world().attacker.cell[1] = world().pool[1].cell[1];
    world().defs[1].speed_byte = 8;
    seed(quick, quick_wants, 3);
    OA_CHECK(chase() == 1);
    OA_CHECK(world().sleep_ticks == 5);

    const int32_t again[] = {8, 6, 8};
    const uint32_t again_wants[] = {0, 0, 7};
    prepare();
    world().behavior_default = 1;
    world().order.state = 1;
    world().attacker.footprint_x = 2;
    world().pool[1].footprint_x = 2;
    match_cells();
    world().attacker.cell[0] = world().pool[1].cell[0];
    world().attacker.cell[1] = world().pool[1].cell[1];
    world().defs[1].speed_byte = 8;
    seed(again, again_wants, 3);
    OA_CHECK(chase() == 1);
    OA_CHECK(world().sleep_ticks == 4);

    prepare();
    world().behavior_default = 1;
    world().order.state = 1;
    world().order.pos_x = 1;
    world().pool[1].pos_x = 20;
    world().pool[1].pos_y = 21;
    world().pool[1].pos_z = 22;
    world().pool[1].cell[0] = 6;
    world().pool[1].cell[1] = 6;
    world().defs[1].speed_byte = 0;
    OA_CHECK(chase() == 1);
    OA_CHECK(world().circles == 1);
    OA_CHECK(world().circle_radius == 0);
    OA_CHECK(world().order.marks == 0x10000000u);
    OA_CHECK(world().order.pos_x == 20);
    OA_CHECK(world().order.pos_z == 22);

    prepare();
    world().behavior_default = 1;
    world().order.state = 3;
    OA_CHECK(chase() == 7);
}

void test_chase_heading() {
    prepare();
    world().behavior_default = 1;
    world().order.state = 2;
    world().order.extra = 0;
    world().hit = 0;
    OA_CHECK(chase() == 4);
    OA_CHECK(world().order.state == 1);
    OA_CHECK(world().replaced == 0);
    OA_CHECK(world().nearby_n == 0);

    const int32_t retarget[] = {2, 0xa};
    const uint32_t retarget_wants[] = {0, 0};
    prepare();
    world().behavior_default = 1;
    world().order.state = 2;
    world().order.extra = 4;
    world().hit = 0;
    world().attacker.flags |= k_move;
    world().nearby = &world().neighbour;
    world().order.limit = 0;
    seed(retarget, retarget_wants, 2);
    OA_CHECK(chase() == 4);
    OA_CHECK(world().order.state == 0);
    OA_CHECK(world().order.marks == 0x10000000u);
    OA_CHECK(world().rebound_at == &world().neighbour);

    prepare();
    world().behavior_default = 1;
    world().order.state = 2;
    world().order.extra = 4;
    world().hit = 0;
    world().attacker.flags |= k_move;
    world().neighbour.pos_x = fixed(3);
    world().neighbour.pos_z = fixed(4);
    world().nearby = &world().neighbour;
    world().order.limit = 5;
    seed(retarget, retarget_wants, 2);
    OA_CHECK(chase() == 4);
    OA_CHECK(world().order.state == 1);
    OA_CHECK(world().rebound == 0);

    prepare();
    world().behavior_default = 1;
    world().order.state = 2;
    world().order.extra = 0;
    world().hit = 1;
    world().attacker.pos_x = 0;
    world().attacker.pos_z = 0;
    world().pool[1].pos_x = fixed(4);
    world().pool[1].pos_z = 0;
    world().pool[1].motion = 1;
    world().motion_open = true;
    const uint16_t heading = direction(fixed(4), 0);
    world().pool[1].heading = heading;
    OA_CHECK(chase() == 4);
    OA_CHECK(world().replaced == 1);

    prepare();
    world().behavior_default = 1;
    world().order.state = 2;
    world().order.extra = 0;
    world().hit = 1;
    world().attacker.pos_x = 724864;
    world().attacker.pos_z = 355519;
    world().pool[1].pos_x = 266112;
    world().pool[1].pos_z = 748735;
    world().pool[1].motion = 1;
    world().pool[1].heading = 0x1cdf;
    world().pool[1].flags = k_alive | 1u;
    world().motion_open = true;
    constexpr int32_t stepped_cell_x = 1;
    constexpr int32_t stepped_cell_z = 0;
    world().plots[8 * stepped_cell_z + stepped_cell_x].ground_unit = 1;
    OA_CHECK(chase() == 4);
    OA_CHECK(world().replaced == 1);
    OA_CHECK(world().order.state == 1);

    prepare();
    world().behavior_default = 1;
    world().order.state = 2;
    world().hit = 1;
    world().attacker.pos_x = 0;
    world().pool[1].pos_x = fixed(4);
    world().pool[1].motion = 1;
    world().motion_open = true;
    world().pool[1].heading = static_cast<uint16_t>(direction(fixed(4), 0) + 0x4000);
    OA_CHECK(chase() == 4);
    OA_CHECK(world().replaced == 0);

    prepare();
    world().behavior_default = 1;
    world().order.state = 2;
    world().hit = 1;
    world().pool[1].pos_x = fixed(4);
    world().pool[1].motion = 1;
    world().motion_open = false;
    OA_CHECK(chase() == 4);
    OA_CHECK(world().replaced == 0);
}

void test_follow_gate_and_hold() {
    prepare();
    world().attacker.weapons[0].weapon = 1;
    world().order.count = 9;
    world().behavior_default = 1;
    OA_CHECK(follow_events(0x40000) == 5);
    OA_CHECK(world().span_n == 0);
    OA_CHECK(world().method_n == 0);

    prepare();
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed;
    world().attacker.weapons[0].weapon = 1;
    world().order.count = 9;
    world().behavior_default = 1;
    OA_CHECK(follow_events(0x40000) == 5);
    OA_CHECK(world().selected_n == 1);
    OA_CHECK(world().method_n == 0);
    OA_CHECK(world().span_n == 0);

    prepare();
    world().span_result = 1;
    world().script_byte = 2;
    world().order.extra = 20;
    OA_CHECK(follow() == 0);
    OA_CHECK(world().span_mode == 1);
    OA_CHECK(world().span_limit == 4);
    OA_CHECK(world().draft.leash == -3);
    OA_CHECK(world().draft.counter == 0);

    prepare();
    world().span_result = 1;
    world().order.extra = 100;
    world().order.limit = 1;
    OA_CHECK(follow() == 0);
    OA_CHECK(world().draft.counter == 0);
    OA_CHECK(world().draft.leash == -3);

    prepare();
    world().span_result = 1;
    world().order.extra = 150;
    world().order.limit = 0;
    OA_CHECK(follow() == 0);
    OA_CHECK(world().draft.counter == 0);
    OA_CHECK(world().draft.leash == -3);

    prepare();
    world().span_result = 1;
    world().order.extra = 150;
    world().order.limit = 5;
    OA_CHECK(follow() == 0);
    OA_CHECK(world().draft.counter == 0);
    OA_CHECK(world().draft.leash == -3);

    const int32_t give[] = {3};
    const uint32_t give_wants[] = {0};
    prepare();
    world().span_result = 1;
    world().order.marks = 0x08000000u;
    seed(give, give_wants, 1);
    OA_CHECK(follow() == 8);

    const int32_t clear[] = {0xf};
    const uint32_t clear_wants[] = {0};
    prepare();
    world().order.marks = 0x08000000u;
    world().defs[1].trait_flags = k_can_fly;
    seed(clear, clear_wants, 1);
    OA_CHECK(follow() == 8);
    OA_CHECK(world().order.marks == 0);

    prepare();
    world().order.state = 0;
    world().defs[1].trait_flags = k_can_fly;
    OA_CHECK(follow() == 8);

    prepare();
    world().order.state = 0;
    world().range = 9;
    world().minimum = 4;
    OA_CHECK(follow() == 1);
    OA_CHECK(world().order.extra == 5);

    prepare();
    world().order.state = 5;
    OA_CHECK(follow() == 7);

    prepare();
    world().order.state = 1;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().plots[0].feature = 2;
    world().features[2].flags = k_blocking | k_decays;
    OA_CHECK(follow() == 1);
    OA_CHECK(world().order.limit == 1);
    OA_CHECK(world().order.pieces == 0x740);
    OA_CHECK(world().rects == 1);
    OA_CHECK(world().rect_cell == 0x00020001u);
    OA_CHECK(world().rect_foot == 0x00030004u);

    prepare();
    world().order.state = 1;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().order.pos_x = 0x00500000;
    world().order.pos_z = 0x00300000;
    world().plots[8 * 3 + 5].feature = 2;
    world().features[2].flags = k_blocking | k_decays;
    world().feature_writes = false;
    OA_CHECK(follow() == 1);
    OA_CHECK(world().rects == 1);
    OA_CHECK(world().rect_cell == 0x00030005u);
    OA_CHECK(world().rect_foot == 0x00010001u);
    OA_CHECK(world().order.limit == 1);
    OA_CHECK(world().order.pieces == 0x740);

    prepare();
    world().order.state = 1;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().plots[0].feature = 2;
    world().features[2].flags = k_blocking;
    world().order.limit = 1;
    OA_CHECK(follow() == 5);

    prepare();
    world().order.state = 1;
    world().plots[0].feature = 2;
    world().features[2].flags = k_blocking | k_decays;
    OA_CHECK(follow() == 1);
    OA_CHECK(world().order.limit == 1);
    OA_CHECK(world().rects == 0);

    prepare();
    world().order.state = 1;
    world().order.limit = 0;
    OA_CHECK(follow() == 1);

    prepare();
    world().order.state = 1;
    world().order.limit = 1;
    world().plots[0].feature = 0xffff;
    OA_CHECK(follow() == 5);

    prepare();
    world().order.state = 1;
    world().order.limit = 1;
    world().plots[0].feature = 0xfffa;
    OA_CHECK(follow() == 5);

    prepare();
    world().order.state = 1;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().game.feature_def_count = 0;
    world().game.map_tiles_x = 1;
    world().order.pos_z = 1 << 20;
    world().plots[0].feature = 2;
    world().plots[1].feature = 0xfffe;
    world().plots[1].back_z = 0;
    world().plots[1].back_x = 1;
    world().features[2].flags = k_blocking | k_decays;
    OA_CHECK(follow() == 1);
    OA_CHECK(world().order.limit == 1);
}

void test_follow_step_and_aim() {
    prepare();
    world().order.state = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 0;
    OA_CHECK(follow() == 1);
    OA_CHECK(world().accepts_i == 0);

    prepare();
    world().order.state = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    OA_CHECK(follow_events(0x40) == 0);
    OA_CHECK(world().sleep_ticks == 1);

    prepare();
    world().order.state = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    OA_CHECK(follow() == 9);

    prepare();
    world().order.state = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().order.pos_x = 1000;
    world().order.pos_y = 50;
    world().order.pos_z = 2000;
    world().attacker.pos_x = 0;
    world().attacker.pos_z = 0;
    world().accept_seq[0] = 1;
    world().accept_n = 1;
    OA_CHECK(follow_events(0x100) == 1);
    OA_CHECK(world().order.pos_x == 1000);

    prepare();
    world().order.state = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().order.pos_x = 3000;
    world().order.pos_y = 50;
    world().order.pos_z = -4000;
    world().attacker.pos_x = 10;
    world().attacker.pos_z = 20;
    world().accept_n = 0;
    OA_CHECK(follow_events(0x100) == 8);
    CellPoint here{3000, 50, -4000};
    for (int step = 0; step < 100; ++step) {
        const uint16_t heading = direction(here.x - 10, here.z - 20);
        here.x += -sine_scaled(heading, 0x80000);
        here.z += -cosine_scaled(heading, 0x80000);
    }
    OA_CHECK(world().order.pos_x == here.x);
    OA_CHECK(world().order.pos_y == 50);
    OA_CHECK(world().order.pos_z == here.z);
    OA_CHECK(world().accepts_i == 101);

    prepare();
    world().order.state = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().order.pos_x = 3000;
    world().order.pos_z = -4000;
    world().accept_seq[0] = 0;
    world().accept_seq[1] = 1;
    world().accept_n = 2;
    OA_CHECK(follow_events(0x100) == 1);
    const uint16_t one_step = direction(3000 - 0, -4000 - 0);
    OA_CHECK(world().order.pos_x == 3000 + -sine_scaled(one_step, 0x80000));
    OA_CHECK(world().order.pos_z == -4000 + -cosine_scaled(one_step, 0x80000));

    prepare();
    world().order.state = 3;
    world().attacker.weapons[0].weapon = 1;
    world().attacker.weapons[1].weapon = 1;
    world().behavior_default = 1;
    world().defs[1].trait_flags = k_has_weapons;
    OA_CHECK(follow() == 1);
    OA_CHECK(world().cleared == 1);
    OA_CHECK(world().clear_which == 3);
    OA_CHECK(world().aims == 2);
    OA_CHECK(world().aim_slot[0] == 0);
    OA_CHECK(world().aim_slot[1] == 1);
    OA_CHECK(world().order.pieces == 0x150040);

    prepare();
    world().order.state = 3;
    world().attacker.weapons[0].weapon = 1;
    world().attacker.weapons[1].weapon = 1;
    world().attacker.flags = k_alive | k_armed;
    world().defs[1].trait_flags = k_has_weapons;
    world().answers[0] = 0;
    world().answers[1] = 1;
    world().answer_n = 2;
    OA_CHECK(follow() == 1);
    OA_CHECK(world().aims == 1);
    OA_CHECK(world().aim_slot[0] == 0);
}

void test_follow_phase4() {
    prepare();
    world().order.state = 4;
    world().order.limit = 0;
    OA_CHECK(follow_events(0x10000) == 6);
    OA_CHECK(world().order.state == 3);
    OA_CHECK(world().busy_n == 0);

    prepare();
    world().order.state = 4;
    world().order.limit = 1;
    world().plots[0].feature = 0xffff;
    OA_CHECK(follow_events(0x10000) == 5);

    prepare();
    world().order.state = 4;
    world().order.limit = 1;
    world().plots[0].feature = 2;
    world().features[2].flags = k_blocking | k_decays;
    OA_CHECK(follow_events(0x10000) == 4);
    OA_CHECK(world().order.state == 3);
    OA_CHECK(world().sleep_ticks == 1);

    prepare();
    world().order.state = 4;
    OA_CHECK(follow_events(0x40) == 0);
    OA_CHECK(world().sleep_ticks == 1);
    OA_CHECK(world().busy_n == 0);

    prepare();
    world().order.state = 4;
    world().attacker.motion = 0;
    OA_CHECK(follow() == 9);
    OA_CHECK(world().busy_which == 3);

    prepare();
    world().order.state = 4;
    world().range = 10;
    world().minimum = 0;
    world().order.extra = 1;
    OA_CHECK(follow() == 9);
    OA_CHECK(world().circles == 0);

    const int32_t spread[] = {10};
    const uint32_t spread_wants[] = {4};
    prepare();
    world().order.state = 4;
    world().range = 30;
    world().minimum = 0;
    world().order.extra = 12;
    world().order.pos_x = 3;
    world().order.pos_y = 4;
    world().order.pos_z = 5;
    seed(spread, spread_wants, 1);
    OA_CHECK(follow() == 4);
    OA_CHECK(world().circle_radius == 12);
    OA_CHECK(world().circle_at.x == 3);
    OA_CHECK(world().circle_at.y == 4);
    OA_CHECK(world().order.extra == 8);
    OA_CHECK(world().order.pieces == 0x700);
    OA_CHECK(world().order.state == 3);

    const int32_t sixth[] = {4};
    const uint32_t sixth_wants[] = {3};
    prepare();
    world().order.state = 4;
    world().range = 30;
    world().minimum = 6;
    world().order.extra = 15;
    seed(sixth, sixth_wants, 1);
    OA_CHECK(follow() == 4);
    OA_CHECK(world().ring_outer == 21);
    OA_CHECK(world().ring_inner == 9);
    OA_CHECK(world().order.extra == 7);
    OA_CHECK(world().order.state == 3);

    prepare();
    world().order.state = 4;
    world().range = 5;
    world().minimum = 0;
    world().order.extra = 2;
    OA_CHECK(follow() == 9);
    OA_CHECK(world().circles == 0);
}

void test_distance_weapon_and_mark() {
    // Both axes are 7. Adding either mark instead of subtracting reaches 14, past the leash of 12.
    prepare();
    place(10, 10);
    world().order.mark_x = 3;
    world().order.mark_z = 3;
    world().order.limit = 12;
    world().order.count = 1;
    world().defs[1].weapon_2 = 1;
    OA_CHECK(suppress() == 1);

    // Distance 9 is inside the outer radius of 12.
    // Adding either aim coordinate reaches 14 and skips the step.
    const int32_t band[] = {10, 10, 3, 3};
    const uint32_t band_wants[] = {9, 9, 0, 1};
    prepare();
    world().order.state = 2;
    world().order.extra = 1002;
    place(10, 10);
    world().order.pos_x = fixed(3);
    world().order.pos_y = 0;
    world().order.pos_z = fixed(3);
    match_cells();
    world().range = 30;
    world().minimum = 0;
    seed(band, band_wants, 4);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().order.extra == 3);
    OA_CHECK(world().order.pieces == 0x700);
    OA_CHECK(world().circle_radius == 12);

    prepare();
    world().order.count = 1;
    world().defs[1].weapon_1 = 0;
    world().defs[1].weapon_2 = 1;
    OA_CHECK(suppress() == 1);

    prepare();
    world().order.count = 2;
    world().defs[1].weapon_1 = 0;
    world().defs[1].weapon_2 = 0;
    world().defs[1].weapon_3 = 1;
    OA_CHECK(suppress() == 1);

    // Only the aim's x is off the unit, so the dirty mark depends on that one difference.
    prepare();
    world().order.state = 2;
    world().order.extra = 0;
    world().order.pos_x = 0x80000;
    world().order.pos_y = 0;
    world().order.pos_z = 0;
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().order.marks == 0x10000000u);

    prepare();
    world().order.state = 0;
    world().range = 10;
    world().minimum = 0;
    OA_CHECK(follow_events(1) == 1);
    OA_CHECK(world().order.extra == 10);
}

} // namespace

int main() {
    test_empty_list();
    test_program_cases();
    test_suppress_rejects();
    test_suppress_special_and_leash();
    test_suppress_formation();
    test_suppress_phase0_and_switch();
    test_suppress_phase2_cases();
    test_suppress_flank_and_phase1();
    test_chase_gate_and_formation();
    test_chase_phases();
    test_chase_heading();
    test_follow_gate_and_hold();
    test_follow_step_and_aim();
    test_follow_phase4();
    test_distance_weapon_and_mark();
    return oa::test::check_exit_status();
}

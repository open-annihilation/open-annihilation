// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Suppress, chase, and follow. Each check states the order's result.

#include "oa/kingdoms/sim/orders/chase_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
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
using oa::kingdoms::sim::orders::ChaseOrder;
using oa::kingdoms::sim::orders::FormationDraft;
using oa::kingdoms::sim::orders::WorldPoint;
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
    ChaseOrder order{};
    ChaseOrder formation{};
    ChaseOrder parents[1]{};
    MapPlot plots[2]{};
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
    WorldPoint circle_at{};
    int32_t circle_radius = -1;
    int rings = 0;
    WorldPoint ring_at{};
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
    int32_t reached = 0;
    int32_t reach_dx = 0;
    int32_t reach_dz = 0;
    const MapPlot* world_plot = nullptr;
    const MapPlot* cell_plot = nullptr;
    int32_t cell_x = -1000;
    int32_t cell_z = -1000;
    int32_t feature_word = 3;
    uint32_t feature_cell = 0x00020001;
    uint32_t feature_foot = 0x00030004;
    bool motion_open = false;
    int selected_n = 0;
    uint8_t selected = 0;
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

void script_id(uint8_t* slot, const char* name) {
    if (active->script_n < 4)
        active->scripts[active->script_n++] = name;
    *slot = active->script_byte;
}

void apply_script(ChaseOrder& order, uint8_t script) {
    active->applied = script;
    active->applied_n += 1;
    order.script = script;
}

ChaseOrder* make_order(ChaseOrder& slot, const FormationDraft& draft) {
    active->draft = draft;
    slot = {};
    slot.script = draft.script;
    return &slot;
}

void queue_order(KingdomsUnit&, ChaseOrder&) {
    active->queued += 1;
}

void destroy_order(ChaseOrder&) {
    active->destroyed += 1;
}

void sleep_order(ChaseOrder&, int32_t ticks) {
    active->slept += 1;
    active->sleep_ticks = ticks;
}

void replace_bound(ChaseOrder&, int32_t value) {
    active->replaced += 1;
    active->replace_value = value;
}

void circle_goal(ChaseOrder&, const WorldPoint& point, int32_t radius) {
    active->circles += 1;
    active->circle_at = point;
    active->circle_radius = radius;
}

void ring_goal(ChaseOrder&, const WorldPoint& point, int32_t outer, int32_t inner) {
    active->rings += 1;
    active->ring_at = point;
    active->ring_outer = outer;
    active->ring_inner = inner;
}

void rect_goal(ChaseOrder&, uint32_t cell, uint32_t footprint) {
    active->rects += 1;
    active->rect_cell = cell;
    active->rect_foot = footprint;
}

uint8_t selected_weapon(KingdomsUnit&) {
    active->selected_n += 1;
    return active->selected;
}

uint8_t behavior_query(const KingdomsWeapon&, uint32_t method) {
    if (active->method_n < 8)
        active->methods[active->method_n++] = method;
    if (active->answer_i < active->answer_n)
        return active->answers[active->answer_i++];
    return active->behavior_default;
}

int32_t damage_accepts(const KingdomsWeapon&, KingdomsUnit&) {
    active->damage_n += 1;
    return active->damage_result;
}

int32_t within_span(KingdomsUnit&, int32_t mode, int32_t limit) {
    active->span_n += 1;
    active->span_mode = mode;
    active->span_limit = limit;
    return active->span_result;
}

void leave_squad(KingdomsUnit&) {
    active->left += 1;
}

int32_t weapon_range(KingdomsUnit&, int32_t) {
    return active->range;
}

int32_t weapon_min_range(KingdomsUnit&, int32_t) {
    return active->minimum;
}

int32_t can_hit(KingdomsUnit&, KingdomsUnit&, int32_t) {
    return active->hit;
}

int32_t inside_min_range(KingdomsUnit&, KingdomsUnit&, int32_t) {
    return active->blocked;
}

int32_t accepts_point(KingdomsUnit&, const WorldPoint&, int32_t) {
    const int32_t value =
        active->accepts_i < active->accept_n ? active->accept_seq[active->accepts_i] : 0;
    active->accepts_i += 1;
    return value;
}

void aim_ground(KingdomsUnit&, const WorldPoint&, int32_t slot) {
    if (active->aims < 4)
        active->aim_slot[active->aims] = slot;
    active->aims += 1;
}

void assign_target(KingdomsUnit&, KingdomsUnit&, int32_t) {
    active->assigned += 1;
}

KingdomsUnit* weapon_target(KingdomsUnit&, int32_t) {
    return active->aimed;
}

void set_busy(KingdomsUnit&, int32_t which) {
    active->busy_n += 1;
    active->busy_which = which;
}

void clear_busy(KingdomsUnit&, int32_t which) {
    active->cleared += 1;
    active->clear_which = which;
}

KingdomsUnit* nearby_builder(KingdomsUnit&) {
    active->nearby_n += 1;
    return active->nearby;
}

void rebind(ChaseOrder&, KingdomsUnit* unit) {
    active->rebound += 1;
    active->rebound_at = unit;
}

int32_t reach(int32_t dx, int32_t dz) {
    active->reach_dx = dx;
    active->reach_dz = dz;
    return active->reached;
}

const MapPlot* plot_at_world(const WorldPoint&) {
    return active->world_plot;
}

const MapPlot* plot_at_cell(int32_t x, int32_t z) {
    active->cell_x = x;
    active->cell_z = z;
    return active->cell_plot;
}

int32_t feature_cell(const WorldPoint&, uint32_t& cell, uint32_t& footprint) {
    cell = active->feature_cell;
    footprint = active->feature_foot;
    return active->feature_word;
}

bool movement_open(const KingdomsUnit&) {
    return active->motion_open;
}

void prepare() {
    World& w = world();
    w = {};
    active = &w;
    w.env.hooks.script_id_of = script_id;
    w.env.hooks.apply_script = apply_script;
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
    w.env.hooks.reach = reach;
    w.env.hooks.plot_at_world = plot_at_world;
    w.env.hooks.plot_at_cell = plot_at_cell;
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
    w.order.phase = 0;
    w.damage_result = 1;
    w.game.feature_def_count = 8;
    w.game.map_tiles_x = 4;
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
    w.pool[1].cell[0] = snap_cell(w.order.aim_x, w.pool[1].footprint_x);
    w.pool[1].cell[1] = snap_cell(w.order.aim_z, w.pool[1].footprint_z);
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

void test_empty_list() {
    OA_CHECK(chase_orders_not_implemented.size() == 0);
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
    world().order.phase = 0;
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
    OA_CHECK(suppress() == 1);

    prepare();
    place(3, 4);
    world().order.leash = 5;
    OA_CHECK(suppress() == 5);
    prepare();
    place(3, 4);
    world().order.leash = 6;
    OA_CHECK(suppress() == 1);
    prepare();
    place(2, 2);
    world().order.leash = 2;
    OA_CHECK(suppress() == 5);
    prepare();
    place(2, 2);
    world().order.leash = 3;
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
    OA_CHECK(suppress() == 1);

    prepare();
    world().weapons[1].flags = k_no_air;
    world().pool[1].flags = k_alive | 2u;
    OA_CHECK(suppress() == 5);
    prepare();
    world().weapons[1].flags = k_no_air;
    world().pool[1].flags = k_alive | 1u;
    OA_CHECK(suppress() == 1);
}

void test_suppress_formation() {
    prepare();
    world().span_result = 1;
    world().script_byte = 4;
    world().order.approach = 50;
    world().order.leash = 3;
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
    world().order.approach = 100;
    world().order.leash = 3;
    OA_CHECK(suppress() == 0);
    OA_CHECK(world().draft.counter == 1);

    prepare();
    world().span_result = 1;
    world().order.approach = 100;
    world().order.leash = 0;
    OA_CHECK(suppress() == 0);
    OA_CHECK(world().draft.counter == -1);

    prepare();
    world().span_result = 1;
    world().order.approach = 99;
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
    world().order.parent = 1;
    world().parents[0].marks = 0x01000000u;
    seed(give_bounds, give_wants, 1);
    OA_CHECK(suppress() == 8);
    OA_CHECK(world().left == 0);

    prepare();
    world().span_result = 1;
    world().order.marks = 0x08000000u;
    world().order.parent = 1;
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
    seed(clear_bounds, clear_wants, 1);
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().order.marks == 0);
}

void test_suppress_phase0_and_switch() {
    prepare();
    world().attacker.pos_x = 9;
    world().attacker.pos_y = 8;
    world().attacker.pos_z = 7;
    world().order.approach = 40;
    world().selected = 2;
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().order.approach == 100);
    OA_CHECK(world().order.aim_x == 9);
    OA_CHECK(world().order.aim_y == 8);
    OA_CHECK(world().order.aim_z == 7);
    OA_CHECK(world().order.weapon_slot == 2);
    OA_CHECK(world().selected_n == 1);

    prepare();
    world().order.approach = 0;
    world().order.weapon_slot = 1;
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().order.approach == 0);
    OA_CHECK(world().order.weapon_slot == 1);
    OA_CHECK(world().selected_n == 0);

    prepare();
    world().defs[1].trait_flags = k_has_weapons;
    world().attacker.flags = k_alive | k_armed;
    world().attacker.motion = 1;
    world().selected = 0;
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().selected_n == 2);

    prepare();
    world().order.phase = 3;
    OA_CHECK(suppress() == 7);
    prepare();
    world().order.phase = 5;
    OA_CHECK(suppress() == 7);
}

void test_suppress_phase2_cases() {
    const int32_t one[] = {6};
    const uint32_t two[] = {2};
    prepare();
    world().order.phase = 2;
    world().order.approach = 1000;
    world().range = 40;
    world().minimum = 0;
    match_cells();
    seed(one, two, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().order.approach == 0);
    OA_CHECK(world().circles == 1);
    OA_CHECK(world().circle_radius == 40);
    OA_CHECK(world().order.wait_mask == 0x700);
    OA_CHECK(world().sleep_ticks == 5);

    prepare();
    world().order.phase = 2;
    world().order.approach = 1000;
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
    world().order.phase = 2;
    world().order.approach = 1005;
    world().order.aim_x = 1;
    world().order.aim_y = 1;
    world().order.aim_z = 1;
    world().attacker.pos_x = 1;
    world().attacker.pos_y = 1;
    world().attacker.pos_z = 1;
    world().pool[1].pos_x = 9;
    match_cells();
    OA_CHECK(suppress_events(0x700) == 4);
    OA_CHECK(world().order.approach == 4);
    OA_CHECK(world().order.phase == 1);
    OA_CHECK(world().sleep_ticks == 1);
    OA_CHECK(world().order.aim_x == 1);

    prepare();
    world().order.phase = 2;
    world().order.approach = 5;
    world().order.aim_x = 1;
    world().pool[1].cell[0] = 9;
    world().pool[1].cell[1] = 9;
    world().blocked = 1;
    seed(one, two, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().circles == 0);
    OA_CHECK(world().rings == 0);
    OA_CHECK(world().order.wait_mask == 0x700);

    prepare();
    world().order.phase = 2;
    world().order.approach = 6;
    world().pool[1].cell[0] = 9;
    world().blocked = 1;
    OA_CHECK(suppress() == 7);
    OA_CHECK(world().slept == 0);

    prepare();
    world().order.phase = 2;
    world().order.approach = 106;
    world().pool[1].cell[0] = 9;
    world().blocked = 1;
    OA_CHECK(suppress() == 7);

    prepare();
    world().order.phase = 2;
    world().order.approach = -1;
    world().pool[1].cell[0] = 9;
    world().blocked = 1;
    OA_CHECK(suppress() == 7);

    prepare();
    world().order.phase = 2;
    world().order.approach = 99;
    world().pool[1].cell[0] = 9;
    world().blocked = 1;
    OA_CHECK(suppress() == 7);

    prepare();
    world().order.phase = 2;
    world().order.approach = 105;
    world().pool[1].cell[0] = 9;
    world().blocked = 1;
    seed(one, two, 1);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().circles == 0);

    const int32_t band[] = {30, 30, 11, 3, 6};
    const uint32_t band_wants[] = {0, 0, 0, 1, 2};
    prepare();
    world().order.phase = 2;
    world().order.approach = 2;
    world().range = 90;
    world().minimum = 0;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 90);
    world().order.aim_x = 0;
    world().order.aim_z = 0;
    seed(band, band_wants, 5);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().order.approach == 3);
    OA_CHECK(world().circle_radius == 90);
    OA_CHECK(world().sleep_ticks == 5);

    prepare();
    world().order.phase = 2;
    world().order.approach = 2;
    world().range = 90;
    world().minimum = 0;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 91);
    world().order.aim_x = 0;
    world().order.aim_z = 0;
    seed(band, band_wants, 5);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().order.approach == 2);

    const int32_t on_band[] = {26, 26, 10};
    const uint32_t on_wants[] = {15, 15, 0};
    prepare();
    world().order.phase = 2;
    world().order.approach = 2;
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
    world().order.phase = 2;
    world().order.approach = 2;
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
    world().order.phase = 2;
    world().order.approach = 2;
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
    world().order.phase = 2;
    world().order.approach = 2;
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
    world().order.phase = 2;
    world().order.approach = 3;
    world().range = 120;
    world().minimum = 0;
    world().blocked = 1;
    world().pool[1].cell[0] = 9;
    place(0, 10);
    seed(quarter, quarter_wants, 3);
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().circle_radius == 30);
    OA_CHECK(world().order.approach == 4);

    const int32_t gap_eq[] = {50};
    const uint32_t gap_eq_wants[] = {0};
    prepare();
    world().order.phase = 2;
    world().order.approach = 3;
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
    world().order.phase = 2;
    world().order.approach = 3;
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
    world().order.phase = 2;
    world().order.approach = 3;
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
    world().order.phase = 2;
    world().order.approach = 3;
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
    const uint32_t flank_wants[] = {0x2aaa, 0, 3, 1};
    prepare();
    world().order.phase = 2;
    world().order.approach = 4;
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
    const uint16_t heading = direction(fixed(4), 0);
    const int32_t along = -sine_scaled(heading, fixed(7));
    const int32_t across = -cosine_scaled(heading, fixed(7));
    OA_CHECK(world().order.marks == 0x10000000u);
    OA_CHECK(world().order.approach == 5);
    OA_CHECK(world().circle_radius == 0x10);
    OA_CHECK(world().circle_at.x == fixed(4) + along);
    OA_CHECK(world().circle_at.y == 11);
    OA_CHECK(world().circle_at.z == across);
    OA_CHECK(world().order.wait_mask == 0x700);
    OA_CHECK(world().sleep_ticks == 4);

    prepare();
    world().order.phase = 1;
    world().order.approach = 20;
    world().blocked = 0;
    world().hit = 1;
    world().aimed = &world().pool[1];
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().replaced == 1);
    OA_CHECK(world().replace_value == 0);
    OA_CHECK(world().cleared == 0);
    OA_CHECK(world().assigned == 1);
    OA_CHECK(world().order.wait_mask == 0x1f40068);
    OA_CHECK(world().order.approach == 20);

    prepare();
    world().order.phase = 1;
    world().blocked = 0;
    world().hit = 1;
    world().aimed = &world().neighbour;
    OA_CHECK(suppress() == 2);
    OA_CHECK(world().cleared == 1);
    OA_CHECK(world().clear_which == 0);

    const int32_t shed[] = {2, 4, 2};
    const uint32_t shed_wants[] = {0, 2, 0};
    prepare();
    world().order.phase = 1;
    world().order.approach = 103;
    world().blocked = 1;
    seed(shed, shed_wants, 3);
    OA_CHECK(suppress_events(0x1000000) == 1);
    OA_CHECK(world().order.approach == 1101);
    OA_CHECK(world().replaced == 0);

    const int32_t bump[] = {2};
    const uint32_t bump_wants[] = {1};
    prepare();
    world().order.phase = 1;
    world().order.approach = 104;
    world().blocked = 1;
    seed(bump, bump_wants, 1);
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().order.approach == 1104);

    prepare();
    world().order.phase = 1;
    world().order.approach = 102;
    world().blocked = 1;
    seed(bump, bump_wants, 1);
    OA_CHECK(suppress() == 1);
    OA_CHECK(world().order.approach == 1103);

    prepare();
    world().order.phase = 2;
    world().order.approach = 150;
    world().attacker.flags |= k_move;
    world().nearby = &world().neighbour;
    match_cells();
    const int32_t builder[] = {51};
    const uint32_t builder_wants[] = {1};
    seed(builder, builder_wants, 1);
    OA_CHECK(suppress() == 4);
    OA_CHECK(world().order.phase == 0);
    OA_CHECK(world().rebound == 1);
    OA_CHECK(world().rebound_at == &world().neighbour);

    prepare();
    world().order.phase = 2;
    world().order.aim_x = 1;
    world().order.aim_y = 1;
    world().order.aim_z = 1;
    world().attacker.pos_x = 1;
    world().attacker.pos_y = 1;
    world().attacker.pos_z = 1;
    world().pool[1].pos_x = 9;
    world().pool[1].pos_y = 8;
    world().pool[1].pos_z = 7;
    world().pool[1].cell[0] = 4;
    world().pool[1].cell[1] = 4;
    world().order.approach = 6;
    world().blocked = 1;
    OA_CHECK(suppress() == 7);
    OA_CHECK(world().order.aim_x == 9);
    OA_CHECK(world().order.aim_y == 8);
    OA_CHECK(world().order.aim_z == 7);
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
    world().order.leash = 5;
    OA_CHECK(chase() == 5);
    prepare();
    world().behavior_default = 1;
    place(3, 4);
    world().order.leash = 6;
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
    OA_CHECK(world().order.aim_x == 4);
    OA_CHECK(world().order.aim_y == 5);
    OA_CHECK(world().order.aim_z == 6);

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
    world().order.phase = 1;
    world().hit = 1;
    match_cells();
    world().attacker.footprint_x = 1;
    world().pool[1].footprint_x = 5;
    world().attacker.cell[0] = 0;
    world().attacker.cell[1] = 0;
    world().pool[1].cell[0] = 0;
    world().pool[1].cell[1] = 0;
    world().reached = 3;
    world().defs[1].speed_byte = 0;
    OA_CHECK(chase() == 1);
    OA_CHECK(world().order.wait_mask == 0x140068u);
    OA_CHECK(world().circles == 0);
    OA_CHECK(world().sleep_ticks == 1);
    OA_CHECK(world().reach_dx == 0);
    OA_CHECK(world().reach_dz == 0);

    prepare();
    world().behavior_default = 1;
    world().order.phase = 1;
    world().hit = 0;
    match_cells();
    world().attacker.footprint_x = 2;
    world().pool[1].footprint_x = 2;
    world().reached = 5;
    const int32_t far[] = {5, 5};
    const uint32_t far_wants[] = {1, 2};
    seed(far, far_wants, 2);
    OA_CHECK(chase() == 1);
    OA_CHECK(world().order.wait_mask == 0x40068u);
    OA_CHECK(world().sleep_ticks == 7);

    const int32_t quick[] = {8, 6, 6};
    const uint32_t quick_wants[] = {4, 0, 2};
    prepare();
    world().behavior_default = 1;
    world().order.phase = 1;
    match_cells();
    world().attacker.footprint_x = 2;
    world().pool[1].footprint_x = 2;
    world().reached = 0;
    world().defs[1].speed_byte = 8;
    seed(quick, quick_wants, 3);
    OA_CHECK(chase() == 1);
    OA_CHECK(world().sleep_ticks == 5);

    const int32_t again[] = {8, 6, 8};
    const uint32_t again_wants[] = {0, 0, 7};
    prepare();
    world().behavior_default = 1;
    world().order.phase = 1;
    match_cells();
    world().attacker.footprint_x = 2;
    world().pool[1].footprint_x = 2;
    world().reached = 0;
    world().defs[1].speed_byte = 8;
    seed(again, again_wants, 3);
    OA_CHECK(chase() == 1);
    OA_CHECK(world().sleep_ticks == 4);

    prepare();
    world().behavior_default = 1;
    world().order.phase = 1;
    world().order.aim_x = 1;
    world().pool[1].pos_x = 20;
    world().pool[1].pos_y = 21;
    world().pool[1].pos_z = 22;
    world().pool[1].cell[0] = 6;
    world().pool[1].cell[1] = 6;
    world().reached = 0;
    world().defs[1].speed_byte = 0;
    OA_CHECK(chase() == 1);
    OA_CHECK(world().circles == 1);
    OA_CHECK(world().circle_radius == 0);
    OA_CHECK(world().order.marks == 0x10000000u);
    OA_CHECK(world().order.aim_x == 20);
    OA_CHECK(world().order.aim_z == 22);

    prepare();
    world().behavior_default = 1;
    world().order.phase = 3;
    OA_CHECK(chase() == 7);
}

void test_chase_heading() {
    prepare();
    world().behavior_default = 1;
    world().order.phase = 2;
    world().order.approach = 0;
    world().hit = 0;
    OA_CHECK(chase() == 4);
    OA_CHECK(world().order.phase == 1);
    OA_CHECK(world().replaced == 0);
    OA_CHECK(world().nearby_n == 0);

    const int32_t retarget[] = {2, 0xa};
    const uint32_t retarget_wants[] = {0, 0};
    prepare();
    world().behavior_default = 1;
    world().order.phase = 2;
    world().order.approach = 4;
    world().hit = 0;
    world().attacker.flags |= k_move;
    world().nearby = &world().neighbour;
    world().order.leash = 0;
    seed(retarget, retarget_wants, 2);
    OA_CHECK(chase() == 4);
    OA_CHECK(world().order.phase == 0);
    OA_CHECK(world().order.marks == 0x10000000u);
    OA_CHECK(world().rebound_at == &world().neighbour);

    prepare();
    world().behavior_default = 1;
    world().order.phase = 2;
    world().order.approach = 4;
    world().hit = 0;
    world().attacker.flags |= k_move;
    world().neighbour.pos_x = fixed(3);
    world().neighbour.pos_z = fixed(4);
    world().nearby = &world().neighbour;
    world().order.leash = 5;
    seed(retarget, retarget_wants, 2);
    OA_CHECK(chase() == 4);
    OA_CHECK(world().order.phase == 1);
    OA_CHECK(world().rebound == 0);

    prepare();
    world().behavior_default = 1;
    world().order.phase = 2;
    world().order.approach = 0;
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
    OA_CHECK(world().cell_x == -1000);

    prepare();
    world().behavior_default = 1;
    world().order.phase = 2;
    world().order.approach = 0;
    world().hit = 1;
    world().attacker.pos_x = 0;
    world().attacker.pos_z = 0;
    world().attacker.footprint_x = 1;
    world().attacker.footprint_z = 2;
    world().pool[1].pos_x = fixed(4);
    world().pool[1].pos_z = 0;
    world().pool[1].motion = 1;
    world().motion_open = true;
    world().pool[1].heading = static_cast<uint16_t>(heading + 0x4000);
    world().pool[1].flags = k_alive | 1u;
    world().cell_plot = &world().plots[0];
    world().plots[0].ground_unit = 1;
    OA_CHECK(chase() == 4);
    const uint16_t away = static_cast<uint16_t>(static_cast<int32_t>(heading) + 0x8000);
    const int32_t sx = -sine_scaled(away, 0x40000);
    const int32_t cx = -cosine_scaled(away, 0x40000);
    const int32_t expect_x = static_cast<int16_t>(((sx - (1 << 19)) + 0x80000) >> 20);
    const int32_t expect_z = static_cast<int16_t>(((cx - (2 << 19)) + 0x80000) >> 20);
    OA_CHECK(world().cell_x == expect_x);
    OA_CHECK(world().cell_z == expect_z);
    OA_CHECK(world().replaced == 1);

    prepare();
    world().behavior_default = 1;
    world().order.phase = 2;
    world().hit = 1;
    world().attacker.pos_x = 0;
    world().pool[1].pos_x = fixed(4);
    world().pool[1].motion = 1;
    world().motion_open = true;
    world().pool[1].heading = static_cast<uint16_t>(direction(fixed(4), 0) + 0x4000);
    world().plots[0].ground_unit = 0;
    world().cell_plot = &world().plots[0];
    OA_CHECK(chase() == 4);
    OA_CHECK(world().replaced == 0);

    prepare();
    world().behavior_default = 1;
    world().order.phase = 2;
    world().hit = 1;
    world().pool[1].pos_x = fixed(4);
    world().pool[1].motion = 1;
    world().motion_open = false;
    OA_CHECK(chase() == 4);
    OA_CHECK(world().replaced == 0);
    OA_CHECK(world().cell_x == -1000);
}

void test_follow_gate_and_hold() {
    prepare();
    world().attacker.weapons[0].weapon = 1;
    OA_CHECK(follow_events(0x40000) == 5);
    OA_CHECK(world().span_n == 0);

    prepare();
    world().span_result = 1;
    world().script_byte = 2;
    world().order.approach = 20;
    OA_CHECK(follow() == 0);
    OA_CHECK(world().span_mode == 1);
    OA_CHECK(world().span_limit == 4);
    OA_CHECK(world().draft.leash == -3);
    OA_CHECK(world().draft.counter == 0);

    prepare();
    world().span_result = 1;
    world().order.approach = 100;
    world().order.leash = 1;
    OA_CHECK(follow() == 0);
    OA_CHECK(world().draft.counter == 1);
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
    world().order.phase = 0;
    world().defs[1].trait_flags = k_can_fly;
    OA_CHECK(follow() == 8);

    prepare();
    world().order.phase = 0;
    world().range = 9;
    world().minimum = 4;
    OA_CHECK(follow() == 1);
    OA_CHECK(world().order.approach == 5);

    prepare();
    world().order.phase = 5;
    OA_CHECK(follow() == 7);

    prepare();
    world().order.phase = 1;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().plots[0].feature = 2;
    world().features[2].flags = k_blocking | k_decays;
    world().world_plot = &world().plots[0];
    OA_CHECK(follow() == 1);
    OA_CHECK(world().order.leash == 1);
    OA_CHECK(world().order.wait_mask == 0x740);
    OA_CHECK(world().rects == 1);
    OA_CHECK(world().rect_cell == 0x00020001u);
    OA_CHECK(world().rect_foot == 0x00030004u);

    prepare();
    world().order.phase = 1;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().plots[0].feature = 2;
    world().features[2].flags = k_blocking;
    world().world_plot = &world().plots[0];
    world().order.leash = 1;
    OA_CHECK(follow() == 5);

    prepare();
    world().order.phase = 1;
    world().plots[0].feature = 2;
    world().features[2].flags = k_blocking | k_decays;
    world().world_plot = &world().plots[0];
    OA_CHECK(follow() == 1);
    OA_CHECK(world().order.leash == 1);
    OA_CHECK(world().rects == 0);

    prepare();
    world().order.phase = 1;
    world().order.leash = 0;
    world().world_plot = nullptr;
    OA_CHECK(follow() == 1);

    prepare();
    world().order.phase = 1;
    world().order.leash = 1;
    world().plots[0].feature = 0xffff;
    world().world_plot = &world().plots[0];
    OA_CHECK(follow() == 5);

    prepare();
    world().order.phase = 1;
    world().order.leash = 1;
    world().plots[0].feature = 0xfffa;
    world().world_plot = &world().plots[0];
    OA_CHECK(follow() == 5);

    prepare();
    world().order.phase = 1;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().game.feature_def_count = 0;
    world().game.map_tiles_x = 1;
    world().plots[0].feature = 2;
    world().plots[1].feature = 0xfffe;
    world().plots[1].back_z = 0;
    world().plots[1].back_x = 1;
    world().features[2].flags = k_blocking | k_decays;
    world().world_plot = &world().plots[1];
    OA_CHECK(follow() == 1);
    OA_CHECK(world().order.leash == 1);
}

void test_follow_step_and_aim() {
    prepare();
    world().order.phase = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 0;
    OA_CHECK(follow() == 1);
    OA_CHECK(world().accepts_i == 0);

    prepare();
    world().order.phase = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    OA_CHECK(follow_events(0x40) == 0);
    OA_CHECK(world().sleep_ticks == 1);

    prepare();
    world().order.phase = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    OA_CHECK(follow() == 9);

    prepare();
    world().order.phase = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().order.aim_x = 1000;
    world().order.aim_y = 50;
    world().order.aim_z = 2000;
    world().attacker.pos_x = 0;
    world().attacker.pos_z = 0;
    world().accept_seq[0] = 1;
    world().accept_n = 1;
    OA_CHECK(follow_events(0x100) == 1);
    OA_CHECK(world().order.aim_x == 1000);

    prepare();
    world().order.phase = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().order.aim_x = 3000;
    world().order.aim_y = 50;
    world().order.aim_z = -4000;
    world().attacker.pos_x = 10;
    world().attacker.pos_z = 20;
    world().accept_n = 0;
    OA_CHECK(follow_events(0x100) == 8);
    WorldPoint here{3000, 50, -4000};
    for (int step = 0; step < 100; ++step) {
        const uint16_t heading = direction(here.x - 10, here.z - 20);
        here.x += -sine_scaled(heading, 0x80000);
        here.z += -cosine_scaled(heading, 0x80000);
    }
    OA_CHECK(world().order.aim_x == here.x);
    OA_CHECK(world().order.aim_y == 50);
    OA_CHECK(world().order.aim_z == here.z);
    OA_CHECK(world().accepts_i == 101);

    prepare();
    world().order.phase = 2;
    world().attacker.weapons[0].weapon = 1;
    world().behavior_default = 1;
    world().order.aim_x = 3000;
    world().order.aim_z = -4000;
    world().accept_seq[0] = 0;
    world().accept_seq[1] = 1;
    world().accept_n = 2;
    OA_CHECK(follow_events(0x100) == 1);
    const uint16_t one_step = direction(3000 - 0, -4000 - 0);
    OA_CHECK(world().order.aim_x == 3000 + -sine_scaled(one_step, 0x80000));
    OA_CHECK(world().order.aim_z == -4000 + -cosine_scaled(one_step, 0x80000));

    prepare();
    world().order.phase = 3;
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
    OA_CHECK(world().order.wait_mask == 0x150040);

    prepare();
    world().order.phase = 3;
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
    world().order.phase = 4;
    world().order.leash = 0;
    OA_CHECK(follow_events(0x10000) == 6);
    OA_CHECK(world().order.phase == 3);
    OA_CHECK(world().busy_n == 0);

    prepare();
    world().order.phase = 4;
    world().order.leash = 1;
    world().plots[0].feature = 0xffff;
    world().world_plot = &world().plots[0];
    OA_CHECK(follow_events(0x10000) == 5);

    prepare();
    world().order.phase = 4;
    world().order.leash = 1;
    world().plots[0].feature = 2;
    world().features[2].flags = k_blocking | k_decays;
    world().world_plot = &world().plots[0];
    OA_CHECK(follow_events(0x10000) == 4);
    OA_CHECK(world().order.phase == 3);
    OA_CHECK(world().sleep_ticks == 1);

    prepare();
    world().order.phase = 4;
    OA_CHECK(follow_events(0x40) == 0);
    OA_CHECK(world().sleep_ticks == 1);
    OA_CHECK(world().busy_n == 0);

    prepare();
    world().order.phase = 4;
    world().attacker.motion = 0;
    OA_CHECK(follow() == 9);
    OA_CHECK(world().busy_which == 3);

    prepare();
    world().order.phase = 4;
    world().range = 10;
    world().minimum = 0;
    world().order.approach = 1;
    OA_CHECK(follow() == 9);
    OA_CHECK(world().circles == 0);

    const int32_t spread[] = {10};
    const uint32_t spread_wants[] = {4};
    prepare();
    world().order.phase = 4;
    world().range = 30;
    world().minimum = 0;
    world().order.approach = 12;
    world().order.aim_x = 3;
    world().order.aim_y = 4;
    world().order.aim_z = 5;
    seed(spread, spread_wants, 1);
    OA_CHECK(follow() == 4);
    OA_CHECK(world().circle_radius == 12);
    OA_CHECK(world().circle_at.x == 3);
    OA_CHECK(world().circle_at.y == 4);
    OA_CHECK(world().order.approach == 8);
    OA_CHECK(world().order.wait_mask == 0x700);
    OA_CHECK(world().order.phase == 3);

    const int32_t sixth[] = {4};
    const uint32_t sixth_wants[] = {2};
    prepare();
    world().order.phase = 4;
    world().range = 30;
    world().minimum = 6;
    world().order.approach = 15;
    seed(sixth, sixth_wants, 1);
    OA_CHECK(follow() == 4);
    OA_CHECK(world().ring_outer == 21);
    OA_CHECK(world().ring_inner == 8);
    OA_CHECK(world().order.approach == 7);
    OA_CHECK(world().order.phase == 3);
}

} // namespace

int main() {
    test_empty_list();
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
    return oa::test::check_exit_status();
}
